#include <Arduino.h>
#include <BluetoothSerial.h>
#include <SPI.h>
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
    constexpr uint8_t MENU_ITEMS = 4;
    static int joystickCenterX = JOYSTICK_CENTER;
    static int joystickCenterY = JOYSTICK_CENTER;
    static bool joystickCalibrated = false;

    constexpr uint8_t TFT_CS_PIN = 5;
    constexpr uint8_t TFT_DC_PIN = 2;
    constexpr uint8_t TFT_RST_PIN = 4;
    constexpr uint8_t TFT_BL_PIN = 15;
    constexpr uint16_t TFT_WIDTH = 240;
    constexpr uint16_t TFT_HEIGHT = 320;

    BluetoothSerial controllerBt;
    char lastMotionCommand = '\0';
    bool lastBluetoothConnected = false;
    Adafruit_ST7789 display(TFT_CS_PIN, TFT_DC_PIN, TFT_RST_PIN);

    void logStateChange(const String &message)
    {
        static String lastMessage;
        if (lastMessage != message)
        {
            Serial.println(message);
            lastMessage = message;
        }
    }

    const char *menuNames[MENU_ITEMS] = {
        "Motion",
        "Sounds",
        "Map",
        "Help"};

    constexpr uint8_t SOUND_ITEMS = 7;
    constexpr uint8_t SOUND_MENU_ITEMS = SOUND_ITEMS + 1;
    constexpr uint8_t HELP_ITEMS = 4;
    constexpr uint8_t HELP_MENU_ITEMS = HELP_ITEMS + 1;
    constexpr uint8_t MAP_PREVIEW_LINES = 4;
    constexpr uint8_t MAP_MENU_ITEMS = MAP_PREVIEW_LINES + 1;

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
        "Motion: move stick to drive in any direction.",
        "Speed: stick distance from center controls speed.",
        "Sounds: select a sound and press the button to play it.",
        "Map: displays robot map data when connected.",
        "Exit"};

    const char *mapPreviewMessages[MAP_MENU_ITEMS] = {
        "MAP placeholder active",
        "Waiting for robot map stream...",
        "Data will appear here when connected.",
        "Use MENU to return to the main list.",
        "Exit"};

    struct MenuState
    {
        uint8_t selectedIndex = 0;
        bool lastSwitchState = false;
        bool menuNeedsRefresh = true;
        bool motionMode = false;
        bool soundMode = false;
        bool helpMode = false;
        bool mapMode = false;
        uint8_t soundIndex = 0;
        uint8_t helpIndex = 0;
        uint8_t mapIndex = 0;
    };

    MenuState menuState;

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
        menuState.menuNeedsRefresh = true;
    }

    void renderOledMenu()
    {
        display.fillScreen(ST77XX_BLACK);
        display.setRotation(1);
        display.setTextColor(ST77XX_WHITE);
        display.setTextSize(2);
        display.setCursor(10, 10);
        display.println("MAPril");

        display.drawFastHLine(0, 35, TFT_WIDTH, ST77XX_WHITE);

        const uint8_t menuStartY = 48;
        const uint8_t itemHeight = 34;

        for (uint8_t index = 0; index < MENU_ITEMS; ++index)
        {
            const bool selected = (index == menuState.selectedIndex);
            const uint8_t y = menuStartY + (index * itemHeight);

            if (selected)
            {
                display.fillRoundRect(8, y - 2, TFT_WIDTH - 16, 24, 4, ST77XX_BLUE);
                display.setTextColor(ST77XX_BLACK);
            }
            else
            {
                display.setTextColor(ST77XX_WHITE);
            }

            display.setCursor(20, y);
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

        if (menuState.soundMode && menuState.selectedIndex == 1)
        {
            display.setTextSize(1);
            display.setTextColor(ST77XX_WHITE);
            display.setCursor(12, 280);
            display.print("Sound:");
            display.setCursor(80, 280);
            display.print(soundNames[menuState.soundIndex]);
        }
        else if (menuState.helpMode && menuState.selectedIndex == 3)
        {
            display.setTextSize(1);
            display.setTextColor(ST77XX_WHITE);
            display.setCursor(12, 280);
            display.print(helpMessages[menuState.helpIndex]);
        }
        else if (menuState.mapMode && menuState.selectedIndex == 2)
        {
            display.setTextSize(1);
            display.setTextColor(ST77XX_WHITE);
            display.setCursor(12, 280);
            display.print(mapPreviewMessages[0]);
        }
    }

    void printMenu()
    {
        Serial.println();
        Serial.println("=== Controller Menu ===");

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
            for (uint8_t index = 0; index < SOUND_MENU_ITEMS; ++index)
            {
                const bool selected = (index == menuState.soundIndex);
                Serial.print(selected ? "> " : "  ");
                Serial.print(soundNames[index]);
                Serial.println(selected ? " <" : "");
            }
            Serial.println("---------------");
        }

        if (menuState.helpMode && menuState.selectedIndex == 3)
        {
            Serial.println("--- Help ---");
            for (uint8_t index = 0; index < HELP_MENU_ITEMS; ++index)
            {
                const bool selected = (index == menuState.helpIndex);
                Serial.print(selected ? "> " : "  ");
                Serial.println(helpMessages[index]);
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
                Serial.println(mapPreviewMessages[index]);
            }

            if (controllerBt.connected() && controllerBt.available() > 0)
            {
                String incoming = controllerBt.readStringUntil('\n');
                incoming.trim();
                if (incoming.length() > 0)
                {
                    Serial.print("BT map: ");
                    Serial.println(incoming);
                }
            }
            Serial.println("-----------");
        }

        Serial.println("======================");
        Serial.println("Use joystick up/down to move, press button to select.");
    }

    void ensureBluetoothConnection()
    {
        static unsigned long lastAttemptMs = 0;
        const unsigned long now = millis();
        const bool connected = controllerBt.connected();

        if (connected != lastBluetoothConnected)
        {
            if (connected)
            {
                logStateChange(String("Connected to robot over Bluetooth: ") + ROBOT_DEVICE_NAME);
            }
            else
            {
                logStateChange(String("Waiting for robot: ") + ROBOT_DEVICE_NAME);
            }
            lastBluetoothConnected = connected;
        }

        if (connected)
        {
            return;
        }

        if (now - lastAttemptMs < 2000UL)
        {
            return;
        }

        lastAttemptMs = now;
        controllerBt.connect(ROBOT_DEVICE_NAME);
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
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const int yDelta = yValue - joystickCenterY;

        if (abs(yDelta) > JOYSTICK_DEADZONE)
        {
            if (yDelta < 0)
            {
                if (menuState.soundIndex == 0)
                {
                    menuState.soundIndex = SOUND_MENU_ITEMS - 1;
                }
                else
                {
                    --menuState.soundIndex;
                }
            }
            else
            {
                menuState.soundIndex = (menuState.soundIndex + 1) % SOUND_MENU_ITEMS;
            }
            menuState.menuNeedsRefresh = true;
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (menuState.soundIndex == SOUND_MENU_ITEMS - 1)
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
            else
            {
                logStateChange(String("Help: ") + helpMessages[menuState.helpIndex]);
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
                menuState.motionMode = !menuState.motionMode;
                logStateChange(menuState.motionMode ? "Motion mode enabled." : "Motion mode disabled.");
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
    pinMode(TFT_BL_PIN, OUTPUT);

    digitalWrite(TFT_BL_PIN, LOW);
    delay(100);
    digitalWrite(TFT_BL_PIN, HIGH);

    SPI.begin(18, -1, 23, TFT_CS_PIN);
    display.init(TFT_WIDTH, TFT_HEIGHT, SPI_MODE2);
    display.setRotation(1);
    display.fillScreen(ST77XX_BLACK);
    display.setTextColor(ST77XX_WHITE);
    display.setTextSize(2);
    display.setCursor(40, 120);
    display.println("MAPril");
    display.setTextSize(1);
    display.setCursor(50, 150);
    display.println("Controller");

    Serial.begin(115200);
    controllerBt.begin("MAPril_Controller");
    delay(100);

    renderOledMenu();
}

void loop()
{
    calibrateJoystickCenter();
    digitalWrite(STATUS_LED, HIGH);
    ensureBluetoothConnection();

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
