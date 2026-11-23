#include <Arduino.h>
#include <SPI.h>
#include "ble_serial_client.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

namespace
{
    constexpr char ROBOT_DEVICE_NAME[] = "MAPril_Robot";
    constexpr uint8_t STATUS_LED = 33;
    constexpr uint8_t JOYSTICK_X_PIN = 34;
    constexpr uint8_t JOYSTICK_Y_PIN = 35;
    constexpr uint8_t JOYSTICK_SWITCH_PIN = 27;
    constexpr int JOYSTICK_DEADZONE = 350;
    constexpr int JOYSTICK_CENTER = 2048;
    constexpr int ADC_MAX = 4095;

    // Proportional drive tuning. The deadzone is a fraction of full stick travel around the
    // calibrated centre. Motors stall below MOTOR_MIN_POWER, so any wheel that should move is
    // mapped into [MOTOR_MIN_POWER, MOTOR_MAX_POWER] instead of starting from 1.
    constexpr float JOYSTICK_MOTION_DEADZONE = 0.06f;
    constexpr int MOTOR_MIN_POWER = 120;
    constexpr int MOTOR_MAX_POWER = 170;
    constexpr int POWER_SEND_STEP = 4;
    constexpr uint8_t MENU_ITEMS = 4;
    static int joystickCenterX = JOYSTICK_CENTER;
    static int joystickCenterY = JOYSTICK_CENTER;
    static bool joystickCalibrated = false;

    // ST7789 SPI display on hardware VSPI: SCK/SCL = GPIO18, MOSI/SDA = GPIO23 (fixed by the core).
    constexpr uint8_t TFT_CS = 5;
    constexpr uint8_t TFT_DC = 21;
    constexpr uint8_t TFT_RST = 22;
    constexpr uint8_t TFT_BL = 4;
    constexpr uint16_t PANEL_WIDTH = 240;
    constexpr uint16_t PANEL_HEIGHT = 320;

    constexpr unsigned long BT_CONNECT_TIMEOUT_MS = 8000UL;
    constexpr unsigned long BT_TIMEOUT_OVERLAY_MS = 3000UL;

    BleSerialClient controllerBt;
    int lastSentLeftPower = 0;
    int lastSentRightPower = 0;
    bool motionOutputValid = false;
    bool lastBluetoothConnected = false;
    bool bluetoothPending = false;
    unsigned long connectionAttemptStartedMs = 0;
    bool timeoutOverlayActive = false;
    bool timeoutOverlayDrawn = false;
    unsigned long timeoutOverlayUntilMs = 0;
    Adafruit_ST7789 display(TFT_CS, TFT_DC, TFT_RST);

    const char *robotConnectionStatusText()
    {
        if (controllerBt.connected())
        {
            return "con";
        }
        if (bluetoothPending)
        {
            return "ped";
        }
        return "disc";
    }

    void logStateChange(const String &message)
    {
        static String lastMessage;
        if (lastMessage != message)
        {
            Serial.print("[CTRL] ");
            Serial.println(message);
            lastMessage = message;
        }
    }

    void logDebug(const String &message)
    {
        Serial.print("[CTRL] ");
        Serial.println(message);
    }

    const char *menuNames[MENU_ITEMS] = {
        "Motion",
        "Sounds",
        "Map",
        "Help"};

    constexpr uint8_t SOUND_ITEMS = 7;
    constexpr uint8_t SOUND_MENU_ITEMS = SOUND_ITEMS + 1;
    constexpr uint8_t HELP_ITEMS = 3;
    constexpr uint8_t HELP_MENU_ITEMS = HELP_ITEMS;
    constexpr uint8_t MAP_MENU_ITEMS = 3;

    const char *soundNames[SOUND_MENU_ITEMS] = {
        "Happy",
        "Mad",
        "Thinking",
        "Curious",
        "Sleepy",
        "High",
        "Sad",
        "Exit"};

    const char *soundCommands[SOUND_ITEMS] = {
        "!happy1",
        "!angry1",
        "!thinking",
        "!curious1",
        "!sleepy",
        "!high",
        "!sad"};

    const char *helpMessages[HELP_MENU_ITEMS] = {
        "Status",
        "Connect/Disc",
        "Exit"};

