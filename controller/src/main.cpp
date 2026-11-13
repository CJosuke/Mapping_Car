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

    struct MenuState
    {
        uint8_t selectedIndex = 0;
        bool lastSwitchState = false;
        bool menuNeedsRefresh = true;
        bool motionMode = false;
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
            Serial.println(selected ? " <" : "");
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

    void updateMenuFromJoystick()
    {
        const int xValue = analogRead(JOYSTICK_X_PIN);
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const float driveSpeed = computeJoystickSpeedFactor(yValue);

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
