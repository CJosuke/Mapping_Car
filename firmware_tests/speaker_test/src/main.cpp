#include <Arduino.h>

#include "speaker_sounds.h"

namespace
{
    constexpr uint8_t SPEAKER_PIN = 25;
}

void setup()
{
    Serial.begin(115200);
    delay(200);

    speaker_sounds::begin(SPEAKER_PIN);
    Serial.println("Speaker test started. Playing patterns...");
}

void loop()
{
    Serial.println("Happy");
    speaker_sounds::playHappy();
    delay(500);

    Serial.println("Mad");
    speaker_sounds::playMad();
    delay(500);

    Serial.println("Thinking");
    speaker_sounds::playThinking();
    delay(500);

    Serial.println("Curious");
    speaker_sounds::playCurious();
    delay(500);
}
