#include "settings_app.h"
#include "color_utils.h"

namespace
{
    constexpr uint8_t kRows = 7; // brightness, saturation, calibration, language, gyro tracker, orientation lock, back
    constexpr int16_t kRowYStart = 28;
    constexpr int16_t kRowStep = 30;
    constexpr int16_t kRowHeight = 26;
}

void SettingsApp::setAccelSample(float ax, float ay, float az, bool available)
{
    const bool changed = (accelAvailable_ != available) ||
                         (fabsf(accelX_ - ax) > 0.02f) ||
                         (fabsf(accelY_ - ay) > 0.02f) ||
                         (fabsf(accelZ_ - az) > 0.02f);

    accelAvailable_ = available;
    accelX_ = ax;
    accelY_ = ay;
    accelZ_ = az;

    if (changed && gyroTrackerEnabled_)
    {
        needsRefresh_ = true;
    }
}

void SettingsApp::begin(Adafruit_ST7789 &display)
{
    display_ = &display;
    needsRefresh_ = true;
}

void SettingsApp::setLanguage(AppLanguage language)
{
    if (language_ != language)
    {
        language_ = language;
        needsRefresh_ = true;
    }
}

void SettingsApp::drawRow(int16_t y, int16_t h, uint8_t size, const String &text, bool selected)
{
    const uint16_t selectedColor = saturate565(ST77XX_CYAN, saturation_);
    display_->fillRect(0, y, display_->width(), h, selected ? selectedColor : ST77XX_BLACK);
    display_->setTextSize(size);
    display_->setTextColor(selected ? ST77XX_BLACK : ST77XX_WHITE);
    display_->setCursor(12, y + (h - (8 * size)) / 2);
    display_->print(text);
}

SettingsAction SettingsApp::update(int xDelta, int yDelta, bool switchPressed, int deadzone)
{
    if (abs(yDelta) > deadzone)
    {
        if (yDelta < 0)
        {
            selectedRow_ = (selectedRow_ == 0) ? (kRows - 1) : (selectedRow_ - 1);
        }
        else
        {
            selectedRow_ = (selectedRow_ + 1) % kRows;
        }
        needsRefresh_ = true;
        delay(180);
    }

    if (abs(xDelta) > deadzone)
    {
        if (selectedRow_ == 0)
        {
            brightness_ = static_cast<uint8_t>(constrain(static_cast<int>(brightness_) + ((xDelta > 0) ? 5 : -5), 0, 100));
            needsRefresh_ = true;
            delay(130);
        }
        else if (selectedRow_ == 1)
        {
            saturation_ = static_cast<uint8_t>(constrain(static_cast<int>(saturation_) + ((xDelta > 0) ? 5 : -5), 0, 100));
            needsRefresh_ = true;
            delay(130);
        }
        else if (selectedRow_ == 3)
        {
            const int next = static_cast<int>(language_) + ((xDelta > 0) ? 1 : -1);
            language_ = static_cast<AppLanguage>((next + 3) % 3);
            needsRefresh_ = true;
            delay(160);
        }
        else if (selectedRow_ == 4)
        {
            gyroTrackerEnabled_ = !gyroTrackerEnabled_;
            needsRefresh_ = true;
            delay(160);
        }
    }

    if (switchPressed && !lastSwitchPressed_)
    {
        if (selectedRow_ == 5)
        {
            orientationLockEnabled_ = !orientationLockEnabled_;
            needsRefresh_ = true;
        }
        else if (selectedRow_ == 6)
        {
            lastSwitchPressed_ = switchPressed;
            return SettingsAction::Back;
        }
    }

    lastSwitchPressed_ = switchPressed;
    return SettingsAction::None;
}

void SettingsApp::render()
{
    display_->fillScreen(ST77XX_BLACK);

    const String rows[kRows] = {
        String(tr(TextKey::Brightness, language_)) + ": " + brightness_ + "%",
        String(tr(TextKey::Saturation, language_)) + ": " + saturation_ + "%",
        String(tr(TextKey::JoystickCalibration, language_)),
        String(tr(TextKey::Language, language_)) + ": " + languageDisplayName(language_, language_),
        String(tr(TextKey::GyroTracker, language_)) + ": " + tr(gyroTrackerEnabled_ ? TextKey::On : TextKey::Off, language_),
        String(tr(TextKey::OrientationLock, language_)) + ": " + tr(orientationLockEnabled_ ? TextKey::On : TextKey::Off, language_),
        String(tr(TextKey::Back, language_))};

    for (uint8_t i = 0; i < kRows; ++i)
    {
        drawRow(kRowYStart + (i * kRowStep), kRowHeight, 2, rows[i], i == selectedRow_);
    }

    const int16_t rowY = kRowYStart + (2 * kRowStep);
    display_->setTextSize(1);
    display_->setTextColor(saturate565(0x9CF3, saturation_));
    display_->setCursor(display_->width() - 96, rowY + 22);
    display_->print(tr(TextKey::Unavailable, language_));

    if (gyroTrackerEnabled_)
    {
        display_->setTextSize(1);
        display_->setTextColor(saturate565(ST77XX_YELLOW, saturation_));
        if (!accelAvailable_)
        {
            display_->setCursor(8, 214);
            display_->print("IMU ");
            display_->print(tr(TextKey::Unavailable, language_));
        }
        else
        {
            display_->setCursor(8, 206);
            display_->print("AX:");
            display_->print(accelX_, 2);
            display_->print(" AY:");
            display_->print(accelY_, 2);
            display_->setCursor(8, 218);
            display_->print("AZ:");
            display_->print(accelZ_, 2);
            display_->print(" g");
        }
    }
}
