#include "controller_logic.h"

RobotCommand parseCommand(char input)
{
    switch (input)
    {
    case 'W':
    case 'w':
        return RobotCommand::FORWARD;
    case 'S':
    case 's':
        return RobotCommand::BACKWARD;
    case 'A':
    case 'a':
        return RobotCommand::TURN_LEFT;
    case 'D':
    case 'd':
        return RobotCommand::TURN_RIGHT;
    case 'X':
    case 'x':
        return RobotCommand::STOP;
    case '1':
        return RobotCommand::SPEED_1;
    case '2':
        return RobotCommand::SPEED_2;
    case '3':
        return RobotCommand::SPEED_3;
    case 'J':
    case 'j':
        return RobotCommand::SOUND_HAPPY;
    case 'M':
    case 'm':
        return RobotCommand::SOUND_MAD;
    case 'T':
    case 't':
        return RobotCommand::SOUND_THINKING;
    case 'C':
    case 'c':
        return RobotCommand::SOUND_CURIOUS;
    case 'R':
    case 'r':
        return RobotCommand::MAP_TOGGLE;
    case 'P':
    case 'p':
        return RobotCommand::MAP_DUMP;
    case 'H':
    case 'h':
    case '?':
        return RobotCommand::HELP;
    default:
        return RobotCommand::NONE;
    }
}

const char *commandName(RobotCommand command)
{
    switch (command)
    {
    case RobotCommand::FORWARD:
        return "FORWARD";
    case RobotCommand::BACKWARD:
        return "BACKWARD";
    case RobotCommand::TURN_LEFT:
        return "TURN_LEFT";
    case RobotCommand::TURN_RIGHT:
        return "TURN_RIGHT";
    case RobotCommand::STOP:
        return "STOP";
    case RobotCommand::SPEED_1:
        return "SPEED_1";
    case RobotCommand::SPEED_2:
        return "SPEED_2";
    case RobotCommand::SPEED_3:
        return "SPEED_3";
    case RobotCommand::SOUND_HAPPY:
        return "SOUND_HAPPY";
    case RobotCommand::SOUND_MAD:
        return "SOUND_MAD";
    case RobotCommand::SOUND_THINKING:
        return "SOUND_THINKING";
    case RobotCommand::SOUND_CURIOUS:
        return "SOUND_CURIOUS";
    case RobotCommand::MAP_TOGGLE:
        return "MAP_TOGGLE";
    case RobotCommand::MAP_DUMP:
        return "MAP_DUMP";
    case RobotCommand::HELP:
        return "HELP";
    case RobotCommand::NONE:
    default:
        return "NONE";
    }
}

void printCommandHelp(Stream &out)
{
    out.println("Commands:");
    out.println("  W/A/S/D : move");
    out.println("  X       : stop");
    out.println("  1/2/3   : speed level");
    out.println("  J       : happy sound");
    out.println("  M       : mad sound");
    out.println("  T       : thinking sound");
    out.println("  C       : curious sound");
    out.println("  R       : start/stop mapping session");
    out.println("  P       : send map data over Bluetooth");
    out.println("  H or ?  : help");
}

void sendMapDataOverBluetooth(Stream &btOut, const robot_map::MapBuilder &map)
{
    btOut.println("MAP_BEGIN");
    btOut.println("index,timestamp_ms,lidar_step,distance_cm,scan_angle_rad,world_x,world_y,world_z");

    const robot_map::MapPoint *pts = map.points();
    const size_t count = map.pointCount();

    for (size_t i = 0; i < count; ++i)
    {
        btOut.print(i);
        btOut.print(',');
        btOut.print(pts[i].timestampMs);
        btOut.print(',');
        btOut.print(pts[i].lidarStep);
        btOut.print(',');
        btOut.print(pts[i].distanceCm, 2);
        btOut.print(',');
        btOut.print(pts[i].scanAngleRad, 5);
        btOut.print(',');
        btOut.print(pts[i].worldX, 4);
        btOut.print(',');
        btOut.print(pts[i].worldY, 4);
        btOut.print(',');
        btOut.println(pts[i].worldZ, 4);
    }

    btOut.print("MAP_END count=");
    btOut.println(count);
}
