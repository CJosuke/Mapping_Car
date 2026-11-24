#pragma once

#include <Arduino.h>
#include <Adafruit_ST7789.h>
#include "ui_text.h"

enum class SettingsAction : uint8_t
{
    None = 0,
    Back,
};

class SettingsApp
{
public:
    void begin(Adafruit_ST7789 &display);
    void setLanguage(AppLanguage language);
    AppLanguage language() const { return language_; }
    void markRefresh() { needsRefresh_ = true; }
    bool needsRefresh() const { return needsRefresh_; }
    void clearRefresh() { needsRefresh_ = false; }
    uint8_t brightness() const { return brightness_; }
    uint8_t saturation() const { return saturation_; }
    bool gyroTrackerEnabled() const { return gyroTrackerEnabled_; }
    bool orientationLockEnabled() const { return orientationLockEnabled_; }
    void setAccelSample(float ax, float ay, float az, bool available);

    SettingsAction update(int xDelta, int yDelta, bool switchPressed, int deadzone);
    void render();

private:
    void drawRow(int16_t y, int16_t h, uint8_t size, const String &text, bool selected);

    Adafruit_ST7789 *display_ = nullptr;
    AppLanguage language_ = AppLanguage::English;
    bool needsRefresh_ = true;
    bool lastSwitchPressed_ = false;
    uint8_t selectedRow_ = 0;
    uint8_t brightness_ = 100;
    uint8_t saturation_ = 100;
    bool gyroTrackerEnabled_ = false;
    bool orientationLockEnabled_ = false;
    bool accelAvailable_ = false;
    float accelX_ = 0.0f;
    float accelY_ = 0.0f;
    float accelZ_ = 0.0f;
};
