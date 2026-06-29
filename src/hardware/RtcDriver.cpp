#include "RtcDriver.h"

namespace Dosys {

bool RtcDriver::isReasonableDateTime(const DateTime &value) {
    return value.year() >= 2024 && value.year() <= 2035 &&
           value.month() >= 1 && value.month() <= 12 &&
           value.day() >= 1 && value.day() <= 31 &&
           value.hour() >= 0 && value.hour() <= 23 &&
           value.minute() >= 0 && value.minute() <= 59 &&
           value.second() >= 0 && value.second() <= 59;
}

bool RtcDriver::begin(TwoWire &wire) {
    available_ = rtc_.begin(&wire);
    if (available_ && rtc_.lostPower()) {
        hasValidTime_ = false;
    }
    return available_;
}

DateTime RtcDriver::now() {
    if (!available_) {
        return hasValidTime_ ? lastValidTime_ : DateTime(F(__DATE__), F(__TIME__));
    }

    DateTime current = rtc_.now();
    if (!isReasonableDateTime(current)) {
        return hasValidTime_ ? lastValidTime_ : DateTime(F(__DATE__), F(__TIME__));
    }

    lastValidTime_ = current;
    hasValidTime_ = true;
    return current;
}

String RtcDriver::nowIsoUtc() {
    DateTime t = now();
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02dZ",
             t.year(), t.month(), t.day(), t.hour(), t.minute(), t.second());
    return String(buffer);
}

bool RtcDriver::setFromIso8601(const String &iso8601) {
    if (!available_ || iso8601.length() < 19) {
        return false;
    }
    int year = iso8601.substring(0, 4).toInt();
    int month = iso8601.substring(5, 7).toInt();
    int day = iso8601.substring(8, 10).toInt();
    int hour = iso8601.substring(11, 13).toInt();
    int minute = iso8601.substring(14, 16).toInt();
    int second = iso8601.substring(17, 19).toInt();
    DateTime adjusted(year, month, day, hour, minute, second);
    if (!isReasonableDateTime(adjusted)) {
        return false;
    }
    rtc_.adjust(adjusted);
    lastValidTime_ = adjusted;
    hasValidTime_ = true;
    return true;
}

bool RtcDriver::setFromUtcIso8601AsLima(const String &utcIso8601, String *localIsoOut) {
    if (!available_ || utcIso8601.length() < 19) {
        return false;
    }

    int year = utcIso8601.substring(0, 4).toInt();
    int month = utcIso8601.substring(5, 7).toInt();
    int day = utcIso8601.substring(8, 10).toInt();
    int hour = utcIso8601.substring(11, 13).toInt();
    int minute = utcIso8601.substring(14, 16).toInt();
    int second = utcIso8601.substring(17, 19).toInt();

    DateTime utc(year, month, day, hour, minute, second);
    if (!isReasonableDateTime(utc)) {
        return false;
    }

    DateTime lima = utc - TimeSpan(0, 5, 0, 0);
    if (!isReasonableDateTime(lima)) {
        return false;
    }

    rtc_.adjust(lima);
    lastValidTime_ = lima;
    hasValidTime_ = true;

    if (localIsoOut != nullptr) {
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d",
                 lima.year(), lima.month(), lima.day(), lima.hour(), lima.minute(), lima.second());
        *localIsoOut = String(buffer);
    }
    return true;
}

}  // namespace Dosys
