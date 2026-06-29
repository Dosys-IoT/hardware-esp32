#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

namespace Dosys {

struct ParsedTopic {
    String deviceId;
    String eventType;
    bool valid = false;
};

inline ParsedTopic parseTopic(const String &topic) {
    ParsedTopic out;
    int first = topic.indexOf('/');
    int second = topic.indexOf('/', first + 1);
    int third = topic.indexOf('/', second + 1);
    int fourth = topic.indexOf('/', third + 1);
    if (first < 0 || second < 0 || third < 0) {
        return out;
    }

    String prefix = topic.substring(0, first);
    String root = topic.substring(first + 1, second);
    if (prefix != "dosys" || root != "devices") {
        return out;
    }

    out.deviceId = topic.substring(second + 1, third);
    if (out.deviceId.isEmpty()) {
        return out;
    }

    String maybeConfig = topic.substring(third + 1, fourth > 0 ? fourth : topic.length());
    if (maybeConfig == "config" && fourth > 0) {
        String action = topic.substring(fourth + 1);
        if (action == "request") {
            out.eventType = "config_request";
            out.valid = true;
        } else if (action == "response") {
            out.eventType = "config_response";
            out.valid = true;
        }
        return out;
    }

    if (maybeConfig == "environment" || maybeConfig == "heartbeat" || maybeConfig == "intake" || maybeConfig == "stock" || maybeConfig == "commands") {
        out.eventType = maybeConfig;
        out.valid = true;
        return out;
    }

    return out;
}

inline bool payloadDeviceMatches(JsonVariantConst payload, const String &deviceId) {
    if (!payload.is<JsonObjectConst>()) {
        return false;
    }
    const char *bodyDeviceId = payload["deviceId"] | nullptr;
    return bodyDeviceId == nullptr || deviceId == bodyDeviceId;
}

inline String buildUniqueId(const char *prefix) {
    return String(prefix) + "-" + String((uint32_t)esp_random(), HEX) + "-" + String(millis());
}

}  // namespace Dosys
