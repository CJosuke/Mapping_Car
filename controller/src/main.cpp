#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include "ble_serial_client.h"
#include "dino_game.h"
#include "mapril_control_app.h"
#include "settings_app.h"
#include "ui_text.h"
#include "color_utils.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <math.h>

namespace
{
    constexpr char ROBOT_DEVICE_NAME[] = "MAPril_Robot";
    constexpr uint8_t STATUS_LED = 33;
    constexpr uint8_t JOYSTICK_X_PIN = 34;
    constexpr uint8_t JOYSTICK_Y_PIN = 35;
    constexpr uint8_t JOYSTICK_SWITCH_PIN = 27;
    constexpr uint8_t CONTROLLER_IMU_SDA_PIN = 26;
    constexpr uint8_t CONTROLLER_IMU_SCL_PIN = 25;
    constexpr uint8_t CONTROLLER_IMU_ADDR = 0x68;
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
    constexpr uint8_t MENU_ITEMS = 6;

    // Row positions in the MAPril control menu.
    constexpr uint8_t MENU_MOTION = 0;
    constexpr uint8_t MENU_AUTONOMOUS = 1;
    constexpr uint8_t MENU_SOUNDS = 2;
    constexpr uint8_t MENU_MAP = 3;
    constexpr uint8_t MENU_HELP = 4;
    constexpr uint8_t MENU_BACK = 5;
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
    DinoGame dino;
    MaprilControlApp maprilApp;
    SettingsApp settingsApp;
    AppLanguage currentLanguage = AppLanguage::English;
    uint8_t uiSaturationPercent = 100;
    bool imuReady = false;
    float imuAccelX = 0.0f;
    float imuAccelY = 0.0f;
    float imuAccelZ = 0.0f;

    enum class UiOrientation : uint8_t
    {
        LandscapeRight,
        Portrait,
        LandscapeLeft,
    };

    UiOrientation uiOrientation = UiOrientation::LandscapeRight;
    UiOrientation lockedOrientation = UiOrientation::LandscapeRight;
    bool uiOrientationDirty = false;

    bool imuWriteReg(uint8_t reg, uint8_t value)
    {
        Wire.beginTransmission(CONTROLLER_IMU_ADDR);
        Wire.write(reg);
        Wire.write(value);
        return Wire.endTransmission() == 0;
    }

    bool initControllerImu()
    {
        Wire.begin(CONTROLLER_IMU_SDA_PIN, CONTROLLER_IMU_SCL_PIN);
        if (!imuWriteReg(0x6B, 0x00))
        {
            return false;
        }
        imuWriteReg(0x1C, 0x00); // accel +/-2g
        return true;
    }

    bool readControllerImuAccel(float &ax, float &ay, float &az)
    {
        Wire.beginTransmission(CONTROLLER_IMU_ADDR);
        Wire.write(0x3B);
        if (Wire.endTransmission(false) != 0)
        {
            return false;
        }
        if (Wire.requestFrom(static_cast<int>(CONTROLLER_IMU_ADDR), 6) != 6)
        {
            return false;
        }

        const int16_t rawX = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
        const int16_t rawY = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
        const int16_t rawZ = static_cast<int16_t>((Wire.read() << 8) | Wire.read());

        ax = static_cast<float>(rawX) / 16384.0f;
        ay = static_cast<float>(rawY) / 16384.0f;
        az = static_cast<float>(rawZ) / 16384.0f;
        return true;
    }

    uint16_t uiColor(uint16_t color)
    {
        return saturate565(color, uiSaturationPercent);
    }

    int displayRotationFor(UiOrientation orientation)
    {
        switch (orientation)
        {
        case UiOrientation::LandscapeRight:
            return 1;
        case UiOrientation::Portrait:
            return 0;
        case UiOrientation::LandscapeLeft:
        default:
            return 3;
        }
    }

    bool isPortrait(UiOrientation orientation)
    {
        return orientation == UiOrientation::Portrait;
    }

    void remapJoystickDeltaForOrientation(int inX, int inY, int &outX, int &outY)
    {
        if (uiOrientation == UiOrientation::LandscapeRight)
        {
            outX = inX;
            outY = inY;
        }
        else if (uiOrientation == UiOrientation::Portrait)
        {
            // Baseline board rotated CCW 90 deg: right/down deltas are remapped to screen space.
            outX = -inY;
            outY = inX;
        }
        else
        {
            outX = -inX;
            outY = -inY;
        }
    }

    void orientedRawFromPhysicalRaw(int rawX, int rawY, int &orientedX, int &orientedY)
    {
        int xDelta = rawX - joystickCenterX;
        int yDelta = rawY - joystickCenterY;
        remapJoystickDeltaForOrientation(xDelta, yDelta, xDelta, yDelta);
        orientedX = constrain(joystickCenterX + xDelta, 0, ADC_MAX);
        orientedY = constrain(joystickCenterY + yDelta, 0, ADC_MAX);
    }

    UiOrientation detectOrientationFromAccel(float ax, float ay, float az)
    {
        constexpr float kCosThreshold = 0.8660254f; // within 30 degrees
        const float mag = sqrtf((ax * ax) + (ay * ay) + (az * az));
        if (mag < 0.1f)
        {
            return uiOrientation;
        }

        const float nx = ax / mag;
        const float ny = ay / mag;

        const float dotLandscapeRight = nx;
        const float dotPortrait = -ny;
        const float dotLandscapeLeft = -nx;

        float best = dotLandscapeRight;
        UiOrientation candidate = UiOrientation::LandscapeRight;
        if (dotPortrait > best)
        {
            best = dotPortrait;
            candidate = UiOrientation::Portrait;
        }
        if (dotLandscapeLeft > best)
        {
            best = dotLandscapeLeft;
            candidate = UiOrientation::LandscapeLeft;
        }

        if (best >= kCosThreshold)
        {
            return candidate;
        }
        return uiOrientation;
    }

