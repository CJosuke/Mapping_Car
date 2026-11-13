#include <Arduino.h>
#include <BluetoothSerial.h>

namespace
{
    constexpr char ROBOT_DEVICE_NAME[] = "MAPril_Robot";
    constexpr uint8_t STATUS_LED = 2;
    constexpr uint8_t JOYSTICK_X_PIN = 34;
    constexpr uint8_t JOYSTICK_Y_PIN = 35;
    constexpr uint8_t JOYSTICK_SWITCH_PIN = 0;
    constexpr int JOYSTICK_DEADZONE = 150;
    constexpr int JOYSTICK_CENTER = 2048;
    constexpr uint8_t MENU_ITEMS = 4;

    BluetoothSerial controllerBt;
    char lastMotionCommand = '\0';

    const char *menuNames[MENU_ITEMS] = {
        "Motion",
        "Sounds",
        "Map",
        "Help"};

    float computeJoystickSpeedFactor(int rawValue)
    {
        const int distanceFromCenter = abs(rawValue - JOYSTICK_CENTER);

        if (distanceFromCenter <= JOYSTICK_DEADZONE)
        {
            return 0.0f;
        }

        const float normalized = constrain(static_cast<float>(distanceFromCenter) / 2048.0f, 0.0f, 1.0f);
        return normalized;
    }

    constexpr uint8_t SOUND_ITEMS = 7;
    constexpr uint8_t HELP_ITEMS = 4;
    constexpr uint8_t MAP_PREVIEW_LINES = 4;

    const char *soundNames[SOUND_ITEMS] = {
        "Happy",
        "Mad",
        "Thinking",
        "Curious",
        "Sleepy",
        "High",
        "Sad"};

    const char *soundCommands[SOUND_ITEMS] = {
        "!happy1",
        "!angry1",
        "!thinking",
        "!curious1",
        "!sleepy",
        "!high",
        "!sad"};

    const char *helpMessages[HELP_ITEMS] = {
        "Motion: move stick to drive in any direction.",
        "Speed: stick distance from center controls speed.",
        "Sounds: select a sound and press the button to play it.",
        "Map: displays robot map data when connected."};

    const char *mapPreviewMessages[MAP_PREVIEW_LINES] = {
        "MAP placeholder active",
        "Waiting for robot map stream...",
        "Data will appear here when connected.",
        "Use MENU to return to the main list."};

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

