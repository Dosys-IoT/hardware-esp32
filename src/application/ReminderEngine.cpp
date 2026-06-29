#include "ReminderEngine.h"

#include "../application/ProtocolHelpers.h"
#include "../application/TelemetryReporter.h"
#include "../config/AppConfig.h"
#include "../hardware/ButtonDriver.h"
#include "../hardware/DfPlayerAudio.h"
#include "../hardware/LedController.h"
#include "ConfigSyncService.h"
#include "../connectivity/MqttConnection.h"

namespace Dosys {

void ReminderEngine::reset() {
    active_ = ActiveReminderGroup{};
    state_ = State::IDLE;
    lastResolvedMinuteKey_.clear();
    lastReminderLogMs_ = 0;
    lastReminderLogMinuteKey_.clear();
    lastNextScheduleLogKey_.clear();
}

String ReminderEngine::dayToken(uint8_t dayOfWeek) {
    static const char *tokens[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    if (dayOfWeek > 6) {
        return "";
    }
    return tokens[dayOfWeek];
}

bool ReminderEngine::scheduleAppliesToday(const RuntimeSchedule &schedule, uint8_t dayOfWeek) {
    String today = normalizeDayToken(dayToken(dayOfWeek));
    for (uint8_t i = 0; i < schedule.daysCount; ++i) {
        if (normalizeDayToken(schedule.daysOfWeek[i]) == today) {
            return true;
        }
    }
    return false;
}

bool ReminderEngine::scheduleMatchesNow(const RuntimeSchedule &schedule, const DateTime &now) {
    String normalizedTime;
    if (!normalizeScheduleTime(schedule.time, normalizedTime)) {
        return false;
    }

    int colon = normalizedTime.indexOf(':');
    if (colon < 0) {
        return false;
    }

    int hour = normalizedTime.substring(0, colon).toInt();
    int minute = normalizedTime.substring(colon + 1).toInt();
    return now.hour() == hour && now.minute() == minute;
}

String ReminderEngine::localIso(const DateTime &dt) {
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d",
             dt.year(), dt.month(), dt.day(), dt.hour(), dt.minute(), dt.second());
    return String(buffer);
}

String ReminderEngine::minuteKey(const DateTime &dt) {
    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d",
             dt.year(), dt.month(), dt.day(), dt.hour(), dt.minute());
    return String(buffer);
}

String ReminderEngine::csvFromContainers(const uint8_t *values, uint8_t count) {
    String result;
    for (uint8_t i = 0; i < count; ++i) {
        if (i > 0) {
            result += ",";
        }
        result += String(values[i]);
    }
    return result;
}

String ReminderEngine::csvFromScheduleIds(const String *values, uint8_t count) {
    String result;
    for (uint8_t i = 0; i < count; ++i) {
        if (i > 0) {
            result += ",";
        }
        result += values[i];
    }
    return result;
}

bool ReminderEngine::parseClockMinutes(const String &value, int &minutes) {
    String normalized;
    if (!normalizeScheduleTime(value, normalized)) {
        return false;
    }
    int colon = normalized.indexOf(':');
    if (colon < 0) {
        return false;
    }
    int hour = normalized.substring(0, colon).toInt();
    int minute = normalized.substring(colon + 1).toInt();
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        return false;
    }
    minutes = hour * 60 + minute;
    return true;
}

bool ReminderEngine::isWithinQuietHours(const RuntimeAlarmSettings &settings, const DateTime &now) {
    if (!settings.quietHoursEnabled) {
        return false;
    }

    int startMinutes = 0;
    int endMinutes = 0;
    if (!parseClockMinutes(settings.quietHoursStart, startMinutes) ||
        !parseClockMinutes(settings.quietHoursEnd, endMinutes)) {
        return false;
    }

    int currentMinutes = now.hour() * 60 + now.minute();
    if (startMinutes == endMinutes) {
        return true;
    }
    if (startMinutes < endMinutes) {
        return currentMinutes >= startMinutes && currentMinutes < endMinutes;
    }
    return currentMinutes >= startMinutes || currentMinutes < endMinutes;
}

uint8_t ReminderEngine::clampPercent(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > 100) {
        return 100;
    }
    return static_cast<uint8_t>(value);
}

uint8_t ReminderEngine::mapPercentToDfPlayer(uint8_t percent) {
    return static_cast<uint8_t>((static_cast<uint16_t>(percent) * 30U + 50U) / 100U);
}

