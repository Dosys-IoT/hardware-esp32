#pragma once

#include <Arduino.h>
#include <RTClib.h>

namespace Dosys {

class RtcDriver {
  public:
    bool begin(TwoWire &wire);
    bool isAvailable() const { return available_; }
    DateTime now();
    String nowIsoUtc();
    bool setFromIso8601(const String &iso8601);
    bool setFromUtcIso8601AsLima(const String &utcIso8601, String *localIsoOut = nullptr);
    bool hasValidTime() const { return hasValidTime_; }

  private:
    static bool isReasonableDateTime(const DateTime &value);
    RTC_DS3231 rtc_;
    bool available_ = false;
    bool hasValidTime_ = false;
    DateTime lastValidTime_ = DateTime(2026, 1, 1, 0, 0, 0);
};

}  // namespace Dosys