    float normalize360(float angleDegrees)
    {
        while (angleDegrees < 0.0f)
        {
            angleDegrees += 360.0f;
        }
        while (angleDegrees >= 360.0f)
        {
            angleDegrees -= 360.0f;
        }
        return angleDegrees;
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
            for (uint8_t index = 0; index < SOUND_ITEMS; ++index)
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
            for (uint8_t index = 0; index < HELP_ITEMS; ++index)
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
            for (uint8_t index = 0; index < MAP_PREVIEW_LINES; ++index)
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

        if (controllerBt.connected())
        {
            return;
        }

        if (now - lastAttemptMs < 2000UL)
        {
            return;
        }

        lastAttemptMs = now;
        if (controllerBt.connect(ROBOT_DEVICE_NAME))
        {
            Serial.print("Connected to robot over Bluetooth: ");
            Serial.println(ROBOT_DEVICE_NAME);
        }
        else
        {
            Serial.print("Waiting for robot: ");
            Serial.println(ROBOT_DEVICE_NAME);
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
        Serial.print("BT -> ");
        Serial.println(command);
    }

    void updateMotionModeFromJoystick()
    {
        const int xValue = analogRead(JOYSTICK_X_PIN);
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const int deltaX = xValue - JOYSTICK_CENTER;
        const int deltaY = JOYSTICK_CENTER - yValue;

        const float magnitude = constrain(sqrtf(static_cast<float>(deltaX * deltaX + deltaY * deltaY)) / 2048.0f, 0.0f, 1.0f);
        float angleDegrees = 0.0f;
        char command = 'X';

        if (magnitude > 0.02f)
        {
            angleDegrees = atan2f(static_cast<float>(deltaY), static_cast<float>(deltaX)) * 180.0f / PI;
            angleDegrees = normalize360(angleDegrees);

            if (abs(deltaY) >= abs(deltaX))
            {
                command = (deltaY > 0) ? 'W' : 'S';
            }
            else
            {
                command = (deltaX > 0) ? 'D' : 'A';
            }
        }

        Serial.print("Motion: angle=");
        Serial.print(angleDegrees, 1);
        Serial.print(" deg, strength=");
        Serial.print(magnitude, 2);
        Serial.print(", command=");
        Serial.println(command);

        sendBluetoothMotionCommand(command);
    }

    void sendBluetoothTextCommand(const char *command)
    {
        if (!controllerBt.connected())
        {
            return;
        }

        controllerBt.println(command);
        Serial.print("BT -> ");
        Serial.println(command);
    }

    void updateSoundMenuFromJoystick()
    {
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (abs(yValue - JOYSTICK_CENTER) > JOYSTICK_DEADZONE)
        {
            if (yValue < JOYSTICK_CENTER)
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
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            const char *soundCommand = soundCommands[menuState.soundIndex];
            Serial.print("Playing sound: ");
            Serial.println(soundNames[menuState.soundIndex]);
            sendBluetoothTextCommand(soundCommand);
            menuState.menuNeedsRefresh = true;
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateHelpMenuFromJoystick()
    {
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (abs(yValue - JOYSTICK_CENTER) > JOYSTICK_DEADZONE)
        {
            if (yValue < JOYSTICK_CENTER)
            {
                if (menuState.helpIndex == 0)
                {
                    menuState.helpIndex = HELP_ITEMS - 1;
                }
                else
                {
                    --menuState.helpIndex;
                }
            }
            else
            {
                menuState.helpIndex = (menuState.helpIndex + 1) % HELP_ITEMS;
            }
            menuState.menuNeedsRefresh = true;
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            Serial.print("Help: ");
            Serial.println(helpMessages[menuState.helpIndex]);
            menuState.menuNeedsRefresh = true;
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateMapMenuFromJoystick()
    {
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (abs(yValue - JOYSTICK_CENTER) > JOYSTICK_DEADZONE)
        {
            if (yValue < JOYSTICK_CENTER)
            {
                if (menuState.mapIndex == 0)
                {
                    menuState.mapIndex = MAP_PREVIEW_LINES - 1;
                }
                else
                {
                    --menuState.mapIndex;
                }
            }
            else
            {
                menuState.mapIndex = (menuState.mapIndex + 1) % MAP_PREVIEW_LINES;
            }
            menuState.menuNeedsRefresh = true;
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            Serial.print("Map preview: ");
            Serial.println(mapPreviewMessages[menuState.mapIndex]);
            menuState.menuNeedsRefresh = true;
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateMenuFromJoystick()
    {
        const int xValue = analogRead(JOYSTICK_X_PIN);
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const float driveSpeed = computeJoystickSpeedFactor(yValue);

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

        if (abs(yValue - JOYSTICK_CENTER) > JOYSTICK_DEADZONE)
        {
            Serial.print("Joystick speed factor: ");
            Serial.println(driveSpeed, 2);

            if (yValue < JOYSTICK_CENTER)
            {
                menuState.selectedIndex = clampMenuIndex(static_cast<int>(menuState.selectedIndex) - 1);
            }
            else
            {
                menuState.selectedIndex = clampMenuIndex(static_cast<int>(menuState.selectedIndex) + 1);
            }
            menuState.menuNeedsRefresh = true;
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (menuState.selectedIndex == 0)
            {
                menuState.motionMode = !menuState.motionMode;
                Serial.print(menuState.motionMode ? "Motion mode enabled" : "Motion mode disabled");
                Serial.println(".");
            }
            else if (menuState.selectedIndex == 1)
            {
                menuState.soundMode = !menuState.soundMode;
                Serial.print(menuState.soundMode ? "Sound menu enabled" : "Sound menu closed");
                Serial.println(".");
            }
            else if (menuState.selectedIndex == 2)
            {
                menuState.mapMode = !menuState.mapMode;
                Serial.print(menuState.mapMode ? "Map menu enabled" : "Map menu closed");
                Serial.println(".");
            }
            else if (menuState.selectedIndex == 3)
            {
                menuState.helpMode = !menuState.helpMode;
                Serial.print(menuState.helpMode ? "Help menu enabled" : "Help menu closed");
                Serial.println(".");
            }
            else
            {
                Serial.print("Selected: ");
                Serial.println(menuNames[menuState.selectedIndex]);
            }
            menuState.menuNeedsRefresh = true;
        }

        menuState.lastSwitchState = switchPressed;

        if (xValue > JOYSTICK_CENTER + JOYSTICK_DEADZONE || xValue < JOYSTICK_CENTER - JOYSTICK_DEADZONE)
        {
            Serial.print("Joystick X: ");
            Serial.println(xValue);
        }
    }
}

void setup()
{
    pinMode(STATUS_LED, OUTPUT);
    pinMode(JOYSTICK_SWITCH_PIN, INPUT_PULLUP);

    Serial.begin(115200);
    controllerBt.begin("MAPril_Controller");
    delay(100);

    Serial.println("Joystick controller booted");
    Serial.println("Waiting for MAPril_Robot over Bluetooth...");
    printMenu();
}

void loop()
{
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
        menuState.menuNeedsRefresh = false;
    }

    digitalWrite(STATUS_LED, LOW);
    delay(25);
}
