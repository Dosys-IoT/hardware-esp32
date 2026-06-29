#include "LedController.h"
#include "../config/AppConfig.h"

namespace Dosys {

namespace {

uint8_t physicalLedForContainer(uint8_t containerNumber) {
    if (containerNumber < 1 || containerNumber > 5) {
        return 0;
    }
    return containerNumber;
}

uint8_t pinForPhysicalLed(uint8_t physicalLedNumber) {
    if (physicalLedNumber < 1 || physicalLedNumber > 5) {
        return 0;
    }
    return LED_PINS[physicalLedNumber - 1];
}

}  // namespace

void LedController::begin() {
    for (uint8_t physicalLed = 1; physicalLed <= 5; ++physicalLed) {
        uint8_t pin = pinForPhysicalLed(physicalLed);
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }
}

void LedController::allOff() {
    for (uint8_t physicalLed = 1; physicalLed <= 5; ++physicalLed) {
        uint8_t pin = pinForPhysicalLed(physicalLed);
        digitalWrite(pin, LOW);
    }
}

void LedController::stopTest() {
    testing_ = false;
    testIndex_ = 0;
    nextChangeMs_ = 0;
}

void LedController::setForContainer(uint8_t containerNumber) {
    allOff();
    turnOnContainer(containerNumber);
}

void LedController::turnOnContainer(uint8_t containerNumber) {
    stopTest();
    uint8_t physicalLed = physicalLedForContainer(containerNumber);
    if (physicalLed != 0) {
        uint8_t pin = pinForPhysicalLed(physicalLed);
        Serial.printf("[LED] on container=%u physicalLed=%u pin=%u\n", containerNumber, physicalLed, pin);
        digitalWrite(pin, HIGH);
    }
}

void LedController::turnOffContainer(uint8_t containerNumber) {
    uint8_t physicalLed = physicalLedForContainer(containerNumber);
    if (physicalLed != 0) {
        uint8_t pin = pinForPhysicalLed(physicalLed);
        Serial.printf("[LED] off container=%u pin=%u\n", containerNumber, pin);
        digitalWrite(pin, LOW);
    }
}

void LedController::startTest(uint32_t nowMs) {
    testing_ = true;
    testIndex_ = 0;
    nextChangeMs_ = nowMs;
    allOff();
}

void LedController::testSequence(uint32_t nowMs) {
    if (!testing_) {
        return;
    }
    if (nowMs < nextChangeMs_) {
        return;
    }

    allOff();
    if (testIndex_ >= 5) {
        testing_ = false;
        return;
    }

    uint8_t physicalLed = static_cast<uint8_t>(testIndex_ + 1);
    uint8_t pin = pinForPhysicalLed(physicalLed);
    Serial.printf("[LED] physicalLed=%u pin=%u test=ON\n", physicalLed, pin);
    digitalWrite(pin, HIGH);
    ++testIndex_;
    nextChangeMs_ = nowMs + DEFAULT_LED_TEST_DELAY_MS;
}

}  // namespace Dosys
