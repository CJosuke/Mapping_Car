#include "mapril_control_app.h"
#include "color_utils.h"

namespace
{
    constexpr uint8_t MENU_ITEMS = 6;
    constexpr uint8_t MENU_MOTION = 0;
    constexpr uint8_t MENU_AUTONOMOUS = 1;
    constexpr uint8_t MENU_SOUNDS = 2;
    constexpr uint8_t MENU_MAP = 3;
    constexpr uint8_t MENU_HELP = 4;
    constexpr uint8_t MENU_BACK = 5;

    constexpr uint8_t SOUND_ITEMS = 7;
    constexpr uint8_t HELP_MENU_ITEMS = 3;
    constexpr uint8_t MAP_MENU_ITEMS = 3;

    constexpr float JOYSTICK_MOTION_DEADZONE = 0.06f;
    constexpr int MOTOR_MIN_POWER = 120;
    constexpr int MOTOR_MAX_POWER = 170;
    constexpr int POWER_SEND_STEP = 4;

    const char *soundCommands[SOUND_ITEMS] = {
        "!happy1", "!angry1", "!thinking", "!curious1", "!sleepy", "!high", "!sad"};

    const TextKey soundKeys[SOUND_ITEMS] = {
        TextKey::Sounds, TextKey::Sounds, TextKey::Sounds, TextKey::Sounds,
        TextKey::Sounds, TextKey::Sounds, TextKey::Sounds};
}

void MaprilControlApp::begin(Adafruit_ST7789 &display, BleSerialClient &bt, const Callbacks &callbacks)
{
    display_ = &display;
    bt_ = &bt;
    callbacks_ = callbacks;
    refreshMapLabels();
    state_.menuNeedsRefresh = true;
}

void MaprilControlApp::setLanguage(AppLanguage language)
{
    if (language_ != language)
    {
        language_ = language;
        state_.menuNeedsRefresh = true;
    }
}

void MaprilControlApp::setSaturation(uint8_t percent)
{
    const uint8_t clamped = static_cast<uint8_t>(constrain(percent, 0, 100));
    if (saturation_ != clamped)
    {
        saturation_ = clamped;
        state_.menuNeedsRefresh = true;
    }
}

void MaprilControlApp::setJoystickCenters(int x, int y)
{
    joystickCenterX_ = x;
    joystickCenterY_ = y;
}

void MaprilControlApp::setRobotConnected(bool connected, const char *statusText)
{
    statusText_ = statusText;
    if (!connected)
    {
        state_.motionMode = false;
    }
}

void MaprilControlApp::drawHeader(const char *title)
{
    display_->setTextSize(2);
    display_->setTextColor(saturate565(ST77XX_CYAN, saturation_));
    display_->setCursor(8, 8);
    display_->print(title);

    display_->setTextColor(saturate565(ST77XX_WHITE, saturation_));
    display_->setCursor(display_->width() - 12 * 8, 8);
    display_->print("R: ");
    display_->print(statusText_);
    display_->drawFastHLine(0, 30, display_->width(), saturate565(ST77XX_WHITE, saturation_));
}

void MaprilControlApp::drawRow(int16_t y, int16_t height, uint8_t size, const String &text, bool selected)
{
    display_->fillRect(0, y, display_->width(), height, selected ? saturate565(ST77XX_CYAN, saturation_) : ST77XX_BLACK);
    display_->setTextSize(size);
    display_->setTextColor(selected ? ST77XX_BLACK : saturate565(ST77XX_WHITE, saturation_));
    display_->setCursor(12, y + (height - (8 * size)) / 2);
    display_->print(text);
}

void MaprilControlApp::refreshMapLabels()
{
}

void MaprilControlApp::returnToMainMenu()
{
    state_.motionMode = false;
    state_.soundMode = false;
    state_.mapMode = false;
    state_.helpMode = false;
    state_.selectedIndex = 0;
    state_.menuNeedsRefresh = true;
}