    String mapPreviewMessages[MAP_MENU_ITEMS];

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

    String liveTelemetryText;

    MenuState menuState;

    void refreshMapMenuLabels()
    {
        mapPreviewMessages[0] = menuState.lidarStepperEnabled ? "Stepper: ON" : "Stepper: OFF";
        mapPreviewMessages[1] = menuState.liveTelemetryEnabled ? "Telemetry: ON" : "Telemetry: OFF";
        mapPreviewMessages[2] = "Exit";
    }

    uint8_t clampMenuIndex(int value)
    {
        if (value < 0)
        {
            return 0;
        }
        if (value >= MENU_ITEMS)
        {
            return MENU_ITEMS - 1;
        }
        return static_cast<uint8_t>(value);
    }

    void returnToMainMenu()
    {
        menuState.motionMode = false;
        menuState.soundMode = false;
        menuState.mapMode = false;
        menuState.helpMode = false;
        menuState.selectedIndex = 0;
        refreshMapMenuLabels();
        menuState.menuNeedsRefresh = true;
    }

    void drawCentered(const char *text, uint8_t size, uint16_t color, int16_t cy)
    {
        int16_t x1, y1;
        uint16_t w, h;
        display.setTextSize(size);
        display.setTextColor(color);
        display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        display.setCursor((display.width() - w) / 2 - x1, cy - h / 2 - y1);
        display.print(text);
    }

    void drawRow(int16_t y, int16_t height, uint8_t size, const String &text, bool selected)
    {
        display.fillRect(0, y, display.width(), height, selected ? ST77XX_CYAN : ST77XX_BLACK);
        display.setTextSize(size);
        display.setTextColor(selected ? ST77XX_BLACK : ST77XX_WHITE);
        display.setCursor(12, y + (height - (8 * size)) / 2);
        display.print(text);
    }

    void renderDisplayMenu()
    {
        refreshMapMenuLabels();

        if (timeoutOverlayActive)
        {
            // Drawn once: re-filling the whole panel over SPI every loop pass would flicker.
            if (!timeoutOverlayDrawn)
            {
                display.fillScreen(ST77XX_RED);
                drawCentered("TIME", 6, ST77XX_WHITE, display.height() / 2 - 30);
                drawCentered("OUT", 6, ST77XX_WHITE, display.height() / 2 + 40);
                timeoutOverlayDrawn = true;
            }
            return;
        }

        display.fillScreen(ST77XX_BLACK);

        display.setTextSize(2);
        display.setTextColor(ST77XX_CYAN);
        display.setCursor(8, 8);
        display.print("MAPril");

        const char *statusText = robotConnectionStatusText();
        const uint16_t statusColor = controllerBt.connected() ? ST77XX_GREEN : (bluetoothPending ? ST77XX_YELLOW : ST77XX_RED);
        display.setTextColor(statusColor);
        display.setCursor(display.width() - 12 * 8, 8);
        display.print("R: ");
        display.print(statusText);

        display.drawFastHLine(0, 30, display.width(), ST77XX_WHITE);

        const bool submenuActive = menuState.soundMode || menuState.helpMode || menuState.mapMode;

        if (!submenuActive)
        {
            const int16_t menuStartY = 40;
            const int16_t itemHeight = 44;

            for (uint8_t index = 0; index < MENU_ITEMS; ++index)
            {
                String label = menuNames[index];
                if ((index == 0 && menuState.motionMode) || (index == 1 && menuState.soundMode) ||
                    (index == 2 && menuState.mapMode) || (index == 3 && menuState.helpMode))
                {
                    label += " *";
                }
                drawRow(menuStartY + (index * itemHeight), itemHeight - 4, 3, label, index == menuState.selectedIndex);
            }
        }
        else if (menuState.soundMode && menuState.selectedIndex == 1)
        {
            display.setTextSize(2);
            display.setTextColor(ST77XX_YELLOW);
            display.setCursor(12, 44);
            display.print("Sound");

            display.setTextSize(4);
            display.setTextColor(ST77XX_GREEN);
            display.setCursor(12, 88);
            display.print(soundNames[menuState.soundIndex]);

            drawRow(180, 40, 3, "Exit", menuState.soundExitSelected);
        }
        else if (menuState.helpMode && menuState.selectedIndex == 3)
        {
            const char *connectAction = controllerBt.connected() ? "Disc" : "Con";
            const int16_t rows[HELP_MENU_ITEMS] = {50, 105, 160};

            for (uint8_t index = 0; index < HELP_MENU_ITEMS; ++index)
            {
                String label;
                if (index == 0)
                {
                    label = String("Status: ") + statusText;
                }
                else if (index == 1)
                {
                    label = connectAction;
                }
                else
                {
                    label = "Exit";
                }
                drawRow(rows[index], 46, 3, label, index == menuState.helpIndex);
            }
        }
        else if (menuState.mapMode && menuState.selectedIndex == 2)
        {
            const int16_t rows[MAP_MENU_ITEMS] = {44, 94, 144};

            for (uint8_t index = 0; index < MAP_MENU_ITEMS; ++index)
            {
                String label;
                if (index == 0)
                {
                    label = String("Stepper: ") + (menuState.lidarStepperEnabled ? "ON" : "OFF");
                }
                else if (index == 1)
                {
                    label = String("Telemetry: ") + (menuState.liveTelemetryEnabled ? "ON" : "OFF");
                }
                else
                {
                    label = "Exit";
                }
                drawRow(rows[index], 46, 3, label, index == menuState.mapIndex);
            }

            if (menuState.liveTelemetryEnabled && liveTelemetryText.length() > 0)
            {
                display.setTextSize(2);
                display.setTextColor(ST77XX_WHITE);
                display.setCursor(8, 200);
                display.print(liveTelemetryText.substring(0, 26));
            }
        }
    }

