#include "Sht3xSensor.h"

namespace Dosys {

#if defined(UNIT_TEST) || defined(PIO_UNIT_TESTING)
bool Sht3xSensor::begin(TwoWire &wire) {
    (void)wire;
    available_ = false;
    return false;
}

EnvironmentReading Sht3xSensor::read() {
    return EnvironmentReading{};
}
#else
bool Sht3xSensor::begin(TwoWire &wire) {
    (void)wire;
    available_ = sensor_.begin(0x44);
    if (!available_) {
        available_ = sensor_.begin(0x45);
    }
    return available_;
}

EnvironmentReading Sht3xSensor::read() {
    EnvironmentReading reading;
    if (!available_) {
        return reading;
    }
    reading.temperature = sensor_.readTemperature();
    reading.humidity = sensor_.readHumidity();
    reading.valid = !isnan(reading.temperature) && !isnan(reading.humidity);
    return reading;
}
#endif

}  // namespace Dosys
