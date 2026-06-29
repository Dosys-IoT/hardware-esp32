#pragma once

#include <Arduino.h>
#include <RTClib.h>

#include "../domain/RuntimeConfig.h"

namespace Dosys {

class ButtonDriver;
class DfPlayerAudio;
class LedController;
class MqttConnection;
class ConfigSyncService;
class TelemetryReporter;

class ReminderEngine {
  public:
    using SnapshotPublisher = void (*)(uint32_t nowMs, const char *reason);
    enum class State : uint8_t {
        IDLE,
        ALARMING,
    };

    void reset();
    bool hasActiveAlarm() const { return active_.active; }
    State state() const { return state_; }
    bool update(uint32_t nowMs,
                const DateTime &now,
                ButtonDriver &button,
                LedController &leds,
                DfPlayerAudio &audio,
                ConfigSyncService &configSync,
                TelemetryReporter &telemetry,
                MqttConnection &mqtt,
                SnapshotPublisher snapshotPublisher = nullptr);

  private:
    struct ActiveReminderGroup {
        bool active = false;
        bool acknowledged = false;
        String minuteKey;
        String scheduledAt;
        uint8_t containerNumbers[5] = {0};
        uint8_t containerCount = 0;
        String scheduleIds[8];
        uint8_t scheduleContainers[8] = {0};
        uint8_t scheduleCount = 0;
        uint32_t windowEndsAtMs = 0;
        uint32_t alarmStartedAtMs = 0;
        uint32_t lastAudioRepeatAtMs = 0;
        uint8_t audioTrack = 1;
        bool missedPublished = false;
    };

    static String dayToken(uint8_t dayOfWeek);
    static bool scheduleAppliesToday(const RuntimeSchedule &schedule, uint8_t dayOfWeek);
    static bool scheduleMatchesNow(const RuntimeSchedule &schedule, const DateTime &now);
    static String localIso(const DateTime &dt);
    static String minuteKey(const DateTime &dt);
    static String csvFromContainers(const uint8_t *values, uint8_t count);
    static String csvFromScheduleIds(const String *values, uint8_t count);
    static bool parseClockMinutes(const String &value, int &minutes);
    static bool isWithinQuietHours(const RuntimeAlarmSettings &settings, const DateTime &now);
    static uint8_t clampPercent(int value);
    static uint8_t mapPercentToDfPlayer(uint8_t percent);

    void startReminderGroup(const RuntimeConfig &runtime,
                            const DateTime &now,
                            uint32_t nowMs,
                            const uint8_t *scheduleIndexes,
                            uint8_t dueCount,
                            LedController &leds,
                            DfPlayerAudio &audio);
    void stopReminderGroup(LedController &leds, DfPlayerAudio &audio);
    void applyAlarmVolume(const RuntimeAlarmSettings &settings, const DateTime &now, DfPlayerAudio &audio);
    int findContainerIndex(const RuntimeConfig &runtime, uint8_t containerNumber) const;
    bool handleAcknowledgement(uint32_t nowMs,
                               const DateTime &now,
                               RuntimeConfig &runtime,
                               LedController &leds,
                               DfPlayerAudio &audio,
                               TelemetryReporter &telemetry,
                               MqttConnection &mqtt,
                               SnapshotPublisher snapshotPublisher);

    ActiveReminderGroup active_;
    State state_ = State::IDLE;
    String lastResolvedMinuteKey_;
    uint32_t lastReminderLogMs_ = 0;
    String lastReminderLogMinuteKey_;
    String lastNextScheduleLogKey_;
};

}  // namespace Dosys