    void printMenu()
    {
        Serial.println();
        Serial.println("=== Controller Menu ===");
        Serial.print("Robot: ");
        Serial.println(robotConnectionStatusText());

        for (uint8_t index = 0; index < MENU_ITEMS; ++index)
        {
            const bool selected = (index == menuState.selectedIndex);
            Serial.print(selected ? "> " : "  ");
            Serial.print(menuNames[index]);
            if (index == 0 && menuState.motionMode)
            {
                Serial.print(" [ACTIVE]");
            }
            if (index == 1 && menuState.soundMode)
            {
                Serial.print(" [ACTIVE]");
            }
            Serial.println(selected ? " <" : "");
        }

        if (menuState.soundMode && menuState.selectedIndex == 1)
        {
            Serial.println("--- Sounds ---");
            for (uint8_t index = 0; index < SOUND_ITEMS; ++index)
            {
                const bool selected = (!menuState.soundExitSelected && index == menuState.soundIndex);
                Serial.print(selected ? "> " : "  ");
                Serial.print(soundNames[index]);
                Serial.println(selected ? " <" : "");
            }
            const bool selectedExit = menuState.soundExitSelected;
            Serial.print(selectedExit ? "> " : "  ");
            Serial.println("Exit");
            Serial.println("---------------");
        }

        if (menuState.helpMode && menuState.selectedIndex == 3)
        {
            Serial.println("--- Help ---");
            for (uint8_t index = 0; index < HELP_MENU_ITEMS; ++index)
            {
                const bool selected = (index == menuState.helpIndex);
                Serial.print(selected ? "> " : "  ");
                if (index == 0)
                {
                    Serial.print("Status: ");
                    Serial.println(robotConnectionStatusText());
                }
                else if (index == 1)
                {
                    Serial.println(controllerBt.connected() ? "Disc" : "Con");
                }
                else
                {
                    Serial.println("Exit");
                }
            }
            Serial.println("------------");
        }

        if (menuState.mapMode && menuState.selectedIndex == 2)
        {
            Serial.println("--- Map ---");
            for (uint8_t index = 0; index < MAP_MENU_ITEMS; ++index)
            {
                const bool selected = (index == menuState.mapIndex);
                Serial.print(selected ? "> " : "  ");
                Serial.print(mapPreviewMessages[index]);
                if (index == 0)
                {
                    Serial.print(menuState.lidarStepperEnabled ? " [ON]" : " [OFF]");
                }
                if (index == 1)
                {
                    Serial.print(menuState.liveTelemetryEnabled ? " [ON]" : " [OFF]");
                }
                Serial.println(selected ? " <" : "");
            }

            if (menuState.liveTelemetryEnabled && controllerBt.connected())
            {
                while (controllerBt.available() > 0)
                {
                    String incoming = controllerBt.readStringUntil('\n');
                    incoming.trim();
                    if (incoming.length() > 0)
                    {
                        liveTelemetryText = incoming;
                        Serial.print("BT telemetry: ");
                        Serial.println(incoming);
                    }
                }
            }
            Serial.println("-----------");
        }

        Serial.println("======================");
        Serial.println("Use joystick up/down to move, press button to select.");
    }

