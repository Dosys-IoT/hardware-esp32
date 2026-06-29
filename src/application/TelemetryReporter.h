#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "../hardware/Sht3xSensor.h"

namespace Dosys {

class MqttConnection;

struct HeartbeatTelemetry {
    String eventId;
    String deviceId;
    String recordedAt;
    String rtcTime;
    bool wifiConnected = false;
    bool mqttConnected = false;
    bool rtcOk = false;
    bool sht3xOk = false;
    bool dfPlayerOk = false;
    bool sdCardOk = false;
    bool switchOk = false;
    int buttonPin = 15;
    uint32_t freeHeap = 0;
    int32_t rssi = -127;
    String deviceStatus = "OFFLINE";
    String firmwareVersion;
    String hardwareVersion;
    String reason;
};

struct EnvironmentTelemetry {
    String eventId;
    String deviceId;
    float temperature = NAN;
    float humidity = NAN;
    String recordedAt;
    String firmwareVersion;
    String reason;
};

struct IntakeTelemetry {
    String eventId;
    String deviceId;
    String scheduleId;
    uint8_t containerNumber = 0;
    String scheduledAt;
    String confirmedAt;
    String status;
    String source;
    int buttonPin = 15;
};

struct StockTelemetry {
    String eventId;
    String deviceId;
    uint8_t containerNumber = 0;
    int remainingPills = 0;
    String reportedAt;
    String reason;
};

class TelemetryReporter {
  public:
    bool publishHeartbeat(MqttConnection &mqtt, const HeartbeatTelemetry &telemetry);
    bool publishEnvironment(MqttConnection &mqtt, const EnvironmentTelemetry &telemetry);
    bool publishIntake(MqttConnection &mqtt, const IntakeTelemetry &telemetry);
    bool publishStock(MqttConnection &mqtt, const StockTelemetry &telemetry);
};

}  // namespace Dosys
