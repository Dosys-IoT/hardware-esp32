#pragma once

#include <Arduino.h>

namespace Dosys {

constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;

constexpr uint8_t LED_PINS[5] = {27, 26, 25, 33, 32};
constexpr uint8_t SWITCH_PIN = 15;

constexpr uint8_t DFPLAYER_RX_PIN = 16;  // ESP32 RX2
constexpr uint8_t DFPLAYER_TX_PIN = 17;  // ESP32 TX2

constexpr uint32_t HEARTBEAT_INTERVAL_MS = 30UL * 60UL * 1000UL;
constexpr uint32_t ENVIRONMENT_INTERVAL_MS = 5UL * 60UL * 1000UL;
constexpr uint32_t SERIAL_DIAGNOSTIC_INTERVAL_MS = 30UL * 1000UL;
constexpr uint32_t RTC_POLL_INTERVAL_MS = 1000UL;
constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 15000UL;
constexpr uint32_t MQTT_RETRY_INTERVAL_MS = 10000UL;
constexpr uint32_t CONFIG_RETRY_INTERVAL_MS = 90000UL;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 40UL;
constexpr uint32_t AUDIO_REPEAT_INTERVAL_MS = 3000UL;
constexpr uint32_t CONFIRMATION_WINDOW_SECONDS = 300UL;

constexpr uint8_t DEFAULT_AUDIO_TRACK = 1;
constexpr uint8_t DEFAULT_LED_TEST_DELAY_MS = 120;

inline String topicEnvironment(const String &deviceId) { return "dosys/devices/" + deviceId + "/environment"; }
inline String topicHeartbeat(const String &deviceId) { return "dosys/devices/" + deviceId + "/heartbeat"; }
inline String topicIntake(const String &deviceId) { return "dosys/devices/" + deviceId + "/intake"; }
inline String topicStock(const String &deviceId) { return "dosys/devices/" + deviceId + "/stock"; }
inline String topicConfigRequest(const String &deviceId) { return "dosys/devices/" + deviceId + "/config/request"; }
inline String topicConfigResponse(const String &deviceId) { return "dosys/devices/" + deviceId + "/config/response"; }
inline String topicCommands(const String &deviceId) { return "dosys/devices/" + deviceId + "/commands"; }

}  // namespace Dosys
