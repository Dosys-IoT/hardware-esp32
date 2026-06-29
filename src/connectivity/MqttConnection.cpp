#include "MqttConnection.h"

#include "../config/AppConfig.h"

#include <WiFi.h>

namespace Dosys {

MqttConnection *MqttConnection::instance_ = nullptr;

void MqttConnection::begin(const char *host, uint16_t port, const char *clientId, const char *username, const char *password) {
    host_ = host;
    port_ = port;
    clientId_ = clientId;
    username_ = username;
    password_ = password;

    secureClient_.setInsecure();
    client_.setClient(secureClient_);
    client_.setServer(host_.c_str(), port_);
    client_.setBufferSize(3072);
    client_.setKeepAlive(60);
    client_.setCallback(handleCallback);
    instance_ = this;
}

void MqttConnection::update(uint32_t nowMs) {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    if (client_.connected()) {
        return;
    }

    if (lastAttemptMs_ != 0 && nowMs - lastAttemptMs_ < MQTT_RETRY_INTERVAL_MS) {
        return;
    }

    lastAttemptMs_ = nowMs;
    connectNow();
}

void MqttConnection::loop() {
    if (client_.connected()) {
        client_.loop();
    }
}

bool MqttConnection::connected() {
    return client_.connected();
}

bool MqttConnection::publish(const String &topic, const String &payload) {
    if (!client_.connected()) {
        return false;
    }
    return client_.publish(topic.c_str(), payload.c_str());
}

bool MqttConnection::subscribe(const String &topic) {
    if (!client_.connected()) {
        return false;
    }
    return client_.subscribe(topic.c_str());
}

int MqttConnection::state() {
    return client_.state();
}

void MqttConnection::setMessageHandler(MessageHandler handler) {
    messageHandler_ = handler;
}

bool MqttConnection::takeConnectedEvent() {
    bool value = justConnected_;
    justConnected_ = false;
    return value;
}

void MqttConnection::handleCallback(char *topic, byte *payload, unsigned int length) {
    if (instance_ == nullptr || instance_->messageHandler_ == nullptr) {
        return;
    }

    String topicText = topic;
    String payloadText;
    payloadText.reserve(length + 1);
    for (unsigned int i = 0; i < length; ++i) {
        payloadText += static_cast<char>(payload[i]);
    }
    instance_->messageHandler_(topicText, payloadText);
}

void MqttConnection::connectNow() {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    if (client_.connected()) {
        return;
    }

    bool ok = false;
    if (username_.length() > 0) {
        ok = client_.connect(clientId_.c_str(), username_.c_str(), password_.c_str());
    } else {
        ok = client_.connect(clientId_.c_str());
    }

    if (ok) {
        justConnected_ = true;
    }
}

}  // namespace Dosys
