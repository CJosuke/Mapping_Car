#include "eye_animations.h"

#include <string.h>

namespace
{
    constexpr EyeAnimationProfile kEyeAnimations[] = {
        {EyeAnimationId::IDLE_SOFT, "idle_soft", "Calm idle gaze with relaxed eyebrows.", 0, 0, 0, 0, 0, 0, 0, -1, true, true},
        {EyeAnimationId::READY_FORWARD, "ready_forward", "Wide eyes and confident brows for forward movement.", -2, 3, 0, 3, 1, -3, -3, 0, true, false},
        {EyeAnimationId::CAUTIOUS_BACKWARD, "cautious_backward", "Narrow eyes and raised pupils for reverse caution.", 3, -8, 0, -5, -1, 2, 2, -3, true, false},
        {EyeAnimationId::TURN_LEFT_GLANCE, "turn_left_glance", "Eyes strongly glance left with asymmetric eyebrows.", 1, -3, -8, 0, 0, -2, 2, 0, true, false},
        {EyeAnimationId::TURN_RIGHT_GLANCE, "turn_right_glance", "Eyes strongly glance right with asymmetric eyebrows.", 1, -3, 8, 0, 0, 2, -2, 0, true, false},
        {EyeAnimationId::DOUBLE_BLINK, "double_blink", "Two quick blinks for a playful idle beat.", 0, -16, 0, 0, -4, 0, 0, 0, false, false},
        {EyeAnimationId::LOOK_AROUND, "look_around", "Side-to-side scan motion when waiting.", 0, 0, 0, 0, 0, 0, 0, 0, true, true},
        {EyeAnimationId::EYEBROW_BOUNCE, "eyebrow_bounce", "Short eyebrow bounce for expressive idling.", 0, 0, 0, 0, 0, 0, 0, -4, true, false},
        {EyeAnimationId::CURIOUS, "curious", "One brow up and slight right glance.", -1, 1, 3, -1, 0, -4, 1, -2, true, true},
        {EyeAnimationId::SLEEPY, "sleepy", "Lower eyelids and slow drift.", 3, -12, 0, 1, -2, 1, 1, 1, false, true},
        {EyeAnimationId::SURPRISED, "surprised", "Very open eyes with lifted eyebrows.", -3, 6, 0, -2, 2, -4, -4, -3, true, false},
        {EyeAnimationId::FOCUSED, "focused", "Compact pupils and intense brows.", 0, -2, 0, 2, -2, -3, -3, -1, true, false},

        {EyeAnimationId::WINK_LEFT, "wink_left", "Left eye wink expression.", 1, -10, -2, 0, -3, 0, -2, 0, false, false},
        {EyeAnimationId::WINK_RIGHT, "wink_right", "Right eye wink expression.", 1, -10, 2, 0, -3, -2, 0, 0, false, false},
        {EyeAnimationId::SHY, "shy", "Eyes glance down with soft brows.", 2, -4, -1, 6, -1, 1, 1, 2, true, true},
        {EyeAnimationId::EXCITED, "excited", "Very wide eyes and high-energy brows.", -4, 8, 0, -1, 2, -5, -5, -4, true, false},
        {EyeAnimationId::DETERMINED, "determined", "Forward locked gaze with firm brows.", -1, 1, 0, 1, -1, -4, -4, -2, true, false},
        {EyeAnimationId::SUSPICIOUS, "suspicious", "Side-eye with uneven eyebrows.", 1, -6, 7, -1, -1, 3, -4, 0, true, false},
        {EyeAnimationId::DIZZY, "dizzy", "Tiny pupils and heavy lid drop.", 4, -14, 0, 0, -4, 2, 2, 2, false, true},
        {EyeAnimationId::CHILL, "chill", "Half-lidded relaxed gaze.", 3, -9, 0, 2, -2, 1, 1, 1, true, true},
        {EyeAnimationId::NERVOUS, "nervous", "Lifted pupils with pinched brows.", 2, -7, -2, -6, -2, 3, 3, -2, true, true},
        {EyeAnimationId::PROUD, "proud", "Slightly raised chin look and strong brows.", -2, 2, 0, -3, 1, -3, -1, -2, true, false},
        {EyeAnimationId::SAD, "sad", "Low-energy eyes and worried brow shape.", 3, -10, 0, 3, -1, 4, 4, 2, true, true},
        {EyeAnimationId::ANGRY, "angry", "Narrowed eyes with hard downward brows.", 1, -11, 0, -1, -2, -6, -6, -1, true, false},
        {EyeAnimationId::DREAMY, "dreamy", "Floating gaze with soft lifted brows.", -1, -1, 2, -2, 0, -1, -1, -3, true, true},
        {EyeAnimationId::SCAN_UP_DOWN, "scan_up_down", "Vertical scanning look for searching behavior.", 0, -3, 0, 5, -1, -1, -1, 0, true, true},
        {EyeAnimationId::CELEBRATE, "celebrate", "Party mode with bright, open eyes.", -3, 7, 0, -2, 2, -4, -4, -3, true, false},
        {EyeAnimationId::ALARM, "alarm", "Emergency alert look with sharp, focused brows.", -1, -4, 0, -4, -1, -5, -5, -2, true, false},
        {EyeAnimationId::HIGH_STONER, "high_stoner", "Lazy lids, drifting pupils, and mellow expression.", 4, -13, 1, 2, -2, 2, 2, 2, false, true},
        {EyeAnimationId::CRYING, "crying", "Heavy eyelids and downcast pupils for crying expression.", 2, -10, 0, 4, -1, 4, 4, 1, true, true},
    };

    constexpr size_t kEyeAnimationCount = sizeof(kEyeAnimations) / sizeof(kEyeAnimations[0]);

    const EyeAnimationProfile kFallbackAnimation = {
        EyeAnimationId::IDLE_SOFT,
        "idle_soft",
        "Fallback profile.",
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        true,
        true};
} // namespace

size_t eyeAnimationCount()
{
    return kEyeAnimationCount;
}

const EyeAnimationProfile &eyeAnimationByIndex(size_t index)
{
    if (index >= kEyeAnimationCount)
    {
        return kFallbackAnimation;
    }

    return kEyeAnimations[index];
}

const EyeAnimationProfile *eyeAnimationById(EyeAnimationId id)
{
    for (size_t i = 0; i < kEyeAnimationCount; ++i)
    {
        if (kEyeAnimations[i].id == id)
        {
            return &kEyeAnimations[i];
        }
    }

    return nullptr;
}

const EyeAnimationProfile *eyeAnimationByName(const char *name)
{
    if (name == nullptr)
    {
        return nullptr;
    }

    for (size_t i = 0; i < kEyeAnimationCount; ++i)
    {
        if (strcmp(kEyeAnimations[i].name, name) == 0)
        {
            return &kEyeAnimations[i];
        }
    }

    return nullptr;
}

void printEyeAnimationCatalog(Print &out)
{
    out.println("Eye Animation Catalog:");

    for (size_t i = 0; i < kEyeAnimationCount; ++i)
    {
        out.print("- ");
        out.print(kEyeAnimations[i].name);
        out.print(": ");
        out.println(kEyeAnimations[i].description);
    }
}