    void startBluetoothConnectionAttempt()
    {
        if (controllerBt.connected() || bluetoothPending)
        {
            return;
        }

        bluetoothPending = true;
        connectionAttemptStartedMs = millis();
        const bool connectSucceeded = controllerBt.connect(ROBOT_DEVICE_NAME);
        logDebug(String("bt conn req: ") + ROBOT_DEVICE_NAME + " -> " + (connectSucceeded ? "OK" : "FAIL"));

        if (!connectSucceeded)
        {
            bluetoothPending = false;
            timeoutOverlayActive = true;
            timeoutOverlayUntilMs = millis() + BT_TIMEOUT_OVERLAY_MS;
            logStateChange("robot connect failed");
            menuState.menuNeedsRefresh = true;
            return;
        }

        menuState.menuNeedsRefresh = true;
    }

    void ensureBluetoothConnection()
    {
        const bool connected = controllerBt.connected();

        if (connected != lastBluetoothConnected)
        {
            lastBluetoothConnected = connected;
            bluetoothPending = false;
            menuState.menuNeedsRefresh = true;

            if (connected)
            {
                logStateChange(String("robot con: ") + ROBOT_DEVICE_NAME);
            }
            else
            {
                logStateChange(String("robot disc: ") + ROBOT_DEVICE_NAME);
            }
        }

        if (connected)
        {
            return;
        }

        if (!bluetoothPending)
        {
            return;
        }

        if ((millis() - connectionAttemptStartedMs) >= BT_CONNECT_TIMEOUT_MS)
        {
            bluetoothPending = false;
            controllerBt.disconnect();
            timeoutOverlayActive = true;
            timeoutOverlayUntilMs = millis() + BT_TIMEOUT_OVERLAY_MS;
            logStateChange("robot timeout");
            menuState.menuNeedsRefresh = true;
        }
    }

    // Sends "#<left>,<right>\n" (each -255..255, negative = reverse). Only sent when a wheel changes
    // by at least POWER_SEND_STEP or the robot flips between stopped and moving.
    void sendDriveCommand(int left, int right, bool force)
    {
        if (!controllerBt.connected())
        {
            return;
        }

        const bool stopNow = (left == 0 && right == 0);
        const bool stopBefore = (lastSentLeftPower == 0 && lastSentRightPower == 0);
        const bool changed = !motionOutputValid || (stopNow != stopBefore) ||
                             (abs(left - lastSentLeftPower) >= POWER_SEND_STEP) ||
                             (abs(right - lastSentRightPower) >= POWER_SEND_STEP);
        if (!changed && !force)
        {
            return;
        }

        char buffer[24];
        const int length = snprintf(buffer, sizeof(buffer), "#%d,%d\n", left, right);
        controllerBt.write(reinterpret_cast<const uint8_t *>(buffer), static_cast<size_t>(length));

        if (!motionOutputValid || stopNow != stopBefore)
        {
            logStateChange(String("Drive -> L=") + left + " R=" + right);
        }
        lastSentLeftPower = left;
        lastSentRightPower = right;
        motionOutputValid = true;
    }

    void stopDriveOutput()
    {
        sendDriveCommand(0, 0, true);
        motionOutputValid = false;
    }

