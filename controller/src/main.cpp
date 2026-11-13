#include <Arduino.h>

namespace
{
    constexpr uint8_t STATUS_LED = 2;
}

void setup()
{
    pinMode(STATUS_LED, OUTPUT);
    Serial.begin(115200);
    delay(100);
    Serial.println("Joystick controller booted");
}

void loop()
{
    digitalWrite(STATUS_LED, HIGH);
    delay(250);
    digitalWrite(STATUS_LED, LOW);
    delay(250);
    Serial.println("controller idle");
}
