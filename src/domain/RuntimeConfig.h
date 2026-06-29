#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

namespace Dosys {

struct RuntimeContainer {
    uint8_t containerNumber = 0;
    String medicationName;
    String dosageLabel;
    uint16_t remainingPills = 0;
    bool enabled = false;
};

struct RuntimeSchedule {
    String scheduleId;
    uint8_t containerNumber = 0;
    String time;  // HH:MM
    String daysOfWeek[7];
    uint8_t daysCount = 0;
    uint8_t audioTrack = 1;
    uint16_t confirmationWindowSeconds = 300;
    bool enabled = true;
};

struct RuntimeThresholds {
    uint8_t temperatureWarning = 28;
    uint8_t temperatureCritical = 32;
    uint8_t humidityWarning = 70;
    uint8_t humidityCritical = 80;
};

struct RuntimeAlarmSettings {
    uint8_t volumePercent = 80;
    bool quietHoursEnabled = false;
    String quietHoursStart = "21:00";
    String quietHoursEnd = "06:00";
    uint8_t quietHoursVolumePercent = 50;
};

struct RuntimeConfig {
    String deviceId;
    uint32_t configVersion = 0;
    String serverTime;
    String timezone = "America/Lima";
    RuntimeContainer containers[5];
    uint8_t containerCount = 0;
    RuntimeSchedule schedules[8];
    uint8_t scheduleCount = 0;
    RuntimeThresholds thresholds;
    RuntimeAlarmSettings alarmSettings;
    bool valid = false;
};

inline String normalizeDayToken(String token) {
    token.trim();
    token.toUpperCase();

    if (token == "MONDAY") return "MON";
    if (token == "TUESDAY") return "TUE";
    if (token == "WEDNESDAY") return "WED";
    if (token == "THURSDAY") return "THU";
    if (token == "FRIDAY") return "FRI";
    if (token == "SATURDAY") return "SAT";
    if (token == "SUNDAY") return "SUN";

    if (token == "MON" || token == "TUE" || token == "WED" || token == "THU" || token == "FRI" || token == "SAT" || token == "SUN") {
        return token;
    }

    return token;
}

inline bool normalizeScheduleTime(const String &value, String &normalized) {
    String candidate = value;
    candidate.trim();
    if (candidate.length() < 5) {
        return false;
    }

    int firstColon = candidate.indexOf(':');
    if (firstColon < 0) {
        return false;
    }

    int secondColon = candidate.indexOf(':', firstColon + 1);
    String hourPart = candidate.substring(0, firstColon);
    String minutePart = secondColon >= 0 ? candidate.substring(firstColon + 1, secondColon) : candidate.substring(firstColon + 1);

    hourPart.trim();
    minutePart.trim();

    int hour = hourPart.toInt();
    int minute = minutePart.toInt();
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        return false;
    }

    char buffer[6];
    snprintf(buffer, sizeof(buffer), "%02d:%02d", hour, minute);
    normalized = String(buffer);
    return true;
}

inline void appendNormalizedDaysFromString(const String &raw, RuntimeSchedule &dst) {
    int start = 0;
    while (start < raw.length() && dst.daysCount < 7) {
        int comma = raw.indexOf(',', start);
        String token = comma >= 0 ? raw.substring(start, comma) : raw.substring(start);
        token = normalizeDayToken(token);
        if (token.length() > 0) {
            dst.daysOfWeek[dst.daysCount++] = token;
        }
        if (comma < 0) {
            break;
        }
        start = comma + 1;
    }
}

inline void appendNormalizedDays(JsonVariantConst daysValue, RuntimeSchedule &dst) {
    if (daysValue.isNull()) {
        return;
    }

    if (daysValue.is<JsonArrayConst>()) {
        JsonArrayConst days = daysValue.as<JsonArrayConst>();
        for (JsonVariantConst day : days) {
            if (dst.daysCount >= 7) {
                break;
            }
            String token = normalizeDayToken(day.as<String>());
            if (token.length() > 0) {
                dst.daysOfWeek[dst.daysCount++] = token;
            }
        }
        return;
    }

    String raw = daysValue.as<String>();
    raw.trim();
    if (raw.length() == 0) {
        return;
    }

    appendNormalizedDaysFromString(raw, dst);
}

