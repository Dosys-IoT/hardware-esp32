#include "DfPlayerAudio.h"

namespace Dosys {

bool DfPlayerAudio::begin(HardwareSerial &serial) {
    available_ = dfplayer_.begin(serial, true, false);
    if (available_) {
        dfplayer_.volume(12);
    }
    return available_;
}

void DfPlayerAudio::setVolume(uint8_t volume) {
    if (available_) {
        dfplayer_.volume(volume);
    }
}

void DfPlayerAudio::playTrack(uint16_t trackNumber) {
    if (available_) {
        dfplayer_.playMp3Folder(trackNumber);
    }
}

void DfPlayerAudio::stopAudio() {
    if (available_) {
        dfplayer_.stop();
    }
}

void DfPlayerAudio::playTestTone() {
    playTrack(1);
}

}  // namespace Dosys
