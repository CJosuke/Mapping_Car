#pragma once

#include <Arduino.h>

enum class AppLanguage : uint8_t
{
    English = 0,
    Spanish = 1,
    Kiswahili = 2,
};

enum class TextKey : uint8_t
{
    Motion,
    Autonomous,
    Sounds,
    Map,
    Help,
    Back,
    Play,
    Character,
    Difficulty,
    Exit,
    StartSession,
    Distance,
    Target,
    Stop,
    Stopping,
    DinoRun,
    DinoHelp,
    TopScore,
    TotalDeaths,
    LeftRightChanges,
    Status,
    Connect,
    Disconnect,
    StepperOn,
    StepperOff,
    TelemetryOn,
    TelemetryOff,
    RobotNotConnected,
    Starting,
    Language,
    Brightness,
    Saturation,
    JoystickCalibration,
    GyroTracker,
    OrientationLock,
    On,
    Off,
    Settings,
    Unavailable,
    English,
    Spanish,
    Kiswahili,
    GameOver,
    Score,
    NewBest,
    Best,
    PressRetry,
    HoldMenu,
};

const char *tr(TextKey key, AppLanguage language);
const char *languageDisplayName(AppLanguage value, AppLanguage displayLanguage);
