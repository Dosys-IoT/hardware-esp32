#pragma once

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

namespace Dosys {

class DfPlayerAudio {
  public:
    bool begin(HardwareSerial &serial);
    bool isAvailable() const { return available_; }
    void setVolume(uint8_t volume);
    void playTrack(uint16_t trackNumber);
    void stopAudio();
    void playTestTone();

  private:
    DFRobotDFPlayerMini dfplayer_;
    bool available_ = false;
};

}  // namespace Dosys
