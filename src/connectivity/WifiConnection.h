#pragma once

#include <Arduino.h>
#include <WiFi.h>

namespace Dosys {

class WifiConnection {
  public:
    void begin();
    void update(uint32_t nowMs);
    bool connected() const;
    String activeSsid() const;
    int32_t rssi() const;

  private:
    enum class Profile : uint8_t {
        Primary,
        Fallback,
    };

    void scanNetworks() const;
    void startProfile(Profile profile, uint32_t nowMs);
    void switchProfile(uint32_t nowMs, const char *reasonLabel);
    const char *ssidFor(Profile profile) const;
    const char *passwordFor(Profile profile) const;
    const char *profileName(Profile profile) const;
    const char *disconnectReasonName(uint8_t reason) const;
    bool isFallbackPotentiallyIncompatible(wifi_auth_mode_t encryption) const;
    static void handleWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info);

    Profile activeProfile_ = Profile::Primary;
    uint32_t lastAttemptMs_ = 0;
    uint32_t attemptStartedMs_ = 0;
    bool switchRequested_ = false;
    uint8_t lastDisconnectReason_ = 0;
    bool started_ = false;

    static WifiConnection *instance_;
};

}  // namespace Dosys
