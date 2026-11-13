#include <Arduino.h>
#include <Wire.h>
#include <BluetoothSerial.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace
{
    constexpr char ROBOT_DEVICE_NAME[] = "MAPril_Robot";
    constexpr char BT_PAIR_PIN[] = "1234";
    constexpr uint8_t STATUS_LED = 33;
    constexpr uint8_t JOYSTICK_X_PIN = 34;
    constexpr uint8_t JOYSTICK_Y_PIN = 35;
    constexpr uint8_t JOYSTICK_SWITCH_PIN = 27;
    constexpr int JOYSTICK_DEADZONE = 350;
    constexpr int JOYSTICK_CENTER = 2048;
    constexpr uint8_t MENU_ITEMS = 4;
    static int joystickCenterX = JOYSTICK_CENTER;
    static int joystickCenterY = JOYSTICK_CENTER;
    static bool joystickCalibrated = false;

    constexpr uint8_t OLED_SDA_PIN = 21;
    constexpr uint8_t OLED_SCL_PIN = 22;
    constexpr uint8_t OLED_ADDRESS = 0x3C;
    constexpr uint8_t OLED_WIDTH = 128;
    constexpr uint8_t OLED_HEIGHT = 64;

    constexpr unsigned long BT_CONNECT_TIMEOUT_MS = 8000UL;
    constexpr unsigned long BT_TIMEOUT_OVERLAY_MS = 3000UL;

    BluetoothSerial controllerBt;
    char lastMotionCommand = '\0';
    bool lastBluetoothConnected = false;
    bool bluetoothPending = false;
    unsigned long connectionAttemptStartedMs = 0;
    bool timeoutOverlayActive = false;
    unsigned long timeoutOverlayUntilMs = 0;
    Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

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

    void renderOledMenu()
    {
        refreshMapMenuLabels();
        display.clearDisplay();

        if (timeoutOverlayActive)
        {
            display.fillRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SSD1306_WHITE);
            display.setTextColor(SSD1306_BLACK);
            display.setTextSize(2);
            display.setCursor(22, 18);
            display.println("TIME");
            display.setCursor(30, 40);
            display.println("OUT");
            display.display();
            return;
        }

        display.setTextColor(SSD1306_WHITE);
        display.setTextSize(1);

        display.setCursor(0, 0);
        display.print("MAPril");

        display.setCursor(86, 0);
        display.print("R:");
        display.setCursor(98, 0);
        display.print(robotConnectionStatusText());

        display.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);

        const bool submenuActive = menuState.soundMode || menuState.helpMode || menuState.mapMode;

        if (!submenuActive)
        {
            const uint8_t menuStartY = 16;
            const uint8_t itemHeight = 11;

            for (uint8_t index = 0; index < MENU_ITEMS; ++index)
            {
                const bool selected = (index == menuState.selectedIndex);
                const uint8_t y = menuStartY + (index * itemHeight);

                if (selected)
                {
                    display.fillRect(0, y, OLED_WIDTH, itemHeight, SSD1306_WHITE);
                    display.setTextColor(SSD1306_BLACK);
                }
                else
                {
                    display.setTextColor(SSD1306_WHITE);
                }

                display.setCursor(8, y + 2);
                display.print(menuNames[index]);

                if (index == 0 && menuState.motionMode)
                {
                    display.print(" *");
                }
                if (index == 1 && menuState.soundMode)
                {
                    display.print(" *");
                }
                if (index == 2 && menuState.mapMode)
                {
                    display.print(" *");
                }
                if (index == 3 && menuState.helpMode)
                {
                    display.print(" *");
                }
            }
        }
        else if (menuState.soundMode && menuState.selectedIndex == 1)
        {
            display.setCursor(6, 15);
            display.print("Sound");

            display.setTextColor(SSD1306_WHITE);
            display.setCursor(8, 32);
            display.print(soundNames[menuState.soundIndex]);

            display.setTextColor(SSD1306_WHITE);
            if (menuState.soundExitSelected)
            {
                display.fillRect(0, 44, OLED_WIDTH, 10, SSD1306_WHITE);
                display.setTextColor(SSD1306_BLACK);
                display.setCursor(8, 46);
                display.print("Exit");
            }
            else
            {
                display.setTextColor(SSD1306_WHITE);
                display.setCursor(8, 46);
                display.print("Exit");
            }
        }
        else if (menuState.helpMode && menuState.selectedIndex == 3)
        {
            const char *statusText = robotConnectionStatusText();
            const char *connectAction = controllerBt.connected() ? "Disc" : "Con";
            const uint8_t rows[HELP_MENU_ITEMS] = {18, 30, 42};

            for (uint8_t index = 0; index < HELP_MENU_ITEMS; ++index)
            {
                const bool selected = (index == menuState.helpIndex);
                const uint8_t y = rows[index];

                if (selected)
                {
                    display.fillRect(0, y, OLED_WIDTH, 8, SSD1306_WHITE);
                    display.setTextColor(SSD1306_BLACK);
                }
                else
                {
                    display.setTextColor(SSD1306_WHITE);
                }

                display.setCursor(8, y);
                if (index == 0)
                {
                    display.print("Status: ");
                    display.print(statusText);
                }
                else if (index == 1)
                {
                    display.print(connectAction);
                }
                else
                {
                    display.print("Exit");
                }
            }
        }
        else if (menuState.mapMode && menuState.selectedIndex == 2)
        {
            const uint8_t rows[MAP_MENU_ITEMS] = {18, 30, 42};

            for (uint8_t index = 0; index < MAP_MENU_ITEMS; ++index)
            {
                const bool selected = (index == menuState.mapIndex);
                const uint8_t y = rows[index];

                if (selected)
                {
                    display.fillRect(0, y, OLED_WIDTH, 8, SSD1306_WHITE);
                    display.setTextColor(SSD1306_BLACK);
                }
                else
                {
                    display.setTextColor(SSD1306_WHITE);
                }

                display.setCursor(8, y);
                if (index == 0)
                {
                    display.print("Stepper: ");
                    display.print(menuState.lidarStepperEnabled ? "ON" : "OFF");
                }
                else if (index == 1)
                {
                    display.print("Telemetry: ");
                    display.print(menuState.liveTelemetryEnabled ? "ON" : "OFF");
                }
                else
                {
                    display.print("Exit");
                }
            }

            if (menuState.liveTelemetryEnabled && liveTelemetryText.length() > 0)
            {
                display.setCursor(4, 54);
                display.print(liveTelemetryText.substring(0, 18));
            }
        }

        display.display();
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

    void sendBluetoothMotionCommand(char command)
    {
        if (!controllerBt.connected())
        {
            return;
        }

        if (lastMotionCommand == command)
        {
            return;
        }

        lastMotionCommand = command;
        controllerBt.write(command);
        controllerBt.write('\n');
        logStateChange(String("BT -> ") + command);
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
        const int deltaX = xValue - joystickCenterX;
        const int deltaY = joystickCenterY - yValue;

        if (switchPressed && !menuState.lastSwitchState)
        {
            menuState.motionMode = false;
            menuState.menuNeedsRefresh = true;
            logStateChange("Motion mode exited.");
            return;
        }

        const float magnitude = constrain(sqrtf(static_cast<float>(deltaX * deltaX + deltaY * deltaY)) / 2048.0f, 0.0f, 1.0f);
        char command = 'X';

        if (magnitude > 0.02f)
        {
            if (abs(deltaY) >= abs(deltaX))
            {
                command = (deltaY > 0) ? 'W' : 'S';
            }
            else
            {
                command = (deltaX > 0) ? 'D' : 'A';
            }
        }

        sendBluetoothMotionCommand(command);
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

    Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
    if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS))
    {
        Serial.println("[CTRL] OLED init failed.");
    }
    else
    {
        Serial.println("[CTRL] SSD1306 OLED ready.");
    }

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(24, 24);
    display.println("MAPril");
    display.setCursor(18, 36);
    display.println("Controller");
    display.display();

    controllerBt.begin("MAPril_Controller");
    controllerBt.setPin(BT_PAIR_PIN, sizeof(BT_PAIR_PIN) - 1);
    logDebug("Controller boot completed.");
    logDebug(String("BT pair pin: ") + BT_PAIR_PIN);
    logDebug(String("Target robot: ") + ROBOT_DEVICE_NAME);
    logDebug(String("Joystick center: X=") + joystickCenterX + " Y=" + joystickCenterY);
    renderOledMenu();
}

void loop()
{
    calibrateJoystickCenter();
    digitalWrite(STATUS_LED, HIGH);
    ensureBluetoothConnection();

    if (timeoutOverlayActive)
    {
        if (millis() >= timeoutOverlayUntilMs)
        {
            timeoutOverlayActive = false;
            menuState.menuNeedsRefresh = true;
        }
        else
        {
            renderOledMenu();
            digitalWrite(STATUS_LED, LOW);
            delay(25);
            return;
        }
    }

    if (menuState.motionMode && !controllerBt.connected())
    {
        menuState.motionMode = false;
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
        renderOledMenu();
        menuState.menuNeedsRefresh = false;
    }

    digitalWrite(STATUS_LED, LOW);
    delay(25);
}
