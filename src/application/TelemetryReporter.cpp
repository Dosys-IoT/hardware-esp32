#include "TelemetryReporter.h"

#include "../config/AppConfig.h"
#include "../connectivity/MqttConnection.h"

namespace Dosys {

bool TelemetryReporter::publishHeartbeat(MqttConnection &mqtt, const HeartbeatTelemetry &telemetry) {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["eventId"] = telemetry.eventId;
    root["deviceId"] = telemetry.deviceId;
    root["recordedAt"] = telemetry.recordedAt;
    root["rtcTime"] = telemetry.rtcTime;
    root["wifiConnected"] = telemetry.wifiConnected;
    root["mqttConnected"] = telemetry.mqttConnected;
    root["rtcOk"] = telemetry.rtcOk;
    root["sht3xOk"] = telemetry.sht3xOk;
    root["dfPlayerOk"] = telemetry.dfPlayerOk;
    root["sdCardOk"] = telemetry.sdCardOk;
    root["switchOk"] = telemetry.switchOk;
    root["buttonPin"] = telemetry.buttonPin;
    root["freeHeap"] = telemetry.freeHeap;
    root["rssi"] = telemetry.rssi;
    root["deviceStatus"] = telemetry.deviceStatus;
    root["firmwareVersion"] = telemetry.firmwareVersion;
    root["hardwareVersion"] = telemetry.hardwareVersion;
    if (telemetry.reason.length() > 0) {
        root["reason"] = telemetry.reason;
    }

    String payload;
    serializeJson(doc, payload);
    return mqtt.publish(topicHeartbeat(telemetry.deviceId), payload);
}

bool TelemetryReporter::publishEnvironment(MqttConnection &mqtt, const EnvironmentTelemetry &telemetry) {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["eventId"] = telemetry.eventId;
    root["deviceId"] = telemetry.deviceId;
    root["temperature"] = telemetry.temperature;
    root["humidity"] = telemetry.humidity;
    root["recordedAt"] = telemetry.recordedAt;
    root["firmwareVersion"] = telemetry.firmwareVersion;
    if (telemetry.reason.length() > 0) {
        root["reason"] = telemetry.reason;
    }

    String payload;
    serializeJson(doc, payload);
    return mqtt.publish(topicEnvironment(telemetry.deviceId), payload);
}

bool TelemetryReporter::publishIntake(MqttConnection &mqtt, const IntakeTelemetry &telemetry) {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["eventId"] = telemetry.eventId;
    root["deviceId"] = telemetry.deviceId;
    root["scheduleId"] = telemetry.scheduleId;
    root["containerNumber"] = telemetry.containerNumber;
    root["scheduledAt"] = telemetry.scheduledAt;
    root["confirmedAt"] = telemetry.confirmedAt;
    root["status"] = telemetry.status;
    root["source"] = telemetry.source;
    root["buttonPin"] = telemetry.buttonPin;

    String payload;
    serializeJson(doc, payload);
    return mqtt.publish(topicIntake(telemetry.deviceId), payload);
}

bool TelemetryReporter::publishStock(MqttConnection &mqtt, const StockTelemetry &telemetry) {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["eventId"] = telemetry.eventId;
    root["deviceId"] = telemetry.deviceId;
    root["containerNumber"] = telemetry.containerNumber;
    root["remainingPills"] = telemetry.remainingPills;
    root["reportedAt"] = telemetry.reportedAt;
    root["reason"] = telemetry.reason;

    String payload;
    serializeJson(doc, payload);
    return mqtt.publish(topicStock(telemetry.deviceId), payload);
}

}  // namespace Dosys
