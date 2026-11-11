#include <Arduino.h>

#include "movement.h"

namespace
{
    constexpr uint8_t RIGHT_IN1 = 26;
    constexpr uint8_t RIGHT_IN2 = 27;
    constexpr uint8_t LEFT_IN1 = 32;
    constexpr uint8_t LEFT_IN2 = 14;
}

void setup()
{
    Serial.begin(115200);
    delay(200);

    movement::begin({RIGHT_IN1, RIGHT_IN2, LEFT_IN1, LEFT_IN2});
    Serial.println("H-bridge test start");
}

void loop()
{
    Serial.println("Forward");
    movement::moveBasic(movement::WheelDirection::FORWARD, movement::WheelDirection::FORWARD, 180);
    delay(1200);

    Serial.println("Reverse");
    movement::moveBasic(movement::WheelDirection::REVERSE, movement::WheelDirection::REVERSE, 180);
    delay(1200);

    Serial.println("Turn left");
    movement::moveBasic(movement::WheelDirection::REVERSE, movement::WheelDirection::FORWARD, 180);
    delay(1200);

    Serial.println("Turn right");
    movement::moveBasic(movement::WheelDirection::FORWARD, movement::WheelDirection::REVERSE, 180);
    delay(1200);

    Serial.println("Stop");
    movement::stop();
    delay(1000);
}