float MaprilControlApp::normalizeAxis(int raw, int center) const
{
    constexpr int ADC_MAX = 4095;
    const int delta = raw - center;
    const int span = (delta >= 0) ? (ADC_MAX - center) : center;
    if (span <= 0)
    {
        return 0.0f;
    }
    return constrain(static_cast<float>(delta) / static_cast<float>(span), -1.0f, 1.0f);
}

int MaprilControlApp::wheelPowerFromFraction(float fraction) const
{
    const float magnitude = fabsf(fraction);
    if (magnitude < 0.03f)
    {
        return 0;
    }
    const int power = MOTOR_MIN_POWER + static_cast<int>(magnitude * static_cast<float>(MOTOR_MAX_POWER - MOTOR_MIN_POWER));
    return (fraction < 0.0f) ? -power : power;
}

void MaprilControlApp::updateMotionMode(int xRaw, int yRaw, bool switchPressed)
{
    if (switchPressed && !state_.lastSwitchState)
    {
        if (callbacks_.sendDrive != nullptr)
        {
            callbacks_.sendDrive(0, 0, true);
        }
        state_.motionMode = false;
        state_.menuNeedsRefresh = true;
        return;
    }

    const float x = normalizeAxis(xRaw, joystickCenterX_);
    const float y = -normalizeAxis(yRaw, joystickCenterY_);
    const float mag = sqrtf((x * x) + (y * y));

    float left = 0.0f;
    float right = 0.0f;
    if (mag > JOYSTICK_MOTION_DEADZONE)
    {
        const float scale = (fminf(mag, 1.0f) - JOYSTICK_MOTION_DEADZONE) / (1.0f - JOYSTICK_MOTION_DEADZONE);
        const float dx = x / mag;
        const float dy = y / mag;
        left = (dy + dx) * scale;
        right = (dy - dx) * scale;

        const float peak = fmaxf(fabsf(left), fabsf(right));
        if (peak > 1.0f)
        {
            left /= peak;
            right /= peak;
        }
    }

    if (callbacks_.sendDrive != nullptr)
    {
        callbacks_.sendDrive(wheelPowerFromFraction(left), wheelPowerFromFraction(right), false);
    }
    state_.lastSwitchState = switchPressed;
}

void MaprilControlApp::updateSoundMenu(int xRaw, int yRaw, bool switchPressed, int deadzone)
{
    const int xDelta = xRaw - joystickCenterX_;
    const int yDelta = joystickCenterY_ - yRaw;

    if (abs(xDelta) > deadzone)
    {
        if (!state_.soundExitSelected)
        {
            if (xDelta < 0)
            {
                state_.soundIndex = (state_.soundIndex == 0) ? (SOUND_ITEMS - 1) : (state_.soundIndex - 1);
            }
            else
            {
                state_.soundIndex = (state_.soundIndex + 1) % SOUND_ITEMS;
            }
            state_.menuNeedsRefresh = true;
        }
        delay(150);
    }

    if (abs(yDelta) > deadzone)
    {
        state_.soundExitSelected = (yDelta < 0);
        state_.menuNeedsRefresh = true;
        delay(150);
    }

    if (switchPressed && !state_.lastSwitchState)
    {
        if (state_.soundExitSelected)
        {
            returnToMainMenu();
        }
        else if (bt_ != nullptr && bt_->connected())
        {
            bt_->println(soundCommands[state_.soundIndex]);
            state_.menuNeedsRefresh = true;
        }
    }

    state_.lastSwitchState = switchPressed;
}

