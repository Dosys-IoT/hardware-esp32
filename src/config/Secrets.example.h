#pragma once

// Copy this file to Secrets.h and replace placeholders with local values.
// Do not commit Secrets.h.

// ESP32 classic only supports 2.4 GHz WiFi.
// Prefer the primary network with WPA/WPA2.
#define WIFI_SSID "your-2.4ghz-ssid"
#define WIFI_PASSWORD "your-wifi-password"

#define WIFI_SSID_FALLBACK "your-fallback-ssid"
#define WIFI_PASSWORD_FALLBACK "your-fallback-password"

#define MQTT_HOST "your-hivemq-host"
#define MQTT_PORT 8883
#define MQTT_USERNAME "your-mqtt-username"
#define MQTT_PASSWORD "your-mqtt-password"

#define DEVICE_ID "1"
#define DEVICE_KEY ""
#define SCHEDULE_ID_FALLBACK "1"

#define FIRMWARE_VERSION "1.0.0"
#define HARDWARE_VERSION "esp32-dosys-v1"

#define EDGE_SERVICE_KEY "replace-with-local-edge-service-key"