void ReminderEngine::applyAlarmVolume(const RuntimeAlarmSettings &settings, const DateTime &now, DfPlayerAudio &audio) {
    uint8_t configuredPercent = clampPercent(settings.volumePercent);
    bool quietHours = isWithinQuietHours(settings, now);
    uint8_t effectivePercent = configuredPercent;
    if (quietHours) {
        effectivePercent = clampPercent((static_cast<int>(configuredPercent) * static_cast<int>(settings.quietHoursVolumePercent)) / 100);
    }
    uint8_t dfPlayerVolume = mapPercentToDfPlayer(effectivePercent);
    Serial.printf("[AUDIO] volume percent=%u effective=%u dfplayer=%u quietHours=%s\n",
                  configuredPercent,
                  effectivePercent,
                  dfPlayerVolume,
                  quietHours ? "true" : "false");
    audio.setVolume(dfPlayerVolume);
}

int ReminderEngine::findContainerIndex(const RuntimeConfig &runtime, uint8_t containerNumber) const {
    for (uint8_t i = 0; i < runtime.containerCount; ++i) {
        if (runtime.containers[i].containerNumber == containerNumber) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void ReminderEngine::startReminderGroup(const RuntimeConfig &runtime,
                                        const DateTime &now,
                                        uint32_t nowMs,
                                        const uint8_t *scheduleIndexes,
                                        uint8_t dueCount,
                                        LedController &leds,
                                        DfPlayerAudio &audio) {
    active_ = ActiveReminderGroup{};
    active_.active = true;
    state_ = State::ALARMING;
    Serial.println("[ALARM] state IDLE -> ALARMING");
    active_.minuteKey = minuteKey(now);

    DateTime scheduledMinute(now.year(), now.month(), now.day(), now.hour(), now.minute(), 0);
    active_.scheduledAt = localIso(scheduledMinute);
    active_.alarmStartedAtMs = nowMs;
    active_.lastAudioRepeatAtMs = nowMs;
    active_.audioTrack = DEFAULT_AUDIO_TRACK;

    uint16_t maxWindowSeconds = 0;
    for (uint8_t i = 0; i < dueCount && i < 8; ++i) {
        const RuntimeSchedule &schedule = runtime.schedules[scheduleIndexes[i]];
        active_.scheduleIds[active_.scheduleCount] = schedule.scheduleId;
        active_.scheduleContainers[active_.scheduleCount] = schedule.containerNumber;
        ++active_.scheduleCount;

        if (schedule.audioTrack != 0 && active_.audioTrack == DEFAULT_AUDIO_TRACK) {
            active_.audioTrack = schedule.audioTrack;
        }
        if (schedule.confirmationWindowSeconds > maxWindowSeconds) {
            maxWindowSeconds = schedule.confirmationWindowSeconds;
        }

        bool alreadyAdded = false;
        for (uint8_t containerIndex = 0; containerIndex < active_.containerCount; ++containerIndex) {
            if (active_.containerNumbers[containerIndex] == schedule.containerNumber) {
                alreadyAdded = true;
                break;
            }
        }
        if (!alreadyAdded && active_.containerCount < 5) {
            active_.containerNumbers[active_.containerCount++] = schedule.containerNumber;
        }
    }

    if (maxWindowSeconds == 0) {
        maxWindowSeconds = 300;
    }
    active_.windowEndsAtMs = nowMs + (static_cast<uint32_t>(maxWindowSeconds) * 1000UL);

    String containerList = csvFromContainers(active_.containerNumbers, active_.containerCount);
    String scheduleList = csvFromScheduleIds(active_.scheduleIds, active_.scheduleCount);
    Serial.printf("[REMINDER] due group minute=%s count=%u containers=%s schedules=%s\n",
                  active_.minuteKey.c_str(),
                  active_.scheduleCount,
                  containerList.c_str(),
                  scheduleList.c_str());

    leds.stopTest();
    leds.allOff();
    for (uint8_t i = 0; i < active_.containerCount; ++i) {
        leds.turnOnContainer(active_.containerNumbers[i]);
    }
    Serial.printf("[ALARM] leds latched count=%u\n", active_.containerCount);

    Serial.printf("[ALARM] active group count=%u containers=%s schedules=%s\n",
                  active_.scheduleCount,
                  containerList.c_str(),
                  scheduleList.c_str());
    applyAlarmVolume(runtime.alarmSettings, now, audio);
    Serial.printf("[AUDIO] playing track=%u\n", active_.audioTrack);
    audio.playTrack(active_.audioTrack);
}

void ReminderEngine::stopReminderGroup(LedController &leds, DfPlayerAudio &audio) {
    for (uint8_t i = 0; i < active_.containerCount; ++i) {
        leds.turnOffContainer(active_.containerNumbers[i]);
    }
    audio.stopAudio();
    Serial.println("[AUDIO] stop");
    state_ = State::IDLE;
    Serial.println("[ALARM] state ALARMING -> IDLE");
    active_ = ActiveReminderGroup{};
}

bool ReminderEngine::handleAcknowledgement(uint32_t nowMs,
                                           const DateTime &now,
                                           RuntimeConfig &runtime,
                                           LedController &leds,
                                           DfPlayerAudio &audio,
                                           TelemetryReporter &telemetry,
                                           MqttConnection &mqtt,
                                           SnapshotPublisher snapshotPublisher) {
    Serial.println("[BUTTON] pressed");
    bool wasMissed = active_.missedPublished;
    active_.acknowledged = true;

    uint8_t scheduleCount = active_.scheduleCount;
    String scheduledAt = active_.scheduledAt;
    String scheduleIds[8];
    uint8_t scheduleContainers[8] = {0};
    for (uint8_t i = 0; i < scheduleCount; ++i) {
        scheduleIds[i] = active_.scheduleIds[i];
        scheduleContainers[i] = active_.scheduleContainers[i];
    }
    String scheduleList = csvFromScheduleIds(active_.scheduleIds, active_.scheduleCount);
    String containerList = csvFromContainers(active_.containerNumbers, active_.containerCount);
    lastResolvedMinuteKey_ = active_.minuteKey;

    stopReminderGroup(leds, audio);
    Serial.println("[ALARM] physical output stopped before mqtt publish");
    Serial.printf("[ALARM] acknowledged group count=%u schedules=%s containers=%s%s\n",
                  scheduleCount,
                  scheduleList.c_str(),
                  containerList.c_str(),
                  wasMissed ? " after missed" : "");

    if (wasMissed) {
        if (snapshotPublisher != nullptr) {
            snapshotPublisher(nowMs, "BUTTON_PRESSED");
        }
        return true;
    }

    for (uint8_t i = 0; i < scheduleCount; ++i) {
        const uint8_t containerNumber = scheduleContainers[i];
        int containerIndex = findContainerIndex(runtime, containerNumber);
        if (containerIndex >= 0) {
            RuntimeContainer &container = runtime.containers[containerIndex];
            int nextStock = static_cast<int>(container.remainingPills) - 1;
            if (nextStock < 0) {
                nextStock = 0;
            }
            container.remainingPills = static_cast<uint16_t>(nextStock);
        }

        IntakeTelemetry intake{};
        intake.eventId = buildUniqueId("intake");
        intake.deviceId = DEVICE_ID;
        intake.scheduleId = scheduleIds[i];
        intake.containerNumber = containerNumber;
        intake.scheduledAt = scheduledAt;
        intake.confirmedAt = localIso(now);
        intake.status = "TAKEN";
        intake.source = "PHYSICAL_BUTTON";
        intake.buttonPin = SWITCH_PIN;
        telemetry.publishIntake(mqtt, intake);
        Serial.printf("[INTAKE] taken schedule=%s container=%u\n", scheduleIds[i].c_str(), containerNumber);

        int containerIndexForStock = findContainerIndex(runtime, containerNumber);
        if (containerIndexForStock >= 0) {
            StockTelemetry stock{};
            stock.eventId = buildUniqueId("stock");
            stock.deviceId = DEVICE_ID;
            stock.containerNumber = containerNumber;
            stock.remainingPills = runtime.containers[containerIndexForStock].remainingPills;
            stock.reportedAt = localIso(now);
            stock.reason = "INTAKE_CONFIRMED";
            telemetry.publishStock(mqtt, stock);
        }
    }

    if (snapshotPublisher != nullptr) {
        snapshotPublisher(nowMs, "INTAKE_TAKEN");
    }
    return true;
}

bool ReminderEngine::update(uint32_t nowMs,
                            const DateTime &now,
                            ButtonDriver &button,
                            LedController &leds,
                            DfPlayerAudio &audio,
                            ConfigSyncService &configSync,
                            TelemetryReporter &telemetry,
                            MqttConnection &mqtt,
                            SnapshotPublisher snapshotPublisher) {
    if (!configSync.hasRuntimeConfig()) {
        leds.testSequence(nowMs);
        return false;
    }

    RuntimeConfig &runtime = configSync.runtimeConfig();
    if (active_.active && button.pressedEdge()) {
        Serial.println("[ALARM] acknowledge requested by button");
        return handleAcknowledgement(nowMs, now, runtime, leds, audio, telemetry, mqtt, snapshotPublisher);
    }

    String currentMinute = minuteKey(now);
    if (nowMs - lastReminderLogMs_ >= 10000UL || currentMinute != lastReminderLogMinuteKey_) {
        Serial.printf("[REMINDER] now=%02d:%02d day=%s\n", now.hour(), now.minute(), dayToken(now.dayOfTheWeek()).c_str());
        lastReminderLogMs_ = nowMs;
        lastReminderLogMinuteKey_ = currentMinute;
    }

    if (!active_.active) {
        String nextScheduleId = "none";
        uint8_t dueIndexes[8] = {0};
        uint8_t dueCount = 0;

        for (uint8_t i = 0; i < runtime.scheduleCount; ++i) {
            const RuntimeSchedule &schedule = runtime.schedules[i];
            if (!schedule.enabled) {
                continue;
            }

            if (nextScheduleId == "none") {
                nextScheduleId = schedule.scheduleId;
            }

            if (currentMinute == lastResolvedMinuteKey_) {
                continue;
            }
            if (!scheduleAppliesToday(schedule, now.dayOfTheWeek()) || !scheduleMatchesNow(schedule, now)) {
                continue;
            }

            bool containerAllowed = true;
            int containerIndex = findContainerIndex(runtime, schedule.containerNumber);
            if (containerIndex >= 0) {
                containerAllowed = runtime.containers[containerIndex].enabled;
            }
            if (!containerAllowed) {
                continue;
            }

            if (dueCount < 8) {
                dueIndexes[dueCount++] = i;
            }
        }

        String nextScheduleKey = nextScheduleId + "-" + currentMinute;
        if (nextScheduleKey != lastNextScheduleLogKey_) {
            Serial.printf("[REMINDER] next schedule id=%s\n", nextScheduleId.c_str());
            lastNextScheduleLogKey_ = nextScheduleKey;
        }

        if (dueCount > 0) {
            startReminderGroup(runtime, now, nowMs, dueIndexes, dueCount, leds, audio);
            if (snapshotPublisher != nullptr) {
                snapshotPublisher(nowMs, "REMINDER_DUE");
            }
            return true;
        }
    }

    if (!active_.active) {
        leds.testSequence(nowMs);
        return false;
    }

    if (nowMs - active_.lastAudioRepeatAtMs >= AUDIO_REPEAT_INTERVAL_MS) {
        active_.lastAudioRepeatAtMs = nowMs;
        applyAlarmVolume(runtime.alarmSettings, now, audio);
        Serial.printf("[AUDIO] repeating track=%u\n", active_.audioTrack);
        audio.playTrack(active_.audioTrack);
    }

    if (!active_.missedPublished && nowMs >= active_.windowEndsAtMs) {
        for (uint8_t i = 0; i < active_.scheduleCount; ++i) {
            IntakeTelemetry intake{};
            intake.eventId = buildUniqueId("intake");
            intake.deviceId = DEVICE_ID;
            intake.scheduleId = active_.scheduleIds[i];
            intake.containerNumber = active_.scheduleContainers[i];
            intake.scheduledAt = active_.scheduledAt;
            intake.confirmedAt = "";
            intake.status = "MISSED";
            intake.source = "DEVICE_TIMEOUT";
            intake.buttonPin = SWITCH_PIN;
            telemetry.publishIntake(mqtt, intake);
            Serial.printf("[INTAKE] missed published schedule=%s container=%u\n",
                          active_.scheduleIds[i].c_str(),
                          active_.scheduleContainers[i]);
        }
        active_.missedPublished = true;
        lastResolvedMinuteKey_ = active_.minuteKey;
        if (snapshotPublisher != nullptr) {
            snapshotPublisher(nowMs, "INTAKE_MISSED");
        }
    }

    return false;
}

}  // namespace Dosys
