#include "WifiConnection.h"

#include "../config/AppConfig.h"
#include "../config/Secrets.h"

#include <cstring>

namespace Dosys {

WifiConnection *WifiConnection::instance_ = nullptr;

namespace {

String formatEncryptionLabel(wifi_auth_mode_t encryption) {
    switch (encryption) {
        case WIFI_AUTH_OPEN:
            return "OPEN";
        case WIFI_AUTH_WEP:
            return "WEP";
        case WIFI_AUTH_WPA_PSK:
            return "WPA";
        case WIFI_AUTH_WPA2_PSK:
            return "WPA2";
        case WIFI_AUTH_WPA_WPA2_PSK:
            return "WPA/WPA2";
        case WIFI_AUTH_WPA2_ENTERPRISE:
            return "WPA2_ENTERPRISE";
        case WIFI_AUTH_WPA3_PSK:
            return "WPA3";
        case WIFI_AUTH_WPA2_WPA3_PSK:
            return "WPA2/WPA3";
        case WIFI_AUTH_WAPI_PSK:
            return "WAPI";
        case WIFI_AUTH_WPA3_ENT_192:
            return "WPA3_ENT_192";
        default:
            return "UNKNOWN";
    }
}

bool isWpa3Family(wifi_auth_mode_t encryption) {
    return encryption == WIFI_AUTH_WPA3_PSK || encryption == WIFI_AUTH_WPA2_WPA3_PSK || encryption == WIFI_AUTH_WPA3_ENT_192;
}

}  // namespace

void WifiConnection::begin() {
    instance_ = this;
    WiFi.mode(WIFI_STA);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(true, true);
    delay(150);
    WiFi.setSleep(false);
    WiFi.onEvent(handleWifiEvent);
    scanNetworks();

    started_ = true;
    switchRequested_ = false;
    lastDisconnectReason_ = 0;
    startProfile(Profile::Primary, millis());
}

void WifiConnection::update(uint32_t nowMs) {
    if (!started_) {
        return;
    }

    if (connected()) {
        return;
    }

    if (switchRequested_ && attemptStartedMs_ != 0) {
        switchRequested_ = false;
        switchProfile(nowMs, disconnectReasonName(lastDisconnectReason_));
        return;
    }

    if (attemptStartedMs_ == 0) {
        startProfile(activeProfile_, nowMs);
        return;
    }

    if (nowMs - attemptStartedMs_ >= WIFI_RETRY_INTERVAL_MS) {
        switchProfile(nowMs, "timeout");
    }
}

bool WifiConnection::connected() const {
    return WiFi.status() == WL_CONNECTED;
}

String WifiConnection::activeSsid() const {
    return WiFi.SSID();
}

int32_t WifiConnection::rssi() const {
    return connected() ? WiFi.RSSI() : -127;
}

void WifiConnection::scanNetworks() const {
    Serial.println("[WIFI] scanning networks...");
    int count = WiFi.scanNetworks(false, true);
    if (count < 0) {
        Serial.printf("[WIFI] scan failed result=%d\n", count);
        return;
    }

    Serial.printf("[WIFI] found %d networks\n", count);
    bool foundPrimary = false;
    bool foundFallback = false;

    for (int i = 0; i < count; ++i) {
        String ssid = WiFi.SSID(i);
        int32_t rssi = WiFi.RSSI(i);
        uint8_t channel = WiFi.channel(i);
        wifi_auth_mode_t encryption = WiFi.encryptionType(i);
        String label = formatEncryptionLabel(encryption);

        Serial.printf("[WIFI] found: %s rssi=%ld channel=%u encryption=%s\n",
                      ssid.c_str(),
                      static_cast<long>(rssi),
                      static_cast<unsigned>(channel),
                      label.c_str());

        if (ssid == WIFI_SSID) {
            foundPrimary = true;
        }
        if (ssid == WIFI_SSID_FALLBACK) {
            foundFallback = true;
            if (isFallbackPotentiallyIncompatible(encryption) || channel > 13) {
                Serial.println("[WIFI] MOR_5G may not be compatible with classic ESP32. Use 2.4GHz WPA2.");
            }
        }
    }

    Serial.printf("[WIFI] primary ssid %s %s\n", WIFI_SSID, foundPrimary ? "found" : "not found");
    Serial.printf("[WIFI] fallback ssid %s %s\n", WIFI_SSID_FALLBACK, foundFallback ? "found" : "not found");
    WiFi.scanDelete();
}

void WifiConnection::startProfile(Profile profile, uint32_t nowMs) {
    activeProfile_ = profile;
    attemptStartedMs_ = nowMs;
    lastAttemptMs_ = nowMs;
    const char *ssid = ssidFor(profile);
    const char *password = passwordFor(profile);

    if (ssid == nullptr || std::strlen(ssid) == 0) {
        Serial.printf("[WIFI] %s ssid is empty\n", profileName(profile));
        return;
    }

    Serial.printf("[WIFI] trying %s: %s\n", profileName(profile), ssid);
    WiFi.begin(ssid, password);
}

void WifiConnection::switchProfile(uint32_t nowMs, const char *reasonLabel) {
    Serial.printf("[WIFI] %s failed: %s\n", profileName(activeProfile_), reasonLabel != nullptr ? reasonLabel : "unknown");
    activeProfile_ = (activeProfile_ == Profile::Primary) ? Profile::Fallback : Profile::Primary;
    startProfile(activeProfile_, nowMs);
}

const char *WifiConnection::ssidFor(Profile profile) const {
    if (profile == Profile::Primary) {
        return WIFI_SSID;
    }
    return WIFI_SSID_FALLBACK;
}

const char *WifiConnection::passwordFor(Profile profile) const {
    if (profile == Profile::Primary) {
        return WIFI_PASSWORD;
    }
    return WIFI_PASSWORD_FALLBACK;
}

const char *WifiConnection::profileName(Profile profile) const {
    return profile == Profile::Primary ? "primary" : "fallback";
}

const char *WifiConnection::disconnectReasonName(uint8_t reason) const {
    switch (reason) {
        case WIFI_REASON_AUTH_EXPIRE:
            return "AUTH_EXPIRE";
        case WIFI_REASON_AUTH_LEAVE:
            return "AUTH_LEAVE";
        case WIFI_REASON_ASSOC_EXPIRE:
            return "ASSOC_EXPIRE";
        case WIFI_REASON_NOT_AUTHED:
            return "NOT_AUTHED";
        case WIFI_REASON_AUTH_FAIL:
            return "AUTH_FAIL";
        case WIFI_REASON_ASSOC_FAIL:
            return "ASSOC_FAIL";
        case WIFI_REASON_NO_AP_FOUND:
            return "NO_AP_FOUND";
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
            return "HANDSHAKE_TIMEOUT";
        case WIFI_REASON_BEACON_TIMEOUT:
            return "BEACON_TIMEOUT";
        default:
            return "UNKNOWN";
    }
}

bool WifiConnection::isFallbackPotentiallyIncompatible(wifi_auth_mode_t encryption) const {
    return encryption == WIFI_AUTH_WPA3_PSK || encryption == WIFI_AUTH_WPA2_WPA3_PSK || encryption == WIFI_AUTH_WPA3_ENT_192;
}

void WifiConnection::handleWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
    if (instance_ == nullptr) {
        return;
    }

    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
        instance_->lastDisconnectReason_ = info.wifi_sta_disconnected.reason;
        instance_->switchRequested_ = true;
        Serial.printf("[WIFI] disconnected reason=%u (%s)\n",
                      static_cast<unsigned>(instance_->lastDisconnectReason_),
                      instance_->disconnectReasonName(instance_->lastDisconnectReason_));
    }

    if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
        instance_->switchRequested_ = false;
        instance_->lastDisconnectReason_ = 0;
        instance_->attemptStartedMs_ = 0;
        Serial.printf("[WIFI] connected to %s ip=%s rssi=%ld\n",
                      WiFi.SSID().c_str(),
                      WiFi.localIP().toString().c_str(),
                      static_cast<long>(WiFi.RSSI()));
    }
}

}  // namespace Dosys
