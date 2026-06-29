#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "../config/Secrets.h"
#include "../domain/RuntimeConfig.h"

namespace Dosys {

class MqttConnection;

class ConfigSyncService {
  public:
    void reset();
    bool hasRuntimeConfig() const { return runtimeConfig_.valid; }
    const RuntimeConfig &runtimeConfig() const { return runtimeConfig_; }
    RuntimeConfig &runtimeConfig() { return runtimeConfig_; }

    String buildRequestPayload(const String &deviceId, const String &firmwareVersion, const String &hardwareVersion, const String &rtcTime, const String &reason);
    bool publishRequest(MqttConnection &mqtt, const String &deviceId, const String &firmwareVersion, const String &hardwareVersion, const String &rtcTime, const String &reason);
    bool handleResponse(const String &payload);
    String lastRequestId() const { return lastRequestId_; }
    String lastError() const { return lastError_; }

  private:
    RuntimeConfig runtimeConfig_;
    String lastRequestId_;
    String lastError_;
};

}  // namespace Dosys