inline bool parseRuntimeConfigObject(JsonObjectConst root, RuntimeConfig &out, String *rejectionReason = nullptr) {
    out.deviceId = root["deviceId"] | "";
    out.configVersion = root["configVersion"] | 0;
    out.serverTime = root["serverTime"] | "";
    out.timezone = root["timezone"] | "America/Lima";

    JsonObjectConst thresholds = root["environmentThresholds"];
    if (!thresholds.isNull()) {
        out.thresholds.temperatureWarning = thresholds["temperatureWarning"] | out.thresholds.temperatureWarning;
        out.thresholds.temperatureCritical = thresholds["temperatureCritical"] | out.thresholds.temperatureCritical;
        out.thresholds.humidityWarning = thresholds["humidityWarning"] | out.thresholds.humidityWarning;
        out.thresholds.humidityCritical = thresholds["humidityCritical"] | out.thresholds.humidityCritical;
    }

    JsonObjectConst alarmSettings = root["alarmSettings"];
    if (!alarmSettings.isNull()) {
        out.alarmSettings.volumePercent = alarmSettings["volumePercent"] | out.alarmSettings.volumePercent;
        out.alarmSettings.quietHoursEnabled = alarmSettings["quietHoursEnabled"] | out.alarmSettings.quietHoursEnabled;
        out.alarmSettings.quietHoursStart = alarmSettings["quietHoursStart"] | out.alarmSettings.quietHoursStart;
        out.alarmSettings.quietHoursEnd = alarmSettings["quietHoursEnd"] | out.alarmSettings.quietHoursEnd;
        out.alarmSettings.quietHoursVolumePercent = alarmSettings["quietHoursVolumePercent"] | out.alarmSettings.quietHoursVolumePercent;
    }

    out.containerCount = 0;
    JsonArrayConst containers = root["containers"].as<JsonArrayConst>();
    if (!containers.isNull()) {
        for (JsonObjectConst container : containers) {
            if (out.containerCount >= 5) {
                break;
            }
            RuntimeContainer &dst = out.containers[out.containerCount++];
            dst.containerNumber = container["containerNumber"] | 0;
            dst.medicationName = container["medicationName"] | "";
            dst.dosageLabel = container["dosageLabel"] | "";
            dst.remainingPills = container["remainingPills"] | 0;
            dst.enabled = container["enabled"] | container["isEnabled"] | false;
        }
    }

    out.scheduleCount = 0;
    JsonArrayConst schedules = root["schedules"].as<JsonArrayConst>();
    if (!schedules.isNull()) {
        for (JsonObjectConst schedule : schedules) {
            if (out.scheduleCount >= 8) {
                break;
            }
            RuntimeSchedule &dst = out.schedules[out.scheduleCount++];
            dst.scheduleId = schedule["scheduleId"] | schedule["id"] | "";
            dst.containerNumber = schedule["containerNumber"] | 0;
            String normalizedTime;
            String rawTime = schedule["time"] | "";
            if (!normalizeScheduleTime(rawTime, normalizedTime)) {
                normalizedTime = rawTime;
            }
            dst.time = normalizedTime;
            dst.audioTrack = schedule["audioTrack"] | 1;
            dst.confirmationWindowSeconds = schedule["confirmationWindowSeconds"] | 300;
            dst.enabled = schedule["enabled"] | schedule["isActive"] | true;
            dst.daysCount = 0;
            appendNormalizedDays(schedule["daysOfWeek"], dst);
        }
    }

    out.valid = out.configVersion > 0 && out.deviceId.length() > 0;
    if (!out.valid && rejectionReason != nullptr) {
        if (out.deviceId.length() == 0) {
            *rejectionReason = "runtime config missing deviceId";
        } else if (out.configVersion == 0) {
            *rejectionReason = "runtime config missing configVersion";
        } else {
            *rejectionReason = "runtime config validation failed";
        }
    }
    return out.valid;
}