    void applyOrientation(UiOrientation orientation)
    {
        if (uiOrientation == orientation)
        {
            return;
        }

        uiOrientation = orientation;
        display.setRotation(displayRotationFor(orientation));
        uiOrientationDirty = true;
    }

    void applyDisplayBrightness(uint8_t percent)
    {
        const uint8_t p = static_cast<uint8_t>(constrain(percent, 0, 100));
        const int duty = static_cast<int>((static_cast<uint16_t>(p) * 255U) / 100U);
        analogWrite(TFT_BL, duty);
    }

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
        "Autonomous",
        "Sounds",
        "Map",
        "Help",
        "Back"};

    // Top-level screens. Home is the AMOS RM square menu; MaprilControl is the existing
    // Motion / Sounds / Map / Help menu.
    enum class Screen : uint8_t
    {
        Home,
        MaprilControl,
        Settings,
        AutonomousSetup,
        AutonomousRunning,
        GameMenu,
        GameHelp,
        GamePlaying
    };
    Screen currentScreen = Screen::Home;

    // Autonomous mode state. The robot is told "@auto,<metres>" to start and "@auto,stop" to end; it
    // reports progress as "[AUTO ...]" lines and "AUTO_DRIVE_*" when the run ends.
    constexpr int AUTO_MIN_METERS = 1;
    constexpr int AUTO_MAX_METERS = 10;
    int autoDistanceMeters = 5;
    uint8_t autoSetupRow = 0; // 0 distance, 1 start, 2 exit
    String autoNotice;
    String autoStatusText;
    bool autoStatusDirty = false;
    bool autoStopping = false;
    uint32_t autoRunStartedMs = 0;
    uint32_t autoLastRedrawMs = 0;

    // Dino run game menu state (the last character and difficulty are restored from flash at boot).
    constexpr uint8_t GAME_MENU_ROWS = 5; // Play, Character, Difficulty, Help, Back
    uint8_t gameCharacter = 0;
    uint8_t gameDifficulty = 1;
    uint8_t gameMenuRow = 0;
    uint8_t gameHelpDifficulty = 1; // starts at Normal

    // Home grid: 3 columns x 2 rows. Add a feature by filling the next slot and handling it in
    // openHomeTile(). Empty slots are drawn as dim outlines and are skipped when navigating.
    constexpr uint8_t HOME_TILES = 6;
    constexpr int16_t TILE_SIZE = 96;
    constexpr int16_t TILE_GAP = 8;
    constexpr int16_t GRID_X = 8;
    constexpr int16_t GRID_Y = 20;
    constexpr uint16_t TILE_OUTLINE_COLOR = 0x4208; // dark grey

    struct HomeTile
    {
        const char *line1;
        const char *line2;
        uint16_t color;
        bool active;
    };

    const HomeTile homeTiles[HOME_TILES] = {
        {"MAPril", "control", ST77XX_CYAN, true},
        {"Dino", "run", ST77XX_GREEN, true},
        {"Settings", "", ST77XX_BLUE, true},
        {"", "", 0, false},
        {"", "", 0, false},
        {"", "", 0, false}};
    uint8_t homeSelected = 0;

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
        display.setTextColor(uiColor(color));
        display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        display.setCursor((display.width() - w) / 2 - x1, cy - h / 2 - y1);
        display.print(text);
    }

    void drawRow(int16_t y, int16_t height, uint8_t size, const String &text, bool selected)
    {
        display.fillRect(0, y, display.width(), height, selected ? uiColor(ST77XX_CYAN) : ST77XX_BLACK);
        display.setTextSize(size);
        display.setTextColor(selected ? ST77XX_BLACK : uiColor(ST77XX_WHITE));
        display.setCursor(12, y + (height - (8 * size)) / 2);
        display.print(text);
    }

    void finishAutonomous(const String &message)
    {
        autoNotice = message;
        autoStopping = false;
        autoSetupRow = 0;
        currentScreen = Screen::AutonomousSetup;
        menuState.menuNeedsRefresh = true;
        logStateChange(String("Autonomous finished: ") + message);
    }

    void drawCenteredIn(int16_t x, int16_t width, int16_t cy, const char *text, uint8_t size, uint16_t color)
    {
        int16_t x1, y1;
        uint16_t w, h;
        display.setTextSize(size);
        display.setTextColor(color);
        display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(x + (width - static_cast<int16_t>(w)) / 2 - x1, cy - static_cast<int16_t>(h) / 2 - y1);
        display.print(text);
    }

    void drawHeader(const char *title)
    {
        display.setTextSize(2);
        display.setTextColor(uiColor(ST77XX_CYAN));
        display.setCursor(8, 8);
        display.print(title);

        const char *statusText = robotConnectionStatusText();
        const uint16_t statusColor = controllerBt.connected() ? uiColor(ST77XX_GREEN) : (bluetoothPending ? uiColor(ST77XX_YELLOW) : uiColor(ST77XX_RED));
        display.setTextColor(statusColor);
        display.setCursor(display.width() - 12 * 8, 8);
        display.print("R: ");
        display.print(statusText);

        display.drawFastHLine(0, 30, display.width(), uiColor(ST77XX_WHITE));
    }

    void drawMaprilRobotIcon(int16_t x, int16_t y)
    {
        const int16_t bodyX = x - 30;
        const int16_t bodyY = y - 2;
        display.fillRect(bodyX + 1, bodyY + 4, 10, 18, ST77XX_BLACK);
        display.fillRect(bodyX + 49, bodyY + 4, 10, 18, ST77XX_BLACK);
        display.fillRect(bodyX, bodyY, 60, 20, uiColor(ST77XX_WHITE));
        display.fillRect(bodyX + 3, bodyY + 5, 12, 18, ST77XX_BLACK);
        display.fillRect(bodyX + 45, bodyY + 5, 12, 18, ST77XX_BLACK);
        display.drawRect(bodyX, bodyY, 60, 20, ST77XX_BLACK);
        display.fillRect(x - 15, y - 17, 30, 15, uiColor(ST77XX_WHITE));
        display.drawRect(x - 15, y - 17, 30, 15, ST77XX_BLACK);
        display.fillCircle(x - 4, y - 10, 3, ST77XX_BLACK);
        display.fillCircle(x + 4, y - 10, 3, ST77XX_BLACK);
    }

    void drawHomeDinoIcon(int16_t x, int16_t y)
    {
        const uint16_t scale = 13;
        const auto block = [&](int16_t px, int16_t py, int16_t w, int16_t h)
        {
            display.fillRect(x + ((px * scale) / 10), y + ((py * scale) / 10),
                             max<int16_t>(1, (w * scale) / 10), max<int16_t>(1, (h * scale) / 10), uiColor(ST77XX_GREEN));
        };
        block(4, 10, 14, 14);
        block(10, 0, 14, 12);
        block(0, 16, 6, 5);
        block(6, 24, 4, 8);
        block(13, 28, 4, 4);
        display.fillRect(x + ((19 * scale) / 10), y + ((3 * scale) / 10), 4, 4, ST77XX_BLACK);
    }

    void drawSettingsIcon(int16_t cx, int16_t cy)
    {
        const uint16_t gear = uiColor(ST77XX_WHITE);
        display.fillCircle(cx, cy, 15, gear);
        const int16_t toothW = 8;
        const int16_t toothH = 6;
        for (int i = 0; i < 8; ++i)
        {
            const float a = (static_cast<float>(i) * PI) / 4.0f;
            const int16_t tx = static_cast<int16_t>(cx + cosf(a) * 19.0f);
            const int16_t ty = static_cast<int16_t>(cy + sinf(a) * 19.0f);
            display.fillRect(tx - (toothW / 2), ty - (toothH / 2), toothW, toothH, gear);
        }
        display.fillCircle(cx, cy, 7, ST77XX_BLACK);
        display.drawCircle(cx, cy, 16, gear);
    }

    void renderHomeScreen()
    {
        constexpr uint16_t APP_DARK = 0x18C3;
        constexpr uint16_t APP_LIGHT = 0x39E7;
        const uint8_t columns = isPortrait(uiOrientation) ? 2 : 3;
        const uint8_t rows = HOME_TILES / columns;
        const int16_t gridW = (columns * TILE_SIZE) + ((columns - 1) * TILE_GAP);
        const int16_t gridH = (rows * TILE_SIZE) + ((rows - 1) * TILE_GAP);
        const int16_t gridX = (display.width() - gridW) / 2;
        const int16_t gridY = (display.height() - gridH) / 2;
        display.fillScreen(ST77XX_BLACK);

        for (uint8_t index = 0; index < HOME_TILES; ++index)
        {
            const int16_t x = gridX + ((index % columns) * (TILE_SIZE + TILE_GAP));
            const int16_t y = gridY + ((index / columns) * (TILE_SIZE + TILE_GAP));
            const HomeTile &tile = homeTiles[index];

            if (tile.active)
            {
                const bool selected = (index == homeSelected);
                display.fillRoundRect(x, y, TILE_SIZE, TILE_SIZE, 8, uiColor(selected ? APP_LIGHT : APP_DARK));
                if (index == 0)
                {
                    drawMaprilRobotIcon(x + (TILE_SIZE / 2), y + (TILE_SIZE / 2));
                }
                else if (index == 1)
                {
                    drawHomeDinoIcon(x + 32, y + 27);
                }
                else if (index == 2)
                {
                    drawSettingsIcon(x + (TILE_SIZE / 2), y + (TILE_SIZE / 2));
                }

                if (selected)
                {
                    for (int16_t inset = 1; inset <= 3; ++inset)
                    {
                        display.drawRoundRect(x - inset, y - inset, TILE_SIZE + (2 * inset), TILE_SIZE + (2 * inset), 8 + inset, uiColor(ST77XX_WHITE));
                    }
                }
            }
            else
            {
                display.drawRoundRect(x, y, TILE_SIZE, TILE_SIZE, 8, uiColor(TILE_OUTLINE_COLOR));
            }
        }
    }

    void renderAutonomousSetup()
    {
        display.fillScreen(ST77XX_BLACK);
        drawHeader(tr(TextKey::Autonomous, currentLanguage));

        const bool distanceSelected = (autoSetupRow == 0);
        display.fillRect(0, 38, display.width(), 82, distanceSelected ? ST77XX_CYAN : ST77XX_BLACK);
        display.setTextSize(2);
        display.setTextColor(distanceSelected ? ST77XX_BLACK : ST77XX_WHITE);
        display.setCursor(12, 44);
        display.print(tr(TextKey::Distance, currentLanguage));
        display.print(" (1-10 m)");
        display.setTextSize(5);
        display.setCursor(12, 70);
        display.print(autoDistanceMeters);
        display.print(" m");
        if (distanceSelected)
        {
            display.setTextSize(3);
            display.setCursor(display.width() - 72, 82);
            display.print("< >");
        }

        drawRow(128, 40, 3, tr(TextKey::StartSession, currentLanguage), autoSetupRow == 1);
        drawRow(172, 40, 3, tr(TextKey::Exit, currentLanguage), autoSetupRow == 2);

        if (autoNotice.length() > 0)
        {
            display.setTextSize(2);
            display.setTextColor(ST77XX_YELLOW);
            display.setCursor(8, 218);
            display.print(autoNotice.substring(0, 26));
        }
    }

    // Redraws only the changing part of the running screen (elapsed time and robot action).
    void renderAutonomousRunningStatus()
    {
        display.fillRect(0, 76, display.width(), 92, ST77XX_BLACK);

        display.setTextSize(3);
        display.setTextColor(ST77XX_WHITE);
        display.setCursor(12, 80);
        display.print("Time: ");
        display.print((millis() - autoRunStartedMs) / 1000U);
        display.print(" s");

        display.setTextSize(2);
        display.setTextColor(ST77XX_GREEN);
        display.setCursor(12, 116);
        display.print(autoStatusText.substring(0, 26));
        display.setCursor(12, 136);
        display.print(autoStatusText.substring(26, 52));
    }

    void renderAutonomousRunning()
    {
        display.fillScreen(ST77XX_BLACK);
        drawHeader(tr(TextKey::Autonomous, currentLanguage));

        display.setTextSize(3);
        display.setTextColor(ST77XX_YELLOW);
        display.setCursor(12, 44);
        display.print(tr(TextKey::Target, currentLanguage));
        display.print(": ");
        display.print(autoDistanceMeters);
        display.print(" m");

        renderAutonomousRunningStatus();
        drawRow(176, 48, 3, autoStopping ? tr(TextKey::Stopping, currentLanguage) : tr(TextKey::Stop, currentLanguage), true);
    }

    void renderGameMenu()
    {
        display.fillScreen(ST77XX_BLACK);
        drawHeader(tr(TextKey::DinoRun, currentLanguage));

        const String labels[GAME_MENU_ROWS] = {
            String(tr(TextKey::Play, currentLanguage)),
            String(tr(TextKey::Character, currentLanguage)) + ": " + DinoGame::characterName(gameCharacter, currentLanguage),
            String(tr(TextKey::Difficulty, currentLanguage)) + ": " + DinoGame::difficultyName(gameDifficulty, currentLanguage),
            String(tr(TextKey::Help, currentLanguage)),
            String(tr(TextKey::Back, currentLanguage))};

        for (uint8_t row = 0; row < GAME_MENU_ROWS; ++row)
        {
            drawRow(38 + (row * 36), 32, 3, labels[row], row == gameMenuRow);
        }

        // Preview of the chosen character on the character row.
        dino.drawCharacterPreview(284, 38 + 36, gameCharacter);

        display.setTextSize(2);
        display.setTextColor(ST77XX_YELLOW);
        display.setCursor(8, 218);
        display.print(tr(TextKey::LeftRightChanges, currentLanguage));
    }

    void renderGameHelp()
    {
        display.fillScreen(ST77XX_BLACK);
        drawHeader(tr(TextKey::DinoHelp, currentLanguage));

        display.setTextSize(2);
        display.setTextColor(ST77XX_YELLOW);
        display.setCursor(12, 44);
        display.print(tr(TextKey::TopScore, currentLanguage));

        display.setTextSize(2);
        display.setTextColor(ST77XX_CYAN);
        display.setCursor(12, 62);
        display.print("< ");
        display.print(DinoGame::difficultyName(gameHelpDifficulty, currentLanguage));
        display.print(" >");

        display.setTextSize(4);
        display.setTextColor(ST77XX_WHITE);
        display.setCursor(12, 84);
        display.print(dino.highScore(gameHelpDifficulty));

        display.setTextSize(2);
        display.setTextColor(ST77XX_YELLOW);
        display.setCursor(12, 132);
        display.print(tr(TextKey::TotalDeaths, currentLanguage));
        display.setTextSize(4);
        display.setTextColor(ST77XX_WHITE);
        display.setCursor(12, 150);
        display.print(dino.totalDeaths());

        drawRow(180, 40, 3, tr(TextKey::Back, currentLanguage), true);

        display.setTextSize(2);
        display.setTextColor(ST77XX_YELLOW);
        display.setCursor(8, 218);
        display.print(tr(TextKey::LeftRightChanges, currentLanguage));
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

        if (currentScreen == Screen::Home)
        {
            renderHomeScreen();
            return;
        }

        if (currentScreen == Screen::MaprilControl)
        {
            maprilApp.render();
            return;
        }

        if (currentScreen == Screen::Settings)
        {
            settingsApp.render();
            return;
        }

        if (currentScreen == Screen::AutonomousSetup)
        {
            renderAutonomousSetup();
            return;
        }

        if (currentScreen == Screen::AutonomousRunning)
        {
            renderAutonomousRunning();
            return;
        }

        if (currentScreen == Screen::GameMenu)
        {
            renderGameMenu();
            return;
        }

        if (currentScreen == Screen::GameHelp)
        {
            renderGameHelp();
            return;
        }

        if (currentScreen == Screen::GamePlaying)
        {
            return; // the game draws itself
        }

        display.fillScreen(ST77XX_BLACK);
        drawHeader("MAPril");

        const char *statusText = robotConnectionStatusText();

        const bool submenuActive = menuState.soundMode || menuState.helpMode || menuState.mapMode;

        if (!submenuActive)
        {
            const int16_t menuStartY = 40;
            const int16_t itemHeight = 32;

            for (uint8_t index = 0; index < MENU_ITEMS; ++index)
            {
                String label = menuNames[index];
                if ((index == MENU_MOTION && menuState.motionMode) || (index == MENU_SOUNDS && menuState.soundMode) ||
                    (index == MENU_MAP && menuState.mapMode) || (index == MENU_HELP && menuState.helpMode))
                {
                    label += " *";
                }
                drawRow(menuStartY + (index * itemHeight), itemHeight - 4, 3, label, index == menuState.selectedIndex);
            }
        }
        else if (menuState.soundMode && menuState.selectedIndex == MENU_SOUNDS)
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
        else if (menuState.helpMode && menuState.selectedIndex == MENU_HELP)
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
        else if (menuState.mapMode && menuState.selectedIndex == MENU_MAP)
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
            if (index == MENU_SOUNDS && menuState.soundMode)
            {
                Serial.print(" [ACTIVE]");
            }
            Serial.println(selected ? " <" : "");
        }

        if (menuState.soundMode && menuState.selectedIndex == MENU_SOUNDS)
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

        if (menuState.helpMode && menuState.selectedIndex == MENU_HELP)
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

        if (menuState.mapMode && menuState.selectedIndex == MENU_MAP)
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
            menuState.lidarStepperEnabled = false;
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
    // Reads lines the robot sends back. "[LIDAR] sweep complete" resets the Stepper toggle, because a
    // sweep ends by itself and the toggle would otherwise say ON while the lidar is already still.
    void drainRobotMessages()
    {
        static String line;
        while (controllerBt.available() > 0)
        {
            const char c = static_cast<char>(controllerBt.read());
            if (c == '\r')
            {
                continue;
            }
            if (c != '\n')
            {
                if (line.length() < 120)
                {
                    line += c;
                }
                continue;
            }

            if (line.indexOf("[LIDAR] sweep complete") >= 0)
            {
                maprilApp.onIncomingLine(line);
            }
            else if (line.startsWith("[AUTO"))
            {
                if (currentScreen == Screen::AutonomousRunning)
                {
                    const int close = line.indexOf("] ");
                    autoStatusText = (close >= 0) ? line.substring(close + 2) : line;
                    autoStatusDirty = true;
                }
            }
            else if (line.startsWith("AUTO_DRIVE_"))
            {
                if (currentScreen == Screen::AutonomousRunning)
                {
                    finishAutonomous(line.indexOf("GOAL") >= 0 ? "Goal reached" : "Run ended");
                }
            }
            else if (line.indexOf("Autonomous drive is not running") >= 0)
            {
                if (currentScreen == Screen::AutonomousRunning)
                {
                    finishAutonomous("Robot was not running");
                }
            }
            else if (line.startsWith("IMU"))
            {
                maprilApp.onIncomingLine(line);
            }
            line = "";
        }
    }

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

    // "@auto,<metres>" starts an autonomous run on the robot; "@auto,stop" ends it.
    void sendAutoCommand(const char *argument)
    {
        char buffer[24];
        const int length = snprintf(buffer, sizeof(buffer), "@auto,%s\n", argument);
        controllerBt.write(reinterpret_cast<const uint8_t *>(buffer), static_cast<size_t>(length));
    }

    void openAutonomousSetup()
    {
        autoSetupRow = 0;
        autoNotice = "";
        currentScreen = Screen::AutonomousSetup;
        menuState.menuNeedsRefresh = true;
        logStateChange("Autonomous setup opened.");
    }

    void startAutonomousFromController()
    {
        if (!controllerBt.connected())
        {
            autoNotice = "Robot not connected";
            menuState.menuNeedsRefresh = true;
            return;
        }

        char argument[8];
        snprintf(argument, sizeof(argument), "%d", autoDistanceMeters);
        sendAutoCommand(argument);

        autoStatusText = "Starting...";
        autoStopping = false;
        autoStatusDirty = false;
        autoRunStartedMs = millis();
        autoLastRedrawMs = millis();
        currentScreen = Screen::AutonomousRunning;
        menuState.menuNeedsRefresh = true;
        logStateChange(String("Autonomous start requested: ") + autoDistanceMeters + " m");
    }

    void updateAutonomousSetupFromJoystick()
    {
        int xDelta = analogRead(JOYSTICK_X_PIN) - joystickCenterX;
        int yDelta = analogRead(JOYSTICK_Y_PIN) - joystickCenterY;
        remapJoystickDeltaForOrientation(xDelta, yDelta, xDelta, yDelta);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (abs(yDelta) > JOYSTICK_DEADZONE && abs(yDelta) >= abs(xDelta))
        {
            // raw Y below centre = stick pushed up
            const int nextRow = static_cast<int>(autoSetupRow) + ((yDelta < 0) ? -1 : 1);
            autoSetupRow = static_cast<uint8_t>(constrain(nextRow, 0, 2));
            autoNotice = "";
            menuState.menuNeedsRefresh = true;
            delay(200);
        }
        else if (abs(xDelta) > JOYSTICK_DEADZONE && autoSetupRow == 0)
        {
            autoDistanceMeters = constrain(autoDistanceMeters + ((xDelta > 0) ? 1 : -1), AUTO_MIN_METERS, AUTO_MAX_METERS);
            menuState.menuNeedsRefresh = true;
            delay(180);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (autoSetupRow == 1)
            {
                startAutonomousFromController();
            }
            else if (autoSetupRow == 2)
            {
                currentScreen = Screen::MaprilControl;
                menuState.menuNeedsRefresh = true;
                logStateChange("Autonomous setup closed.");
            }
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateAutonomousRunningFromJoystick()
    {
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (!controllerBt.connected())
        {
            finishAutonomous("Robot link lost");
            menuState.lastSwitchState = switchPressed;
            return;
        }

        if (switchPressed && !menuState.lastSwitchState && !autoStopping)
        {
            sendAutoCommand("stop");
            autoStopping = true;
            autoStatusText = "Stopping, map data follows";
            menuState.menuNeedsRefresh = true; // redraw the Stop label
        }

        if (autoStatusDirty || (millis() - autoLastRedrawMs) >= 1000U)
        {
            if (!menuState.menuNeedsRefresh)
            {
                renderAutonomousRunningStatus();
            }
            autoStatusDirty = false;
            autoLastRedrawMs = millis();
        }

        menuState.lastSwitchState = switchPressed;
    }

    void openGameMenu()
    {
        gameMenuRow = 0;
        currentScreen = Screen::GameMenu;
        menuState.menuNeedsRefresh = true;
        logStateChange("Dino run opened.");
    }

    void startGame()
    {
        // The button that selected Play is still down, so tell the game to wait for its release.
        dino.start(gameCharacter, gameDifficulty, true);
        currentScreen = Screen::GamePlaying;
        menuState.menuNeedsRefresh = false;
        logStateChange(String("Dino run started: ") + DinoGame::characterName(gameCharacter) + ", " + DinoGame::difficultyName(gameDifficulty));
    }

    void updateGameMenuFromJoystick()
    {
        int xDelta = analogRead(JOYSTICK_X_PIN) - joystickCenterX;
        int yDelta = analogRead(JOYSTICK_Y_PIN) - joystickCenterY;
        remapJoystickDeltaForOrientation(xDelta, yDelta, xDelta, yDelta);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (abs(yDelta) > JOYSTICK_DEADZONE && abs(yDelta) >= abs(xDelta))
        {
            // raw Y below centre = stick pushed up
            const int nextRow = static_cast<int>(gameMenuRow) + ((yDelta < 0) ? -1 : 1);
            gameMenuRow = static_cast<uint8_t>(constrain(nextRow, 0, static_cast<int>(GAME_MENU_ROWS) - 1));
            menuState.menuNeedsRefresh = true;
            delay(200);
        }
        else if (abs(xDelta) > JOYSTICK_DEADZONE && (gameMenuRow == 1 || gameMenuRow == 2))
        {
            const int direction = (xDelta > 0) ? 1 : -1;
            if (gameMenuRow == 1)
            {
                gameCharacter = static_cast<uint8_t>((gameCharacter + DinoGame::kCharacters + direction) % DinoGame::kCharacters);
            }
            else
            {
                gameDifficulty = static_cast<uint8_t>((gameDifficulty + DinoGame::kDifficulties + direction) % DinoGame::kDifficulties);
            }
            menuState.menuNeedsRefresh = true;
            delay(200);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            if (gameMenuRow == 0)
            {
                startGame();
            }
            else if (gameMenuRow == 3)
            {
                gameHelpDifficulty = 1;
                currentScreen = Screen::GameHelp;
                menuState.menuNeedsRefresh = true;
            }
            else if (gameMenuRow == 4)
            {
                currentScreen = Screen::Home;
                menuState.menuNeedsRefresh = true;
                logStateChange("Back to the AMOS RM home menu.");
            }
        }

        menuState.lastSwitchState = switchPressed;
    }

    void updateGameHelpFromJoystick()
    {
        int xDelta = analogRead(JOYSTICK_X_PIN) - joystickCenterX;
        int yDelta = analogRead(JOYSTICK_Y_PIN) - joystickCenterY;
        remapJoystickDeltaForOrientation(xDelta, yDelta, xDelta, yDelta);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        if (abs(xDelta) > JOYSTICK_DEADZONE)
        {
            const int direction = (xDelta > 0) ? 1 : -1;
            gameHelpDifficulty = static_cast<uint8_t>((gameHelpDifficulty + DinoGame::kDifficulties + direction) % DinoGame::kDifficulties);
            menuState.menuNeedsRefresh = true;
            delay(200);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            currentScreen = Screen::GameMenu;
            menuState.menuNeedsRefresh = true;
        }
        menuState.lastSwitchState = switchPressed;
    }

    void updateGamePlayingFromJoystick()
    {
        // Stick up (raw value below centre) is positive.
        int orientedRawX = 0;
        int orientedRawY = 0;
        orientedRawFromPhysicalRaw(analogRead(JOYSTICK_X_PIN), analogRead(JOYSTICK_Y_PIN), orientedRawX, orientedRawY);
        const float stickUp = -normalizeAxis(orientedRawY, joystickCenterY);
        const bool buttonDown = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        const bool exitRequested = dino.update(stickUp, buttonDown, millis());
        menuState.lastSwitchState = buttonDown;

        if (exitRequested)
        {
            currentScreen = Screen::GameMenu;
            menuState.menuNeedsRefresh = true;
            logStateChange("Left the game.");
        }
    }

    void updateMenuFromJoystick()
    {
        const int yValue = analogRead(JOYSTICK_Y_PIN);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const int yDelta = yValue - joystickCenterY;

        if (menuState.selectedIndex == MENU_SOUNDS && menuState.soundMode)
        {
            updateSoundMenuFromJoystick();
            return;
        }

        if (menuState.selectedIndex == MENU_MAP && menuState.mapMode)
        {
            updateMapMenuFromJoystick();
            return;
        }

        if (menuState.selectedIndex == MENU_HELP && menuState.helpMode)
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
            else if (menuState.selectedIndex == MENU_AUTONOMOUS)
            {
                openAutonomousSetup();
            }
            else if (menuState.selectedIndex == MENU_SOUNDS)
            {
                menuState.soundMode = !menuState.soundMode;
                logStateChange(menuState.soundMode ? "Sound menu enabled." : "Sound menu closed.");
            }
            else if (menuState.selectedIndex == MENU_MAP)
            {
                menuState.mapMode = !menuState.mapMode;
                logStateChange(menuState.mapMode ? "Map menu enabled." : "Map menu closed.");
            }
            else if (menuState.selectedIndex == MENU_HELP)
            {
                menuState.helpMode = !menuState.helpMode;
                logStateChange(menuState.helpMode ? "Help menu enabled." : "Help menu closed.");
            }
            else if (menuState.selectedIndex == MENU_BACK)
            {
                currentScreen = Screen::Home;
                logStateChange("Back to the AMOS RM home menu.");
            }
            else
            {
                logStateChange(String("Selected: ") + menuNames[menuState.selectedIndex]);
            }
            menuState.menuNeedsRefresh = true;
        }

        menuState.lastSwitchState = switchPressed;
    }

    // Moves the home highlight in the pressed direction to the next active tile (empty tiles are
    // skipped; it stays put at the edge of the grid).
    void moveHomeSelection(int dx, int dy)
    {
        const uint8_t columns = isPortrait(uiOrientation) ? 2 : 3;
        const uint8_t rows = HOME_TILES / columns;
        int column = homeSelected % columns;
        int row = homeSelected / columns;

        for (int step = 0; step < HOME_TILES; ++step)
        {
            column += dx;
            row += dy;
            if (column < 0 || column >= columns || row < 0 || row >= rows)
            {
                return;
            }

            const uint8_t candidate = static_cast<uint8_t>((row * columns) + column);
            if (homeTiles[candidate].active)
            {
                homeSelected = candidate;
                return;
            }
        }
    }

    void openHomeTile(uint8_t index)
    {
        if (index == 0)
        {
            currentScreen = Screen::MaprilControl;
            maprilApp.markRefresh();
            logStateChange("MAPril control opened.");
        }
        else if (index == 1)
        {
            openGameMenu();
        }
        else if (index == 2)
        {
            currentScreen = Screen::Settings;
            settingsApp.markRefresh();
            logStateChange("Settings opened.");
        }
    }

    void updateHomeFromJoystick()
    {
        int xDelta = analogRead(JOYSTICK_X_PIN) - joystickCenterX;
        int yDelta = analogRead(JOYSTICK_Y_PIN) - joystickCenterY;
        remapJoystickDeltaForOrientation(xDelta, yDelta, xDelta, yDelta);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        int dx = 0;
        int dy = 0;
        if (abs(xDelta) > JOYSTICK_DEADZONE && abs(xDelta) >= abs(yDelta))
        {
            dx = (xDelta > 0) ? 1 : -1;
        }
        else if (abs(yDelta) > JOYSTICK_DEADZONE)
        {
            dy = (yDelta < 0) ? -1 : 1; // raw Y below centre = stick pushed up
        }

        if (dx != 0 || dy != 0)
        {
            const uint8_t before = homeSelected;
            moveHomeSelection(dx, dy);
            if (homeSelected != before)
            {
                menuState.menuNeedsRefresh = true;
            }
            delay(200);
        }

        if (switchPressed && !menuState.lastSwitchState)
        {
            openHomeTile(homeSelected);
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
    applyDisplayBrightness(100);

    display.init(PANEL_WIDTH, PANEL_HEIGHT);
    display.setRotation(displayRotationFor(uiOrientation));
    Serial.println("[CTRL] ST7789 display ready.");

    dino.begin(display);
    dino.setLanguage(currentLanguage);
    gameCharacter = dino.savedCharacter();
    gameDifficulty = dino.savedDifficulty();

    MaprilControlApp::Callbacks callbacks;
    callbacks.log = logStateChange;
    callbacks.requestConnect = startBluetoothConnectionAttempt;
    callbacks.sendDrive = sendDriveCommand;
    maprilApp.begin(display, controllerBt, callbacks);
    maprilApp.setLanguage(currentLanguage);
    maprilApp.setJoystickCenters(joystickCenterX, joystickCenterY);

    settingsApp.begin(display);
    settingsApp.setLanguage(currentLanguage);
    uiSaturationPercent = settingsApp.saturation();
    maprilApp.setSaturation(uiSaturationPercent);
    applyDisplayBrightness(settingsApp.brightness());
    imuReady = initControllerImu();
    logDebug(String("Controller IMU (") + CONTROLLER_IMU_SDA_PIN + "," + CONTROLLER_IMU_SCL_PIN + ") " + (imuReady ? "ready" : "not found"));

    display.fillScreen(ST77XX_BLACK);
    drawCentered("AMOS", 6, ST77XX_CYAN, display.height() / 2 - 38);
    drawCentered("RM", 6, ST77XX_WHITE, display.height() / 2 + 38);
    delay(1500);

    // Calibrate the joystick centre before the home menu appears; keep the stick untouched.
    drawCentered("keep stick centred", 2, ST77XX_YELLOW, display.height() - 20);
    calibrateJoystickCenter();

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
    drainRobotMessages();

    // While driving, log the signal strength once a second to see if the link weakens as the motors run.
    static uint32_t lastRssiLogMs = 0;
    if (controllerBt.connected() && maprilApp.motionMode() && (millis() - lastRssiLogMs) >= 1000U)
    {
        lastRssiLogMs = millis();
        logDebug(String("link RSSI ") + controllerBt.rssi() + " dBm");
    }

    int linkReason = 0;
    uint32_t linkUpMs = 0;
    if (controllerBt.takeDisconnectEvent(linkReason, linkUpMs))
    {
        logDebug(String("robot link lost after ") + String(linkUpMs / 1000.0f, 1) + " s: " +
                 BleSerialClient::describeDisconnect(linkReason) + " (reason 0x" + String(linkReason, HEX) + ")");
    }

    static uint32_t lastImuReadMs = 0;
    if (imuReady && (millis() - lastImuReadMs) >= 80U)
    {
        lastImuReadMs = millis();
        float ax = 0.0f;
        float ay = 0.0f;
        float az = 0.0f;
        if (readControllerImuAccel(ax, ay, az))
        {
            imuAccelX = ax;
            imuAccelY = ay;
            imuAccelZ = az;
        }
    }

    settingsApp.setAccelSample(imuAccelX, imuAccelY, imuAccelZ, imuReady);

    const bool orientationLock = settingsApp.orientationLockEnabled();
    if (imuReady)
    {
        if (orientationLock)
        {
            applyOrientation(lockedOrientation);
        }
        else
        {
            applyOrientation(detectOrientationFromAccel(imuAccelX, imuAccelY, imuAccelZ));
        }
    }

    if (uiOrientationDirty)
    {
        menuState.menuNeedsRefresh = true;
        maprilApp.markRefresh();
        settingsApp.markRefresh();
        uiOrientationDirty = false;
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

    maprilApp.setRobotConnected(controllerBt.connected(), robotConnectionStatusText());
    maprilApp.setJoystickCenters(joystickCenterX, joystickCenterY);

    if (currentScreen == Screen::Home)
    {
        updateHomeFromJoystick();
    }
    else if (currentScreen == Screen::MaprilControl)
    {
        int xRaw = analogRead(JOYSTICK_X_PIN);
        int yRaw = analogRead(JOYSTICK_Y_PIN);
        orientedRawFromPhysicalRaw(xRaw, yRaw, xRaw, yRaw);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);
        const MaprilAction action = maprilApp.updateFromJoystick(xRaw, yRaw, switchPressed, JOYSTICK_DEADZONE);
        if (action == MaprilAction::OpenAutonomous)
        {
            openAutonomousSetup();
        }
        else if (action == MaprilAction::BackHome)
        {
            currentScreen = Screen::Home;
            menuState.menuNeedsRefresh = true;
            logStateChange("Back to the AMOS RM home menu.");
        }
    }
    else if (currentScreen == Screen::Settings)
    {
        int xDelta = analogRead(JOYSTICK_X_PIN) - joystickCenterX;
        int yDelta = analogRead(JOYSTICK_Y_PIN) - joystickCenterY;
        remapJoystickDeltaForOrientation(xDelta, yDelta, xDelta, yDelta);
        const bool switchPressed = (digitalRead(JOYSTICK_SWITCH_PIN) == LOW);

        const uint8_t beforeBrightness = settingsApp.brightness();
        const uint8_t beforeSaturation = settingsApp.saturation();
        const bool beforeOrientationLock = settingsApp.orientationLockEnabled();
        const AppLanguage before = currentLanguage;
        const SettingsAction action = settingsApp.update(xDelta, yDelta, switchPressed, JOYSTICK_DEADZONE);

        if (!beforeOrientationLock && settingsApp.orientationLockEnabled())
        {
            lockedOrientation = uiOrientation;
            logDebug("Orientation locked at current pose.");
        }

        if (settingsApp.brightness() != beforeBrightness)
        {
            applyDisplayBrightness(settingsApp.brightness());
        }

        if (settingsApp.saturation() != beforeSaturation)
        {
            uiSaturationPercent = settingsApp.saturation();
            maprilApp.setSaturation(uiSaturationPercent);
            menuState.menuNeedsRefresh = true;
            maprilApp.markRefresh();
            settingsApp.markRefresh();
        }

        currentLanguage = settingsApp.language();
        if (currentLanguage != before)
        {
            dino.setLanguage(currentLanguage);
            maprilApp.setLanguage(currentLanguage);
            settingsApp.setLanguage(currentLanguage);
            menuState.menuNeedsRefresh = true;
            maprilApp.markRefresh();
            settingsApp.markRefresh();
        }

        if (action == SettingsAction::Back)
        {
            currentScreen = Screen::Home;
            menuState.menuNeedsRefresh = true;
        }
    }
    else if (currentScreen == Screen::AutonomousSetup)
    {
        updateAutonomousSetupFromJoystick();
    }
    else if (currentScreen == Screen::AutonomousRunning)
    {
        updateAutonomousRunningFromJoystick();
    }
    else if (currentScreen == Screen::GameMenu)
    {
        updateGameMenuFromJoystick();
    }
    else if (currentScreen == Screen::GameHelp)
    {
        updateGameHelpFromJoystick();
    }
    else if (currentScreen == Screen::GamePlaying)
    {
        updateGamePlayingFromJoystick();
    }
    const bool appRefresh = (currentScreen == Screen::MaprilControl && maprilApp.needsRefresh()) ||
                            (currentScreen == Screen::Settings && settingsApp.needsRefresh());
    if (menuState.menuNeedsRefresh || appRefresh)
    {
        if (currentScreen == Screen::MaprilControl)
        {
            maprilApp.clearRefresh();
        }
        if (currentScreen == Screen::Settings)
        {
            settingsApp.clearRefresh();
        }
        renderDisplayMenu();
        menuState.menuNeedsRefresh = false;
    }

    digitalWrite(STATUS_LED, LOW);
    delay(currentScreen == Screen::GamePlaying ? 4 : 25);
}
