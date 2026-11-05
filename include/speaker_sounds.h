#pragma once

#include <Arduino.h>

namespace speaker_sounds
{
    void begin(uint8_t speakerPin, uint8_t pwmChannel = 6, uint8_t pwmResolutionBits = 10);
    void stop();

    void playHappy();
    void playMad();
    void playThinking();
    void playCurious();
} // namespace speaker_sounds
