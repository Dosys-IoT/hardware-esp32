#include <Arduino.h>
#include <ArduinoJson.h>
#include <cstring>
#include <Wire.h>

#include "application/ConfigSyncService.h"
#include "application/ProtocolHelpers.h"
#include "application/ReminderEngine.h"
#include "application/TelemetryReporter.h"
#include "config/AppConfig.h"
#include "config/Secrets.h"
#include "connectivity/MqttConnection.h"
#include "connectivity/WifiConnection.h"
#include "hardware/ButtonDriver.h"
#include "hardware/DfPlayerAudio.h"
#include "hardware/LedController.h"
#include "hardware/RtcDriver.h"
#include "hardware/Sht3xSensor.h"

using namespace Dosys;

namespace {

WifiConnection wifi;
MqttConnection mqtt;
ConfigSyncService configSync;
TelemetryReporter telemetry;
ReminderEngine reminderEngine;
RtcDriver rtcDriver;
Sht3xSensor environmentSensor;
LedController ledController;
DfPlayerAudio dfPlayer;
ButtonDriver buttonDriver;
HardwareSerial dfSerial(2);

uint32_t lastHeartbeatMs = 0;
uint32_t lastEnvironmentMs = 0;
uint32_t lastSerialDiagnosticMs = 0;
uint32_t lastConfigRequestMs = 0;
bool bootConfigRequested = false;
float lastTemperature = 0.0f;
float lastHumidity = 0.0f;
bool pendingTelemetrySnapshot = false;
String pendingTelemetryReason;

String localIso(const DateTime &dt) {
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d",
             dt.year(), dt.month(), dt.day(), dt.hour(), dt.minute(), dt.second());
    return String(buffer);
}

void subscribeForDevice() {
    mqtt.subscribe(topicConfigResponse(DEVICE_ID));
    mqtt.subscribe(topicCommands(DEVICE_ID));
}

bool publishConfigRequest(const String &reason, uint32_t nowMs) {
    if (!mqtt.connected()) {
        return false;
    }
    if (configSync.publishRequest(mqtt, DEVICE_ID, FIRMWARE_VERSION, HARDWARE_VERSION, localIso(rtcDriver.now()), reason)) {
        Serial.printf("[MQTT] config request published ok reason=%s topic=%s\n", reason.c_str(), topicConfigRequest(DEVICE_ID).c_str());
        lastConfigRequestMs = nowMs;
        return true;
    }
    Serial.printf("[MQTT] publish failed state=%d\n", mqtt.state());
    return false;
}