    // Signed fraction -1..1 of the stick travel on one side of the calibrated centre. Each side is
    // normalised separately because the centre is rarely exactly mid-range.
    float normalizeAxis(int raw, int center)
    {
        const int delta = raw - center;
        const int span = (delta >= 0) ? (ADC_MAX - center) : center;
        if (span <= 0)
        {
            return 0.0f;
        }
        return constrain(static_cast<float>(delta) / static_cast<float>(span), -1.0f, 1.0f);
    }

    int wheelPowerFromFraction(float fraction)
    {
        const float magnitude = fabsf(fraction);
        if (magnitude < 0.03f)
        {
            return 0;
        }
        const int power = MOTOR_MIN_POWER + static_cast<int>(magnitude * static_cast<float>(MOTOR_MAX_POWER - MOTOR_MIN_POWER));
        return (fraction < 0.0f) ? -power : power;
    }

    void calibrateJoystickCenter()
    {
        if (joystickCalibrated)
        {
            return;
        }

        long xTotal = 0;
        long yTotal = 0;

        for (int sample = 0; sample < 25; ++sample)
        {
            xTotal += analogRead(JOYSTICK_X_PIN);
            yTotal += analogRead(JOYSTICK_Y_PIN);
            delay(10);
        }

        joystickCenterX = static_cast<int>(xTotal / 25L);
        joystickCenterY = static_cast<int>(yTotal / 25L);
        joystickCalibrated = true;

        logStateChange(String("Joystick center calibrated: X=") + joystickCenterX + " Y=" + joystickCenterY);
    }

    void updateMotionModeFromJoystick()
    {
        const int xValue = analogRead(JOYSTICK_X_PIN);
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (switchPressed && !menuState.lastSwitchState)
        {
            stopDriveOutput();
            menuState.motionMode = false;
            menuState.menuNeedsRefresh = true;
            logStateChange("Motion mode exited.");
            return;
        }

        // Stick position relative to the calibrated centre: x right-positive, y forward-positive.
        const float x = normalizeAxis(xValue, joystickCenterX);
        const float y = -normalizeAxis(yValue, joystickCenterY);
        const float stickMagnitude = sqrtf((x * x) + (y * y));

        float left = 0.0f;
        float right = 0.0f;

        if (stickMagnitude > JOYSTICK_MOTION_DEADZONE)
        {
            // Distance from centre (0 at the deadzone edge, 1 at full deflection) sets how hard to drive.
            const float scale = (fminf(stickMagnitude, 1.0f) - JOYSTICK_MOTION_DEADZONE) / (1.0f - JOYSTICK_MOTION_DEADZONE);
            const float directionX = x / stickMagnitude;
            const float directionY = y / stickMagnitude;

            // Arcade mix: forward = y, turn = x. North drives both wheels equally, east spins in place
            // (left forward, right reverse), and north-east keeps the right wheel still while the left
            // drives, which turns right more gently than east.
            left = (directionY + directionX) * scale;
            right = (directionY - directionX) * scale;

            const float peak = fmaxf(fabsf(left), fabsf(right));
            if (peak > 1.0f)
            {
                left /= peak;
                right /= peak;
            }
        }

        sendDriveCommand(wheelPowerFromFraction(left), wheelPowerFromFraction(right), false);
        menuState.lastSwitchState = switchPressed;
    }

    void sendBluetoothTextCommand(const char *command)
    {
        if (!controllerBt.connected())
        {
            return;
        }

        controllerBt.println(command);
        logStateChange(String("BT -> ") + command);
    }

