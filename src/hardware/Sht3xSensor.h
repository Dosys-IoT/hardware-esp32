#pragma once

#include <Arduino.h>

#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
class Adafruit_SHT31 {};
#else
#include <Adafruit_SHT31.h>
#endif

namespace Dosys {

struct EnvironmentReading {
    float temperature = NAN;
    float humidity = NAN;
    bool valid = false;
};

class Sht3xSensor {
  public:
    bool begin(TwoWire &wire);
    EnvironmentReading read();
    bool isAvailable() const { return available_; }

  private:
    Adafruit_SHT31 sensor_;
    bool available_ = false;
};

}  // namespace Dosys