String weekdayToken(uint8_t dayOfWeek) {
    static const char *tokens[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    if (dayOfWeek > 6) {
        return "SUN";
    }
    return tokens[dayOfWeek];
}

String nextScheduleLabel(const RuntimeConfig &runtime, const DateTime &now) {
    bool found = false;
    uint32_t bestDelta = UINT32_MAX;
    String bestLabel = "none";

    for (uint8_t i = 0; i < runtime.scheduleCount; ++i) {
        const RuntimeSchedule &schedule = runtime.schedules[i];
        String normalizedTime;
        if (!schedule.enabled || !normalizeScheduleTime(schedule.time, normalizedTime)) {
            continue;
        }
        int colon = normalizedTime.indexOf(':');
        if (colon < 0) {
            continue;
        }
        int hour = normalizedTime.substring(0, colon).toInt();
        int minute = normalizedTime.substring(colon + 1).toInt();

        for (uint8_t offset = 0; offset < 7; ++offset) {
            uint8_t candidateDay = static_cast<uint8_t>((now.dayOfTheWeek() + offset) % 7);
            String todayToken = weekdayToken(candidateDay);
            bool applies = false;
            for (uint8_t d = 0; d < schedule.daysCount; ++d) {
                if (normalizeDayToken(schedule.daysOfWeek[d]) == todayToken) {
                    applies = true;
                    break;
                }
            }
            if (!applies) {
                continue;
            }

            DateTime candidate(now.year(), now.month(), now.day(), hour, minute, 0);
            if (offset > 0) {
                candidate = candidate + TimeSpan(static_cast<int32_t>(offset) * 86400L);
            }
            if (candidate.unixtime() < now.unixtime()) {
                continue;
            }

            uint32_t delta = static_cast<uint32_t>(candidate.unixtime() - now.unixtime());
            if (!found || delta < bestDelta) {
                found = true;
                bestDelta = delta;
                char buffer[80];
                snprintf(buffer, sizeof(buffer), "%s@%s container=%u",
                         schedule.scheduleId.c_str(),
                         normalizedTime.c_str(),
                         schedule.containerNumber);
                bestLabel = String(buffer);
            }
            break;
        }
    }

    return bestLabel;
}

void publishHeartbeatNow(uint32_t nowMs, const char *reason) {
    DateTime now = rtcDriver.now();
    HeartbeatTelemetry heartbeat{};
    heartbeat.eventId = buildUniqueId("heartbeat");
    heartbeat.deviceId = DEVICE_ID;
    heartbeat.recordedAt = localIso(now);
    heartbeat.rtcTime = localIso(now);
    heartbeat.wifiConnected = wifi.connected();
    heartbeat.mqttConnected = mqtt.connected();
    heartbeat.rtcOk = rtcDriver.isAvailable();
    heartbeat.sht3xOk = environmentSensor.isAvailable();
    heartbeat.dfPlayerOk = dfPlayer.isAvailable();
    heartbeat.sdCardOk = dfPlayer.isAvailable();
    heartbeat.switchOk = true;
    heartbeat.buttonPin = SWITCH_PIN;
    heartbeat.freeHeap = ESP.getFreeHeap();
    heartbeat.rssi = wifi.rssi();
    heartbeat.deviceStatus = heartbeat.wifiConnected && heartbeat.mqttConnected ? "ONLINE" : (heartbeat.wifiConnected ? "DEGRADED" : "OFFLINE");
    heartbeat.firmwareVersion = FIRMWARE_VERSION;
    heartbeat.hardwareVersion = HARDWARE_VERSION;
    heartbeat.reason = reason != nullptr ? reason : "";

    Serial.printf("[MQTT] publishing heartbeat reason=%s topic=%s\n", heartbeat.reason.c_str(), topicHeartbeat(DEVICE_ID).c_str());
    if (telemetry.publishHeartbeat(mqtt, heartbeat)) {
        Serial.println("[MQTT] heartbeat published ok");
        lastHeartbeatMs = nowMs;
    } else {
        Serial.printf("[MQTT] publish failed state=%d\n", mqtt.state());
    }
}

void publishEnvironmentNow(uint32_t nowMs, const char *reason) {
    DateTime now = rtcDriver.now();
    EnvironmentReading reading = environmentSensor.read();
    if (reading.valid) {
        lastTemperature = reading.temperature;
        lastHumidity = reading.humidity;
    }

    EnvironmentTelemetry environment{};
    environment.eventId = buildUniqueId("environment");
    environment.deviceId = DEVICE_ID;
    environment.temperature = reading.valid ? reading.temperature : lastTemperature;
    environment.humidity = reading.valid ? reading.humidity : lastHumidity;
    environment.recordedAt = localIso(now);
    environment.firmwareVersion = FIRMWARE_VERSION;
    environment.reason = reason != nullptr ? reason : "";
    Serial.printf("[MQTT] publishing environment reason=%s topic=%s temp=%.2f hum=%.2f\n",
                  environment.reason.c_str(),
                  topicEnvironment(DEVICE_ID).c_str(),
                  static_cast<double>(environment.temperature),
                  static_cast<double>(environment.humidity));
    if (telemetry.publishEnvironment(mqtt, environment)) {
        Serial.println("[MQTT] environment published ok");
        lastEnvironmentMs = nowMs;
    } else {
        Serial.printf("[MQTT] publish failed state=%d\n", mqtt.state());
    }
}

void publishTelemetrySnapshot(uint32_t nowMs, const char *reason) {
    Serial.printf("[MQTT] immediate telemetry publish requested reason=%s\n", reason != nullptr ? reason : "unknown");
    publishHeartbeatNow(nowMs, reason);
    publishEnvironmentNow(nowMs, reason);
}

void requestTelemetrySnapshot(uint32_t nowMs, const char *reason) {
    (void)nowMs;
    pendingTelemetrySnapshot = true;
    pendingTelemetryReason = reason != nullptr ? reason : "unknown";
}

void handleCommandPayload(const String &payload, uint32_t nowMs) {
    JsonDocument doc;
    if (deserializeJson(doc, payload)) {
        Serial.println("[MQTT] Invalid command payload");
        return;
    }

    if (!payloadDeviceMatches(doc.as<JsonVariantConst>(), DEVICE_ID)) {
        Serial.println("[MQTT] Command rejected due to mismatched deviceId");
        return;
    }

    const char *command = doc["command"] | "";
    if (strcmp(command, "AUDIO_TEST") == 0) {
        uint16_t track = doc["track"] | DEFAULT_AUDIO_TRACK;
        dfPlayer.playTrack(track == 0 ? DEFAULT_AUDIO_TRACK : track);
        return;
    }

    if (strcmp(command, "LED_TEST") == 0) {
        ledController.startTest(nowMs);
        return;
    }

    if (strcmp(command, "STATUS_REQUEST") == 0) {
        Serial.println("[MQTT] received STATUS_REQUEST");
        publishTelemetrySnapshot(nowMs, "STATUS_REQUEST");
        return;
    }

    if (strcmp(command, "CONFIG_SYNC") == 0) {
        publishConfigRequest("COMMAND", nowMs);
        publishTelemetrySnapshot(nowMs, "CONFIG_SYNC");
        return;
    }

    Serial.printf("[MQTT] Unknown command: %s\n", command);
}

void handleMqttMessage(const String &topic, const String &payload) {
    ParsedTopic parsed = parseTopic(topic);
    if (!parsed.valid || parsed.deviceId != DEVICE_ID) {
        Serial.printf("[MQTT] Ignored topic: %s\n", topic.c_str());
        return;
    }

    if (parsed.eventType == "config_response") {
        if (configSync.handleResponse(payload)) {
            String localIsoTime;
            if (!configSync.runtimeConfig().serverTime.isEmpty()) {
                Serial.printf("[TIME] serverTime UTC=%s\n", configSync.runtimeConfig().serverTime.c_str());
                if (rtcDriver.setFromUtcIso8601AsLima(configSync.runtimeConfig().serverTime, &localIsoTime)) {
                    Serial.printf("[TIME] local Lima=%s\n", localIsoTime.c_str());
                    Serial.printf("[RTC] adjusted local time=%s\n", localIsoTime.c_str());
                } else {
                    Serial.printf("[RTC] failed to adjust local time from serverTime=%s\n", configSync.runtimeConfig().serverTime.c_str());
                }
            }
            reminderEngine.reset();
            Serial.printf("[MQTT] Runtime config updated version=%lu\n", static_cast<unsigned long>(configSync.runtimeConfig().configVersion));
            requestTelemetrySnapshot(millis(), "RUNTIME_CONFIG_ACCEPTED");
        } else {
            Serial.printf("[MQTT] Runtime config rejected reason=%s\n", configSync.lastError().c_str());
        }
        return;
    }

    if (parsed.eventType == "commands") {
        handleCommandPayload(payload, millis());
    }
}

void printSerialDiagnostic(uint32_t nowMs) {
    if (nowMs - lastSerialDiagnosticMs < SERIAL_DIAGNOSTIC_INTERVAL_MS) {
        return;
    }
    lastSerialDiagnosticMs = nowMs;

    EnvironmentReading reading = environmentSensor.read();
    if (reading.valid) {
        lastTemperature = reading.temperature;
        lastHumidity = reading.humidity;
    }

    DateTime now = rtcDriver.now();
    String nextSchedule = configSync.hasRuntimeConfig() ? nextScheduleLabel(configSync.runtimeConfig(), now) : "none";

    Serial.printf(
        "[SERIAL] time=%s day=%s temp=%.2f hum=%.2f WiFi=%s SSID=%s RSSI=%ld MQTT=%s RTC=%s SHT3X=%s DFPlayer=%s Button=%s Config=%s Alarm=%s Heap=%lu NextSchedule=%s\n",
        localIso(now).c_str(),
        weekdayToken(now.dayOfTheWeek()).c_str(),
        static_cast<double>(lastTemperature),
        static_cast<double>(lastHumidity),
        wifi.connected() ? "UP" : "DOWN",
        wifi.activeSsid().c_str(),
        static_cast<long>(wifi.rssi()),
        mqtt.connected() ? "UP" : "DOWN",
        rtcDriver.isAvailable() ? "OK" : "NO",
        environmentSensor.isAvailable() ? "OK" : "NO",
        dfPlayer.isAvailable() ? "OK" : "NO",
        digitalRead(SWITCH_PIN) == LOW ? "PRESSED" : "RELEASED",
        configSync.hasRuntimeConfig() ? "ACTIVE" : "DIAGNOSTIC",
        reminderEngine.state() == ReminderEngine::State::ALARMING ? "ACTIVE" : "IDLE",
        static_cast<unsigned long>(ESP.getFreeHeap()),
        nextSchedule.c_str());
}

}  // namespace

