#pragma once

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>

#include <functional>

namespace Dosys {

class MqttConnection {
  public:
    using MessageHandler = std::function<void(const String &topic, const String &payload)>;

    void begin(const char *host, uint16_t port, const char *clientId, const char *username, const char *password);
    void update(uint32_t nowMs);
    void loop();

    bool connected();
    bool publish(const String &topic, const String &payload);
    bool subscribe(const String &topic);
    int state();
    void setMessageHandler(MessageHandler handler);
    bool takeConnectedEvent();

  private:
    static void handleCallback(char *topic, byte *payload, unsigned int length);
    void connectNow();

    WiFiClientSecure secureClient_;
    PubSubClient client_;
    MessageHandler messageHandler_;
    String host_;
    String clientId_;
    String username_;
    String password_;
    uint16_t port_ = 8883;
    uint32_t lastAttemptMs_ = 0;
    bool justConnected_ = false;

    static MqttConnection *instance_;
};

}  // namespace Dosys