void MaprilControlApp::updateHelpMenu(int yRaw, bool switchPressed, int deadzone)
{
    const int yDelta = yRaw - joystickCenterY_;
    if (abs(yDelta) > deadzone)
    {
        if (yDelta < 0)
        {
            state_.helpIndex = (state_.helpIndex == 0) ? (HELP_MENU_ITEMS - 1) : (state_.helpIndex - 1);
        }
        else
        {
            state_.helpIndex = (state_.helpIndex + 1) % HELP_MENU_ITEMS;
        }
        state_.menuNeedsRefresh = true;
        delay(180);
    }

    if (switchPressed && !state_.lastSwitchState)
    {
        if (state_.helpIndex == HELP_MENU_ITEMS - 1)
        {
            returnToMainMenu();
        }
        else if (state_.helpIndex == 1)
        {
            if (bt_ != nullptr && bt_->connected())
            {
                bt_->disconnect();
            }
            else if (callbacks_.requestConnect != nullptr)
            {
                callbacks_.requestConnect();
            }
            state_.menuNeedsRefresh = true;
        }
    }

    state_.lastSwitchState = switchPressed;
}

void MaprilControlApp::updateMapMenu(int yRaw, bool switchPressed, int deadzone)
{
    const int yDelta = yRaw - joystickCenterY_;
    if (abs(yDelta) > deadzone)
    {
        if (yDelta < 0)
        {
            state_.mapIndex = (state_.mapIndex == 0) ? (MAP_MENU_ITEMS - 1) : (state_.mapIndex - 1);
        }
        else
        {
            state_.mapIndex = (state_.mapIndex + 1) % MAP_MENU_ITEMS;
        }
        state_.menuNeedsRefresh = true;
        delay(180);
    }

    if (switchPressed && !state_.lastSwitchState)
    {
        if (state_.mapIndex == MAP_MENU_ITEMS - 1)
        {
            returnToMainMenu();
        }
        else if (state_.mapIndex == 0)
        {
            state_.lidarStepperEnabled = !state_.lidarStepperEnabled;
            if (bt_ != nullptr)
            {
                bt_->write(state_.lidarStepperEnabled ? 'L' : 'K');
                bt_->write('\n');
            }
            state_.menuNeedsRefresh = true;
        }
        else if (state_.mapIndex == 1)
        {
            state_.liveTelemetryEnabled = !state_.liveTelemetryEnabled;
            if (bt_ != nullptr)
            {
                bt_->write('V');
                bt_->write('\n');
            }
            state_.menuNeedsRefresh = true;
        }
    }

    state_.lastSwitchState = switchPressed;
}

void MaprilControlApp::onIncomingLine(const String &line)
{
    if (line.indexOf("[LIDAR] sweep complete") >= 0)
    {
        if (state_.lidarStepperEnabled)
        {
            state_.lidarStepperEnabled = false;
            state_.menuNeedsRefresh = true;
        }
        return;
    }

    if (state_.liveTelemetryEnabled && line.startsWith("IMU"))
    {
        liveTelemetryText_ = line;
        state_.menuNeedsRefresh = true;
    }
}

