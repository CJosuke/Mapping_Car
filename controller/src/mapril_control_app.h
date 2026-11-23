#pragma once

#include <Arduino.h>
#include <Adafruit_ST7789.h>
#include "ble_serial_client.h"
#include "ui_text.h"

enum class MaprilAction : uint8_t
{
    None = 0,
    OpenAutonomous,
    BackHome,
};

class MaprilControlApp
{
public:
    struct Callbacks
    {
        void (*log)(const String &msg) = nullptr;
        void (*requestConnect)() = nullptr;
        void (*sendDrive)(int left, int right, bool force) = nullptr;
    };

    void begin(Adafruit_ST7789 &display, BleSerialClient &bt, const Callbacks &callbacks);
    void setLanguage(AppLanguage language);
    void setSaturation(uint8_t percent);
    void setJoystickCenters(int x, int y);
    void setRobotConnected(bool connected, const char *statusText);

    bool motionMode() const { return state_.motionMode; }
    bool needsRefresh() const { return state_.menuNeedsRefresh; }
    void clearRefresh() { state_.menuNeedsRefresh = false; }
    void markRefresh() { state_.menuNeedsRefresh = true; }

    void onIncomingLine(const String &line);
    MaprilAction updateFromJoystick(int xRaw, int yRaw, bool switchPressed, int deadzone);
    void render();

private:
    struct MenuState
    {
        uint8_t selectedIndex = 0;
        bool lastSwitchState = false;
        bool menuNeedsRefresh = true;
        bool motionMode = false;
        bool soundMode = false;
        bool helpMode = false;
        bool mapMode = false;
        bool lidarStepperEnabled = false;
        bool liveTelemetryEnabled = false;
        uint8_t soundIndex = 0;
        bool soundExitSelected = false;
        uint8_t helpIndex = 0;
        uint8_t mapIndex = 0;
    };

    void drawHeader(const char *title);
    void drawRow(int16_t y, int16_t height, uint8_t size, const String &text, bool selected);
    void refreshMapLabels();
    void returnToMainMenu();
    float normalizeAxis(int raw, int center) const;
    int wheelPowerFromFraction(float fraction) const;
    void updateMotionMode(int xRaw, int yRaw, bool switchPressed);
    void updateSoundMenu(int xRaw, int yRaw, bool switchPressed, int deadzone);
    void updateHelpMenu(int yRaw, bool switchPressed, int deadzone);
    void updateMapMenu(int yRaw, bool switchPressed, int deadzone);

    Adafruit_ST7789 *display_ = nullptr;
    BleSerialClient *bt_ = nullptr;
    Callbacks callbacks_;
    AppLanguage language_ = AppLanguage::English;
    MenuState state_;
    String liveTelemetryText_;
    String statusText_ = "disc";
    int joystickCenterX_ = 2048;
    int joystickCenterY_ = 2048;
    uint8_t saturation_ = 100;
};