    void updateSoundMenuFromJoystick()
    {
        const int xValue = analogRead(JOYSTICK_X_PIN);
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const int xDelta = xValue - joystickCenterX;
        const int yDelta = joystickCenterY - yValue;

        if (abs(xDelta) > JOYSTICK_DEADZONE)
        {
            if (!menuState.soundExitSelected)
            {
                if (xDelta < 0)
                {
                    if (menuState.soundIndex == 0)
                    {
                        menuState.soundIndex = SOUND_ITEMS - 1;
                    }
                    else
                    {
                        --menuState.soundIndex;
                    }
                }
                else
                {
                    menuState.soundIndex = (menuState.soundIndex + 1) % SOUND_ITEMS;
                }
                menuState.menuNeedsRefresh = true;
            }
            delay(150);
        }

        if (abs(yDelta) > JOYSTICK_DEADZONE)
        {
            menuState.soundExitSelected = (yDelta < 0);
            menuState.menuNeedsRefresh = true;
            delay(150);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (menuState.soundExitSelected)
            {
                logStateChange("Exit sound menu.");
                returnToMainMenu();
            }
            else
            {
                const char *soundCommand = soundCommands[menuState.soundIndex];
                logStateChange(String("Playing sound: ") + soundNames[menuState.soundIndex]);
                sendBluetoothTextCommand(soundCommand);
                menuState.menuNeedsRefresh = true;
            }
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateHelpMenuFromJoystick()
    {
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const int yDelta = yValue - joystickCenterY;

        if (abs(yDelta) > JOYSTICK_DEADZONE)
        {
            if (yDelta < 0)
            {
                if (menuState.helpIndex == 0)
                {
                    menuState.helpIndex = HELP_MENU_ITEMS - 1;
                }
                else
                {
                    --menuState.helpIndex;
                }
            }
            else
            {
                menuState.helpIndex = (menuState.helpIndex + 1) % HELP_MENU_ITEMS;
            }
            menuState.menuNeedsRefresh = true;
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (menuState.helpIndex == HELP_MENU_ITEMS - 1)
            {
                logStateChange("Exit help menu.");
                returnToMainMenu();
            }
            else if (menuState.helpIndex == 1)
            {
                if (controllerBt.connected())
                {
                    controllerBt.disconnect();
                    logStateChange("robot disc");
                }
                else
                {
                    startBluetoothConnectionAttempt();
                    logStateChange(String("robot con req: ") + ROBOT_DEVICE_NAME);
                }
                menuState.menuNeedsRefresh = true;
            }
            else
            {
                logStateChange("help status");
                menuState.menuNeedsRefresh = true;
            }
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateMapMenuFromJoystick()
    {
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const int yDelta = yValue - joystickCenterY;

        if (abs(yDelta) > JOYSTICK_DEADZONE)
        {
            if (yDelta < 0)
            {
                if (menuState.mapIndex == 0)
                {
                    menuState.mapIndex = MAP_MENU_ITEMS - 1;
                }
                else
                {
                    --menuState.mapIndex;
                }
            }
            else
            {
                menuState.mapIndex = (menuState.mapIndex + 1) % MAP_MENU_ITEMS;
            }
            menuState.menuNeedsRefresh = true;
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (menuState.mapIndex == MAP_MENU_ITEMS - 1)
            {
                logStateChange("Exit map menu.");
                returnToMainMenu();
            }
            else if (menuState.mapIndex == 0)
            {
                menuState.lidarStepperEnabled = !menuState.lidarStepperEnabled;
                const char command = menuState.lidarStepperEnabled ? 'L' : 'K';
                controllerBt.write(command);
                controllerBt.write('\n');
                logStateChange(menuState.lidarStepperEnabled ? "Lidar stepper enabled." : "Lidar stepper disabled.");
                refreshMapMenuLabels();
                menuState.menuNeedsRefresh = true;
            }
            else if (menuState.mapIndex == 1)
            {
                menuState.liveTelemetryEnabled = !menuState.liveTelemetryEnabled;
                controllerBt.write('V');
                controllerBt.write('\n');
                logStateChange(menuState.liveTelemetryEnabled ? "Live telemetry enabled." : "Live telemetry disabled.");
                refreshMapMenuLabels();
                menuState.menuNeedsRefresh = true;
            }
            else
            {
                logStateChange(String("Map preview: ") + mapPreviewMessages[menuState.mapIndex]);
                menuState.menuNeedsRefresh = true;
            }
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateMenuFromJoystick()
    {
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const int yDelta = yValue - joystickCenterY;

        if (menuState.selectedIndex == 1 && menuState.soundMode)
        {
            updateSoundMenuFromJoystick();
            return;
        }

        if (menuState.selectedIndex == 2 && menuState.mapMode)
        {
            updateMapMenuFromJoystick();
            return;
        }

        if (menuState.selectedIndex == 3 && menuState.helpMode)
        {
            updateHelpMenuFromJoystick();
            return;
        }

        if (abs(yDelta) > JOYSTICK_DEADZONE)
        {
            if (yDelta < 0)
            {
                menuState.selectedIndex = clampMenuIndex(static_cast<int>(menuState.selectedIndex) - 1);
            }
            else
            {
                menuState.selectedIndex = clampMenuIndex(static_cast<int>(menuState.selectedIndex) + 1);
            }
            menuState.menuNeedsRefresh = true;
            delay(200);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (menuState.selectedIndex == 0)
            {
                if (!controllerBt.connected())
                {
                    logStateChange("Motion blocked: robot disc");
                }
                else
                {
                    menuState.motionMode = !menuState.motionMode;
                    logStateChange(menuState.motionMode ? "Motion mode enabled." : "Motion mode disabled.");
                }
            }
            else if (menuState.selectedIndex == 1)
            {
                menuState.soundMode = !menuState.soundMode;
                logStateChange(menuState.soundMode ? "Sound menu enabled." : "Sound menu closed.");
            }
            else if (menuState.selectedIndex == 2)
            {
                menuState.mapMode = !menuState.mapMode;
                logStateChange(menuState.mapMode ? "Map menu enabled." : "Map menu closed.");
            }
            else if (menuState.selectedIndex == 3)
            {
                menuState.helpMode = !menuState.helpMode;
                logStateChange(menuState.helpMode ? "Help menu enabled." : "Help menu closed.");
            }
            else
            {
                logStateChange(String("Selected: ") + menuNames[menuState.selectedIndex]);
            }
            menuState.menuNeedsRefresh = true;
        }

        menuState.lastSwitchState = switchPressed;
    }
}

void setup()
{
    pinMode(STATUS_LED, OUTPUT);
    pinMode(JOYSTICK_SWITCH_PIN, INPUT_PULLUP);

    Serial.begin(115200);
    delay(300);

    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);

    display.init(PANEL_WIDTH, PANEL_HEIGHT);
    display.setRotation(1); // landscape: 320 x 240
    Serial.println("[CTRL] ST7789 display ready.");

    display.fillScreen(ST77XX_BLACK);
    drawCentered("MAPril", 5, ST77XX_CYAN, display.height() / 2 - 20);
    drawCentered("controller", 4, ST77XX_WHITE, display.height() / 2 + 25);
    delay(1500);

    controllerBt.begin("MAPril_Controller");
    logDebug("Controller boot completed.");
    logDebug(String("Target robot: ") + ROBOT_DEVICE_NAME);
    logDebug(String("Joystick center: X=") + joystickCenterX + " Y=" + joystickCenterY);
    renderDisplayMenu();
}

void loop()
{
    calibrateJoystickCenter();
    digitalWrite(STATUS_LED, HIGH);
    ensureBluetoothConnection();

    int linkReason = 0;
    uint32_t linkUpMs = 0;
    if (controllerBt.takeDisconnectEvent(linkReason, linkUpMs))
    {
        logDebug(String("robot link lost after ") + String(linkUpMs / 1000.0f, 1) + " s: " +
                 BleSerialClient::describeDisconnect(linkReason) + " (reason 0x" + String(linkReason, HEX) + ")");
    }

    if (timeoutOverlayActive)
    {
        if (millis() >= timeoutOverlayUntilMs)
        {
            timeoutOverlayActive = false;
            timeoutOverlayDrawn = false;
            menuState.menuNeedsRefresh = true;
        }
        else
        {
            renderDisplayMenu();
            digitalWrite(STATUS_LED, LOW);
            delay(25);
            return;
        }
    }

    if (menuState.motionMode && !controllerBt.connected())
    {
        menuState.motionMode = false;
        motionOutputValid = false;
        menuState.menuNeedsRefresh = true;
        logStateChange("Motion disabled: robot disc");
    }

    if (menuState.motionMode && menuState.selectedIndex == 0)
    {
        updateMotionModeFromJoystick();
    }
    else
    {
        updateMenuFromJoystick();
    }

    if (menuState.menuNeedsRefresh)
    {
        printMenu();
        renderDisplayMenu();
        menuState.menuNeedsRefresh = false;
    }

    digitalWrite(STATUS_LED, LOW);
    delay(25);
}
