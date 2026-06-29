#pragma once

#include <Arduino.h>

namespace Dosys {

class ButtonDriver {
  public:
    void begin(uint8_t pin);
    void update(uint32_t nowMs);
    bool pressedEdge();
    bool isPressed() const { return pressedState_; }

  private:
    static void IRAM_ATTR handleInterrupt();
    void bufferPress(uint32_t nowMs);

    uint8_t pin_ = 0;
    bool stableState_ = true;
    bool lastRawState_ = true;
    bool pressedState_ = false;
    bool edgePressed_ = false;
    volatile bool interruptFlag_ = false;
    uint32_t lastRawChangeMs_ = 0;
    uint32_t lastBufferedPressMs_ = 0;

    static ButtonDriver *instance_;
};

}  // namespace Dosys