#if !defined(UNIT_TEST) && !defined(PIO_UNIT_TESTING)
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("Dosys ESP32 firmware booting");

    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

    rtcDriver.begin(Wire);
    environmentSensor.begin(Wire);
    ledController.begin();
    buttonDriver.begin(SWITCH_PIN);

    dfSerial.begin(9600, SERIAL_8N1, DFPLAYER_RX_PIN, DFPLAYER_TX_PIN);
    dfPlayer.begin(dfSerial);

    wifi.begin();

    String clientId = String("dosys-esp32-") + DEVICE_ID;
    mqtt.begin(MQTT_HOST, MQTT_PORT, clientId.c_str(), MQTT_USERNAME, MQTT_PASSWORD);
    mqtt.setMessageHandler(handleMqttMessage);

    Serial.printf("RTC=%s SHT3X=%s DFPlayer=%s\n",
                  rtcDriver.isAvailable() ? "OK" : "NOT FOUND",
                  environmentSensor.isAvailable() ? "OK" : "NOT FOUND",
                  dfPlayer.isAvailable() ? "OK" : "NOT FOUND");
    Serial.printf("WiFi primary=%s fallback=%s\n", WIFI_SSID, WIFI_SSID_FALLBACK);
}

void loop() {
    const uint32_t nowMs = millis();
    buttonDriver.update(nowMs);
    DateTime now = rtcDriver.now();

    bool alarmHandled = reminderEngine.update(nowMs, now, buttonDriver, ledController, dfPlayer, configSync, telemetry, mqtt, requestTelemetrySnapshot);

    if (wifi.connected()) {
        mqtt.loop();
    }

    wifi.update(nowMs);
    if (wifi.connected()) {
        mqtt.update(nowMs);
    }

    if (mqtt.takeConnectedEvent()) {
        subscribeForDevice();
        if (!bootConfigRequested) {
            bootConfigRequested = publishConfigRequest("BOOT", nowMs);
        }
        publishTelemetrySnapshot(nowMs, "MQTT_CONNECTED");
    }

    if (pendingTelemetrySnapshot && !reminderEngine.hasActiveAlarm() && !alarmHandled && wifi.connected() && mqtt.connected()) {
        String reason = pendingTelemetryReason;
        pendingTelemetrySnapshot = false;
        pendingTelemetryReason = "";
        publishTelemetrySnapshot(nowMs, reason.c_str());
    }

    if (!alarmHandled && wifi.connected() && mqtt.connected() && !configSync.hasRuntimeConfig() && (nowMs - lastConfigRequestMs >= CONFIG_RETRY_INTERVAL_MS)) {
        publishConfigRequest("RETRY", nowMs);
    }

    if (!alarmHandled && wifi.connected() && mqtt.connected() && (nowMs - lastHeartbeatMs >= HEARTBEAT_INTERVAL_MS)) {
        publishHeartbeatNow(nowMs, "PERIODIC_30_MIN");
    }

    if (!alarmHandled && wifi.connected() && mqtt.connected() && (nowMs - lastEnvironmentMs >= ENVIRONMENT_INTERVAL_MS)) {
        publishEnvironmentNow(nowMs, "PERIODIC_5_MIN");
    }
    if (!alarmHandled) {
        printSerialDiagnostic(nowMs);
    }
}
#endif
