#pragma once

#include <stddef.h>
#include <stdint.h>

#include <Arduino.h>

enum class EyeAnimationId : uint8_t
{
    IDLE_SOFT,
    READY_FORWARD,
    CAUTIOUS_BACKWARD,
    TURN_LEFT_GLANCE,
    TURN_RIGHT_GLANCE,
    DOUBLE_BLINK,
    LOOK_AROUND,
    EYEBROW_BOUNCE,
    CURIOUS,
    SLEEPY,
    SURPRISED,
    FOCUSED,
    WINK_LEFT,
    WINK_RIGHT,
    SHY,
    EXCITED,
    DETERMINED,
    SUSPICIOUS,
    DIZZY,
    CHILL,
    NERVOUS,
    PROUD,
    SAD,
    ANGRY,
    DREAMY,
    SCAN_UP_DOWN,
    CELEBRATE,
    ALARM,
    HIGH_STONER,
    CRYING
};

struct EyeAnimationProfile
{
    EyeAnimationId id;
    const char *name;
    const char *description;

    // Shape and position deltas relative to your base eye render values.
    int8_t eyeYOffset;
    int8_t eyeHeightDelta;
    int8_t pupilOffsetX;
    int8_t pupilOffsetY;
    int8_t pupilRadiusDelta;

    // Brow expression controls.
    int8_t leftBrowTilt;
    int8_t rightBrowTilt;
    int8_t browYOffset;

    // Motion/idle behavior hints.
    bool useAutoBlink;
    bool useWaveMotion;
};

size_t eyeAnimationCount();
const EyeAnimationProfile &eyeAnimationByIndex(size_t index);
const EyeAnimationProfile *eyeAnimationById(EyeAnimationId id);
const EyeAnimationProfile *eyeAnimationByName(const char *name);

// Optional helper for debugging: prints full animation list to serial/BT stream.
void printEyeAnimationCatalog(Print &out);
