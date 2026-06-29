#pragma once

#include <Arduino.h>

namespace Dosys {

class LedController {
  public:
    void begin();
    void allOff();
    void stopTest();
    void setForContainer(uint8_t containerNumber);
    void turnOnContainer(uint8_t containerNumber);
    void turnOffContainer(uint8_t containerNumber);
    void testSequence(uint32_t nowMs);
    void startTest(uint32_t nowMs);
    bool isTesting() const { return testing_; }

  private:
    bool testing_ = false;
    uint8_t testIndex_ = 0;
    uint32_t nextChangeMs_ = 0;
};

}  // namespace Dosys
