#include "ConfigSyncService.h"

#include "../application/ProtocolHelpers.h"
#include "../connectivity/MqttConnection.h"
#include "../config/AppConfig.h"

namespace Dosys {

void ConfigSyncService::reset() {
    runtimeConfig_ = RuntimeConfig{};
    lastRequestId_.clear();
    lastError_.clear();
}

String ConfigSyncService::buildRequestPayload(const String &deviceId, const String &firmwareVersion, const String &hardwareVersion, const String &rtcTime, const String &reason) {
    lastRequestId_ = buildUniqueId("cfg");

    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["requestId"] = lastRequestId_;
    root["deviceId"] = deviceId;
    root["firmwareVersion"] = firmwareVersion;
    root["hardwareVersion"] = hardwareVersion;
    root["rtcTime"] = rtcTime;
    root["reason"] = reason;

    String payload;
    serializeJson(doc, payload);
    return payload;
}

bool ConfigSyncService::publishRequest(MqttConnection &mqtt, const String &deviceId, const String &firmwareVersion, const String &hardwareVersion, const String &rtcTime, const String &reason) {
    String payload = buildRequestPayload(deviceId, firmwareVersion, hardwareVersion, rtcTime, reason);
    return mqtt.publish(topicConfigRequest(deviceId), payload);
}

bool ConfigSyncService::handleResponse(const String &payload) {
    lastError_.clear();
    Serial.printf("[CONFIG] response received payloadBytes=%u\n", static_cast<unsigned>(payload.length()));
    Serial.printf("[CONFIG] response preview=%.200s\n", payload.c_str());

    JsonDocument doc;
    if (deserializeJson(doc, payload)) {
        lastError_ = "invalid JSON runtime config response";
        Serial.printf("[CONFIG] runtime config rejected: %s\n", lastError_.c_str());
        return false;
    }

    const char *responseRequestId = doc["requestId"] | nullptr;
    if (responseRequestId != nullptr && lastRequestId_.length() > 0 && lastRequestId_ != responseRequestId) {
        Serial.printf("[CONFIG] requestId mismatch expected=%s got=%s, accepting valid config\n", lastRequestId_.c_str(), responseRequestId);
    }

    RuntimeConfig nextConfig;
    String rejectionReason;
    if (!parseRuntimeConfig(doc, nextConfig, &rejectionReason)) {
        lastError_ = rejectionReason.length() > 0 ? rejectionReason : "runtime config validation failed";
        Serial.printf("[CONFIG] runtime config rejected: %s\n", lastError_.c_str());
        return false;
    }

    runtimeConfig_ = nextConfig;
    Serial.printf("[CONFIG] runtime config accepted version=%lu deviceId=%s timezone=%s\n",
                  static_cast<unsigned long>(runtimeConfig_.configVersion),
                  runtimeConfig_.deviceId.c_str(),
                  runtimeConfig_.timezone.c_str());
    Serial.printf("[CONFIG] containers loaded count=%u\n", runtimeConfig_.containerCount);
    for (uint8_t i = 0; i < runtimeConfig_.containerCount; ++i) {
        Serial.printf("[CONFIG] container[%u] number=%u medication=%s dosage=%s remaining=%u enabled=%s\n",
                      i,
                      runtimeConfig_.containers[i].containerNumber,
                      runtimeConfig_.containers[i].medicationName.c_str(),
                      runtimeConfig_.containers[i].dosageLabel.c_str(),
                      runtimeConfig_.containers[i].remainingPills,
                      runtimeConfig_.containers[i].enabled ? "true" : "false");
    }
    Serial.printf("[CONFIG] schedules loaded count=%u\n", runtimeConfig_.scheduleCount);
    for (uint8_t i = 0; i < runtimeConfig_.scheduleCount; ++i) {
        String days;
        for (uint8_t d = 0; d < runtimeConfig_.schedules[i].daysCount; ++d) {
            if (d > 0) {
                days += ",";
            }
            days += runtimeConfig_.schedules[i].daysOfWeek[d];
        }
        Serial.printf("[CONFIG] schedule[%u] id=%s container=%u time=%s days=%s track=%u window=%u enabled=%s\n",
                      i,
                      runtimeConfig_.schedules[i].scheduleId.c_str(),
                      runtimeConfig_.schedules[i].containerNumber,
                      runtimeConfig_.schedules[i].time.c_str(),
                      days.c_str(),
                      runtimeConfig_.schedules[i].audioTrack,
                      runtimeConfig_.schedules[i].confirmationWindowSeconds,
                      runtimeConfig_.schedules[i].enabled ? "true" : "false");
    }
    return true;
}

}  // namespace Dosys
