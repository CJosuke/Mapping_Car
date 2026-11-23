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
    case '0':
        return RobotCommand::DISCONNECT_BLUETOOTH;
    case 'K':
    case 'k':
        return RobotCommand::STEPPER_STOP;
    case 'L':
    case 'l':
        return RobotCommand::STEPPER_START;
    case 'V':
    case 'v':
        return RobotCommand::TELEMETRY_TOGGLE;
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
    case 'B':
    case 'b':
        return RobotCommand::SOUND_SLEEPY;
    case 'Y':
    case 'y':
        return RobotCommand::SOUND_HIGH;
    case 'Q':
    case 'q':
        return RobotCommand::SOUND_SAD;
    case 'R':
    case 'r':
        return RobotCommand::MAP_TOGGLE;
    case 'G':
    case 'g':
        return RobotCommand::START_SELF_DRIVE;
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
    case RobotCommand::SOUND_SLEEPY:
        return "SOUND_SLEEPY";
    case RobotCommand::SOUND_HIGH:
        return "SOUND_HIGH";
    case RobotCommand::SOUND_SAD:
        return "SOUND_SAD";
    case RobotCommand::MAP_TOGGLE:
        return "MAP_TOGGLE";
    case RobotCommand::START_SELF_DRIVE:
        return "START_SELF_DRIVE";
    case RobotCommand::MAP_DUMP:
        return "MAP_DUMP";
    case RobotCommand::HELP:
        return "HELP";
    case RobotCommand::DISCONNECT_BLUETOOTH:
        return "DISCONNECT_BLUETOOTH";
    case RobotCommand::STEPPER_START:
        return "STEPPER_START";
    case RobotCommand::STEPPER_STOP:
        return "STEPPER_STOP";
    case RobotCommand::TELEMETRY_TOGGLE:
        return "TELEMETRY_TOGGLE";
    case RobotCommand::NONE:
    default:
        return "NONE";
    }
}

void printCommandHelp(Stream &out)
{
    out.println("Commands:");
    out.println("  W/A/S/D            : move");
    out.println("  X                  : stop");
    out.println("  1/2/3              : speed level");
    out.println("  0                  : disconnect Bluetooth");
    out.println("  K/L                : stop/start lidar stepper");
    out.println("  V                  : toggle live IMU/Lidar telemetry");
    out.println("  J/M/T/C            : quick sounds (happy1, angry1, thinking, curious1)");
    out.println("  B/Y/Q              : quick sounds (sleepy, high, sad)");
    out.println("  R                  : start/stop mapping session");
    out.println("  G                  : start/stop 5m autonomous drive (dumps map on stop)");
    out.println("  P                  : send map data over Bluetooth");
    out.println("  H or ?             : help");
    out.println("  Bluetooth text     : !happy1, !sound angry2, !sleepy, !high");
    speaker_sounds::printSoundCatalog(out);
}

void sendMapDataOverBluetooth(Stream &btOut, const robot_map::MapBuilder &map)
{
    btOut.println("MAP_BEGIN");
    btOut.println("index,timestamp_ms,lidar_step,distance_cm,scan_angle_rad,world_x,world_y,world_z,stop_point");

    const robot_map::MapPoint *pts = map.points();
    const size_t count = map.pointCount();

    // Rows are packed into ~320 byte chunks (one Bluetooth SPP packet is 330 bytes) so the stack
    // allocates one packet per ~5 rows instead of one per row, and each chunk is followed by a
    // pause that lets the Bluetooth task drain. The pause doubles when the heap is low.
    char chunk[320];
    size_t chunkLen = 0;

    for (size_t i = 0; i < count; ++i)
    {
        char row[112];
        const int rowLen = snprintf(row, sizeof(row), "%u,%lu,%ld,%.2f,%.5f,%.4f,%.4f,%.4f,%d\n",
                                    static_cast<unsigned>(i),
                                    static_cast<unsigned long>(pts[i].timestampMs),
                                    static_cast<long>(pts[i].lidarStep),
                                    static_cast<double>(pts[i].distanceCm),
                                    static_cast<double>(pts[i].scanAngleRad),
                                    static_cast<double>(pts[i].worldX),
                                    static_cast<double>(pts[i].worldY),
                                    static_cast<double>(pts[i].worldZ),
                                    pts[i].stopPoint ? 1 : 0);
        if (rowLen <= 0)
        {
            continue;
        }

        const size_t len = static_cast<size_t>(rowLen) < sizeof(row) ? static_cast<size_t>(rowLen) : sizeof(row) - 1;
        if ((chunkLen + len) > sizeof(chunk))
        {
            btOut.write(reinterpret_cast<const uint8_t *>(chunk), chunkLen);
            chunkLen = 0;
            delay(ESP.getMaxAllocHeap() < 16384U ? 40 : 12);
        }

        memcpy(chunk + chunkLen, row, len);
        chunkLen += len;
    }

    if (chunkLen > 0)
    {
        btOut.write(reinterpret_cast<const uint8_t *>(chunk), chunkLen);
        delay(12);
    }

    btOut.print("MAP_END count=");
    btOut.println(count);
}
