#pragma once

#include <Arduino.h>
#include "map.h"
#include "speaker_sounds.h"

enum class RobotCommand : uint8_t
{
    NONE = 0,
    FORWARD,
    BACKWARD,
    TURN_LEFT,
    TURN_RIGHT,
    STOP,
    SPEED_1,
    SPEED_2,
    SPEED_3,
    SOUND_HAPPY,
    SOUND_MAD,
    SOUND_THINKING,
    SOUND_CURIOUS,
    SOUND_SLEEPY,
    SOUND_HIGH,
    SOUND_SAD,
    MAP_TOGGLE,
    START_SELF_DRIVE,
    MAP_DUMP,
    HELP,
    DISCONNECT_BLUETOOTH,
    STEPPER_START,
    STEPPER_STOP,
    TELEMETRY_TOGGLE
};

RobotCommand parseCommand(char input);
const char *commandName(RobotCommand command);
void printCommandHelp(Stream &out);
void sendMapDataOverBluetooth(Stream &btOut, const robot_map::MapBuilder &map);