MaprilAction MaprilControlApp::updateFromJoystick(int xRaw, int yRaw, bool switchPressed, int deadzone)
{
    if (state_.selectedIndex == MENU_SOUNDS && state_.soundMode)
    {
        updateSoundMenu(xRaw, yRaw, switchPressed, deadzone);
        return MaprilAction::None;
    }
    if (state_.selectedIndex == MENU_MAP && state_.mapMode)
    {
        updateMapMenu(yRaw, switchPressed, deadzone);
        return MaprilAction::None;
    }
    if (state_.selectedIndex == MENU_HELP && state_.helpMode)
    {
        updateHelpMenu(yRaw, switchPressed, deadzone);
        return MaprilAction::None;
    }
    if (state_.motionMode && state_.selectedIndex == MENU_MOTION)
    {
        updateMotionMode(xRaw, yRaw, switchPressed);
        return MaprilAction::None;
    }

    const int yDelta = yRaw - joystickCenterY_;
    if (abs(yDelta) > deadzone)
    {
        if (yDelta < 0)
        {
            state_.selectedIndex = (state_.selectedIndex == 0) ? 0 : (state_.selectedIndex - 1);
        }
        else
        {
            state_.selectedIndex = (state_.selectedIndex >= MENU_ITEMS - 1) ? (MENU_ITEMS - 1) : (state_.selectedIndex + 1);
        }
        state_.menuNeedsRefresh = true;
        delay(200);
    }

    if (switchPressed && !state_.lastSwitchState)
    {
        if (state_.selectedIndex == MENU_MOTION)
        {
            state_.motionMode = (bt_ != nullptr && bt_->connected()) ? !state_.motionMode : false;
        }
        else if (state_.selectedIndex == MENU_AUTONOMOUS)
        {
            state_.menuNeedsRefresh = true;
            state_.lastSwitchState = switchPressed;
            return MaprilAction::OpenAutonomous;
        }
        else if (state_.selectedIndex == MENU_SOUNDS)
        {
            state_.soundMode = !state_.soundMode;
        }
        else if (state_.selectedIndex == MENU_MAP)
        {
            state_.mapMode = !state_.mapMode;
        }
        else if (state_.selectedIndex == MENU_HELP)
        {
            state_.helpMode = !state_.helpMode;
        }
        else if (state_.selectedIndex == MENU_BACK)
        {
            state_.lastSwitchState = switchPressed;
            return MaprilAction::BackHome;
        }
        state_.menuNeedsRefresh = true;
    }

    state_.lastSwitchState = switchPressed;
    return MaprilAction::None;
}

void MaprilControlApp::render()
{
    display_->fillScreen(ST77XX_BLACK);
    drawHeader("MAPril");

    const bool submenuActive = state_.soundMode || state_.helpMode || state_.mapMode;
    if (!submenuActive)
    {
        const TextKey keyMap[MENU_ITEMS] = {
            TextKey::Motion, TextKey::Autonomous, TextKey::Sounds, TextKey::Map, TextKey::Help, TextKey::Back};
        for (uint8_t i = 0; i < MENU_ITEMS; ++i)
        {
            drawRow(40 + (i * 32), 28, 2, tr(keyMap[i], language_), i == state_.selectedIndex);
        }
        return;
    }

    if (state_.soundMode && state_.selectedIndex == MENU_SOUNDS)
    {
        drawRow(44, 40, 2, tr(TextKey::Sounds, language_), false);
        drawRow(90, 46, 2, String(tr(TextKey::Sounds, language_)) + " #" + String(state_.soundIndex + 1), true);
        drawRow(180, 40, 2, tr(TextKey::Exit, language_), state_.soundExitSelected);
        return;
    }

    if (state_.helpMode && state_.selectedIndex == MENU_HELP)
    {
        drawRow(50, 46, 2, String(tr(TextKey::Status, language_)) + ": " + statusText_, state_.helpIndex == 0);
        const bool connected = (bt_ != nullptr && bt_->connected());
        drawRow(105, 46, 2, connected ? tr(TextKey::Disconnect, language_) : tr(TextKey::Connect, language_), state_.helpIndex == 1);
        drawRow(160, 46, 2, tr(TextKey::Exit, language_), state_.helpIndex == 2);
        return;
    }

    if (state_.mapMode && state_.selectedIndex == MENU_MAP)
    {
        drawRow(44, 46, 2, state_.lidarStepperEnabled ? tr(TextKey::StepperOn, language_) : tr(TextKey::StepperOff, language_), state_.mapIndex == 0);
        drawRow(94, 46, 2, state_.liveTelemetryEnabled ? tr(TextKey::TelemetryOn, language_) : tr(TextKey::TelemetryOff, language_), state_.mapIndex == 1);
        drawRow(144, 46, 2, tr(TextKey::Exit, language_), state_.mapIndex == 2);

        if (state_.liveTelemetryEnabled && liveTelemetryText_.length() > 0)
        {
            display_->setTextSize(2);
            display_->setTextColor(saturate565(ST77XX_WHITE, saturation_));
            display_->setCursor(8, 200);
            display_->print(liveTelemetryText_.substring(0, 26));
        }
    }
}
