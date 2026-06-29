#include "ButtonDriver.h"
#include "../config/AppConfig.h"

namespace Dosys {

ButtonDriver *ButtonDriver::instance_ = nullptr;

void IRAM_ATTR ButtonDriver::handleInterrupt() {
    if (instance_ != nullptr) {
        instance_->interruptFlag_ = true;
    }
}

void ButtonDriver::begin(uint8_t pin) {
    pin_ = pin;
    instance_ = this;
    pinMode(pin_, INPUT_PULLUP);
    stableState_ = digitalRead(pin_);
    lastRawState_ = stableState_;
    pressedState_ = stableState_ == LOW;
    edgePressed_ = false;
    interruptFlag_ = false;
    lastRawChangeMs_ = millis();
    lastBufferedPressMs_ = 0;
    attachInterrupt(digitalPinToInterrupt(pin_), handleInterrupt, FALLING);
}

void ButtonDriver::bufferPress(uint32_t nowMs) {
    if (nowMs - lastBufferedPressMs_ < BUTTON_DEBOUNCE_MS) {
        return;
    }
    edgePressed_ = true;
    lastBufferedPressMs_ = nowMs;
    Serial.println("[BUTTON] edge buffered");
}

void ButtonDriver::update(uint32_t nowMs) {
    const bool reading = digitalRead(pin_);

    if (reading != lastRawState_) {
        lastRawState_ = reading;
        lastRawChangeMs_ = nowMs;
        if (reading == LOW) {
            Serial.println("[BUTTON] raw pressed");
        }
    }

    if (interruptFlag_) {
        interruptFlag_ = false;
        bufferPress(nowMs);
    }

    if (stableState_ != reading && (nowMs - lastRawChangeMs_) >= BUTTON_DEBOUNCE_MS) {
        stableState_ = reading;
        pressedState_ = stableState_ == LOW;
        if (pressedState_) {
            bufferPress(nowMs);
        }
    }
}

bool ButtonDriver::pressedEdge() {
    const bool result = edgePressed_;
    edgePressed_ = false;
    if (result) {
        Serial.println("[BUTTON] buffered event consumed");
    }
    return result;
}

}  // namespace Dosys
