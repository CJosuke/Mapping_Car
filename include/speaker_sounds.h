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

    void playHappy1();
    void playHappy2();
    void playAngry1();
    void playAngry2();
    void playSleepy();
    void playHigh();
    void playSad();
    void playAnnoyed();
    void playCurious1();
    void playCurious2();
    void playExcited();
    void playFocused();
    void playPlayful();
    void playProud();
    void playRelaxed();
    void playConfused();
    void playNervous();
    void playWarning();
    void playVictory();
    void playIdle();
    void playSurprised();
    void playCalm();
    void playDetermined();
    void playCheerful();
    void playConfident();
    void playDreamy();

    bool playSoundByName(const char *name);
    void printSoundCatalog(Stream &out);
} // namespace speaker_sounds