inline bool parseRuntimeConfigVariant(JsonVariantConst node, RuntimeConfig &out, String *rejectionReason = nullptr) {
    if (node.isNull()) {
        if (rejectionReason != nullptr) {
            *rejectionReason = "runtime config payload is empty";
        }
        return false;
    }

    if (node.is<const char *>() || node.is<String>()) {
        JsonDocument nested;
        DeserializationError error = deserializeJson(nested, node.as<String>());
        if (error) {
            if (rejectionReason != nullptr) {
                *rejectionReason = String("runtime config string parse failed: ") + error.c_str();
            }
            return false;
        }
        return parseRuntimeConfigVariant(nested.as<JsonVariantConst>(), out, rejectionReason);
    }

    if (node.is<JsonObjectConst>()) {
        JsonObjectConst root = node.as<JsonObjectConst>();
        JsonVariantConst configNode = root["config"];
        if (!configNode.isNull()) {
            return parseRuntimeConfigVariant(configNode, out, rejectionReason);
        }
        JsonVariantConst payloadNode = root["payload"];
        if (!payloadNode.isNull()) {
            return parseRuntimeConfigVariant(payloadNode, out, rejectionReason);
        }
        return parseRuntimeConfigObject(root, out, rejectionReason);
    }

    if (node.is<JsonArrayConst>()) {
        if (rejectionReason != nullptr) {
            *rejectionReason = "runtime config payload cannot be a JSON array";
        }
        return false;
    }

    if (rejectionReason != nullptr) {
        *rejectionReason = "runtime config payload is not a JSON object";
    }
    return false;
}

inline bool parseRuntimeConfig(const JsonDocument &doc, RuntimeConfig &out, String *rejectionReason = nullptr) {
    return parseRuntimeConfigVariant(doc.as<JsonVariantConst>(), out, rejectionReason);
}

inline void writeRuntimeConfigJson(JsonDocument &doc, const RuntimeConfig &cfg, const String &requestId) {
    JsonObject root = doc.to<JsonObject>();
    root["requestId"] = requestId;
    root["deviceId"] = cfg.deviceId;
    root["configVersion"] = cfg.configVersion;
    root["serverTime"] = cfg.serverTime;
    root["timezone"] = cfg.timezone;

    JsonArray containers = doc["containers"].to<JsonArray>();
    for (uint8_t i = 0; i < cfg.containerCount; ++i) {
        JsonObject item = containers.add<JsonObject>();
        item["containerNumber"] = cfg.containers[i].containerNumber;
        item["medicationName"] = cfg.containers[i].medicationName;
        item["dosageLabel"] = cfg.containers[i].dosageLabel;
        item["remainingPills"] = cfg.containers[i].remainingPills;
        item["enabled"] = cfg.containers[i].enabled;
    }

    JsonArray schedules = doc["schedules"].to<JsonArray>();
    for (uint8_t i = 0; i < cfg.scheduleCount; ++i) {
        JsonObject item = schedules.add<JsonObject>();
        item["scheduleId"] = cfg.schedules[i].scheduleId;
        item["containerNumber"] = cfg.schedules[i].containerNumber;
        item["time"] = cfg.schedules[i].time;
        JsonArray days = item["daysOfWeek"].to<JsonArray>();
        for (uint8_t d = 0; d < cfg.schedules[i].daysCount; ++d) {
            days.add(cfg.schedules[i].daysOfWeek[d]);
        }
        item["audioTrack"] = cfg.schedules[i].audioTrack;
        item["confirmationWindowSeconds"] = cfg.schedules[i].confirmationWindowSeconds;
        item["enabled"] = cfg.schedules[i].enabled;
    }

    JsonObject thresholds = doc["environmentThresholds"].to<JsonObject>();
    thresholds["temperatureWarning"] = cfg.thresholds.temperatureWarning;
    thresholds["temperatureCritical"] = cfg.thresholds.temperatureCritical;
    thresholds["humidityWarning"] = cfg.thresholds.humidityWarning;
    thresholds["humidityCritical"] = cfg.thresholds.humidityCritical;

    JsonObject alarmSettings = doc["alarmSettings"].to<JsonObject>();
    alarmSettings["volumePercent"] = cfg.alarmSettings.volumePercent;
    alarmSettings["quietHoursEnabled"] = cfg.alarmSettings.quietHoursEnabled;
    alarmSettings["quietHoursStart"] = cfg.alarmSettings.quietHoursStart;
    alarmSettings["quietHoursEnd"] = cfg.alarmSettings.quietHoursEnd;
    alarmSettings["quietHoursVolumePercent"] = cfg.alarmSettings.quietHoursVolumePercent;
}

}  // namespace Dosys
