#include <Arduino.h>
#include <BluetoothSerial.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include "eye_animations.h"

// Motor pins (H-bridge inputs)
constexpr uint8_t RIGHT_IN1 = 26;
constexpr uint8_t RIGHT_IN2 = 27;
constexpr uint8_t LEFT_IN1 = 32;
constexpr uint8_t LEFT_IN2 = 14;

// PWM setup (ESP32 LEDC)
constexpr uint8_t PWM_BITS = 8;      // 0-255 duty
constexpr uint32_t PWM_FREQ = 15000; // Better low-speed torque while still mostly inaudible
constexpr uint8_t CH_RIGHT_IN1 = 0;
constexpr uint8_t CH_RIGHT_IN2 = 1;
constexpr uint8_t CH_LEFT_IN1 = 2;
constexpr uint8_t CH_LEFT_IN2 = 3;
constexpr uint8_t OLED_ADDR = 0x3C;
constexpr int16_t OLED_WIDTH = 128;
constexpr int16_t OLED_HEIGHT = 64;

enum class Motion
{
  STOP,
  FORWARD,
  BACKWARD,
  TURN_LEFT,
  TURN_RIGHT
};

enum class DriveState
{
  IDLE,
  MOVING
};

enum class IdleAnim
{
  NONE,
  DOUBLE_BLINK,
  LOOK_AROUND,
  EYEBROW_BOUNCE
};

// Tuned to keep all available speed levels useful on small geared DC motors.
const uint8_t SPEED_LEVEL_DUTY[4] = {150, 185, 220, 255};
constexpr uint8_t TURN_ARC_SCALE_PERCENT = 20;

uint8_t selectedSpeedLevel = 1;
Motion currentMotion = Motion::STOP;
DriveState driveState = DriveState::IDLE;
uint32_t lastMotionCommandMs = 0;
constexpr uint32_t MOTION_TIMEOUT_MS = 200;
BluetoothSerial SerialBT;
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
bool displayReady = false;
uint32_t lastFaceFrameMs = 0;
constexpr uint32_t FACE_FRAME_MS = 60;
Motion lastDisplayMotion = Motion::STOP;
uint32_t lastDisplayStateChangeMs = 0;
uint32_t lastIdleRollMs = 0;
IdleAnim activeIdleAnim = IdleAnim::NONE;
uint32_t idleAnimStartMs = 0;
constexpr uint32_t IDLE_ANIM_TRIGGER_DELAY_MS = 5000;
constexpr uint32_t IDLE_ANIM_ROLL_INTERVAL_MS = 1000;
constexpr uint8_t IDLE_ANIM_ROLL_PERCENT = 10;
constexpr uint16_t BT_COMMAND_MAX_LEN = 96;
constexpr uint16_t BLE_RX_QUEUE_MAX = 256;

constexpr char BLE_SERVICE_UUID[] = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char BLE_RX_CHAR_UUID[] = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char BLE_TX_CHAR_UUID[] = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

EyeAnimationId defaultIdleAnimation = EyeAnimationId::IDLE_SOFT;

BLECharacteristic *bleTxCharacteristic = nullptr;
bool bleClientConnected = false;
bool bleRestartAdvertising = false;

char bleRxQueue[BLE_RX_QUEUE_MAX];
volatile uint16_t bleRxHead = 0;
volatile uint16_t bleRxTail = 0;
portMUX_TYPE bleRxMux = portMUX_INITIALIZER_UNLOCKED;

struct InputParserState
{
  String buffer;
  bool collectingCommand = false;
};

InputParserState btParser;
InputParserState bleParser;

void announce(const String &message);
void processBufferedCommand(InputParserState &parser, const char *sourceLabel);
void processIncomingChar(char command, InputParserState &parser, const char *sourceLabel, uint32_t now, bool &motionCommandReceived);

void bleQueuePush(const uint8_t *data, size_t len)
{
  if (data == nullptr || len == 0)
  {
    return;
  }

  portENTER_CRITICAL(&bleRxMux);
  for (size_t i = 0; i < len; ++i)
  {
    const uint16_t nextHead = static_cast<uint16_t>((bleRxHead + 1U) % BLE_RX_QUEUE_MAX);
    if (nextHead == bleRxTail)
    {
      break;
    }

    bleRxQueue[bleRxHead] = static_cast<char>(data[i]);
    bleRxHead = nextHead;
  }
  portEXIT_CRITICAL(&bleRxMux);
}

bool bleQueuePop(char &out)
{
  bool hasValue = false;

  portENTER_CRITICAL(&bleRxMux);
  if (bleRxTail != bleRxHead)
  {
    out = bleRxQueue[bleRxTail];
    bleRxTail = static_cast<uint16_t>((bleRxTail + 1U) % BLE_RX_QUEUE_MAX);
    hasValue = true;
  }
  portEXIT_CRITICAL(&bleRxMux);

  return hasValue;
}

class CarBleServerCallbacks : public BLEServerCallbacks
{
  void onConnect(BLEServer *server) override
  {
    (void)server;
    bleClientConnected = true;
  }

  void onDisconnect(BLEServer *server) override
  {
    (void)server;
    bleClientConnected = false;
    bleRestartAdvertising = true;
  }
};

class CarBleRxCallbacks : public BLECharacteristicCallbacks
{
  void onWrite(BLECharacteristic *characteristic) override
  {
    const std::string value = characteristic->getValue();
    if (value.empty())
    {
      return;
    }

    bleQueuePush(reinterpret_cast<const uint8_t *>(value.data()), value.size());
  }
};

void setupBle()
{
  BLEDevice::init("Car_Test_2_0_BLE");
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new CarBleServerCallbacks());

  BLEService *service = server->createService(BLE_SERVICE_UUID);

  bleTxCharacteristic = service->createCharacteristic(
      BLE_TX_CHAR_UUID,
      BLECharacteristic::PROPERTY_NOTIFY);
  bleTxCharacteristic->addDescriptor(new BLE2902());

  BLECharacteristic *bleRxCharacteristic = service->createCharacteristic(
      BLE_RX_CHAR_UUID,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  bleRxCharacteristic->setCallbacks(new CarBleRxCallbacks());

  service->start();

  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(BLE_SERVICE_UUID);
  advertising->setScanResponse(true);
  advertising->setMinPreferred(0x06);
  advertising->setMinPreferred(0x12);

  BLEDevice::startAdvertising();
}

Motion activeDisplayMotion()
{
  return (driveState == DriveState::MOVING) ? currentMotion : Motion::STOP;
}

int16_t triangleWave(uint32_t now, uint16_t periodMs, int16_t amplitude)
{
  if (periodMs == 0 || amplitude <= 0)
  {
    return 0;
  }

  const uint16_t half = periodMs / 2;
  const uint16_t phase = now % periodMs;
  if (phase < half)
  {
    return -amplitude + (2 * amplitude * phase) / half;
  }
  return amplitude - (2 * amplitude * (phase - half)) / half;
}

void drawEye(int16_t x, int16_t y, int16_t w, int16_t h, int16_t pupilOffsetX, int16_t pupilOffsetY, int16_t pupilRadius)
{
  display.fillRoundRect(x, y, w, h, 4, SSD1306_WHITE);
  display.drawRoundRect(x, y, w, h, 4, SSD1306_BLACK);
  const int16_t cx = x + (w / 2) + pupilOffsetX;
  const int16_t cy = y + (h / 2) + pupilOffsetY;
  display.fillCircle(cx, cy, pupilRadius, SSD1306_BLACK);
}

void drawEyebrow(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
  display.drawLine(x1, y1, x2, y2, SSD1306_WHITE);
  display.drawLine(x1, y1 + 1, x2, y2 + 1, SSD1306_WHITE);
}

void drawTinyZ(int16_t x, int16_t y)
{
  display.drawLine(x, y, x + 4, y, SSD1306_WHITE);
  display.drawLine(x + 4, y, x, y + 4, SSD1306_WHITE);
  display.drawLine(x, y + 4, x + 4, y + 4, SSD1306_WHITE);
}

void drawTearDrop(int16_t x, int16_t y)
{
  display.fillCircle(x, y + 2, 1, SSD1306_WHITE);
  display.drawPixel(x, y, SSD1306_WHITE);
  display.drawPixel(x - 1, y + 1, SSD1306_WHITE);
  display.drawPixel(x + 1, y + 1, SSD1306_WHITE);
}

void drawSpark(int16_t x, int16_t y)
{
  display.drawLine(x - 2, y, x + 2, y, SSD1306_WHITE);
  display.drawLine(x, y - 2, x, y + 2, SSD1306_WHITE);
  display.drawPixel(x - 1, y - 1, SSD1306_WHITE);
  display.drawPixel(x + 1, y + 1, SSD1306_WHITE);
  display.drawPixel(x - 1, y + 1, SSD1306_WHITE);
  display.drawPixel(x + 1, y - 1, SSD1306_WHITE);
}

void drawIdlePizzazz(EyeAnimationId id, uint32_t now)
{
  const int16_t bob = triangleWave(now, 900, 2);

  switch (id)
  {
  case EyeAnimationId::IDLE_SOFT:
    display.drawPixel(47, 52, SSD1306_WHITE);
    display.drawPixel(80, 52, SSD1306_WHITE);
    break;
  case EyeAnimationId::READY_FORWARD:
    display.drawLine(6, 28, 14, 28, SSD1306_WHITE);
    display.drawLine(113, 28, 121, 28, SSD1306_WHITE);
    break;
  case EyeAnimationId::CAUTIOUS_BACKWARD:
    display.drawLine(58, 7, 62, 10, SSD1306_WHITE);
    display.drawLine(62, 10, 66, 7, SSD1306_WHITE);
    display.drawLine(66, 7, 70, 10, SSD1306_WHITE);
    break;
  case EyeAnimationId::TURN_LEFT_GLANCE:
    display.drawLine(6, 36, 16, 36, SSD1306_WHITE);
    display.drawLine(6, 36, 10, 33, SSD1306_WHITE);
    display.drawLine(6, 36, 10, 39, SSD1306_WHITE);
    break;
  case EyeAnimationId::TURN_RIGHT_GLANCE:
    display.drawLine(112, 36, 122, 36, SSD1306_WHITE);
    display.drawLine(122, 36, 118, 33, SSD1306_WHITE);
    display.drawLine(122, 36, 118, 39, SSD1306_WHITE);
    break;
  case EyeAnimationId::DOUBLE_BLINK:
    display.drawPixel(62, 9, SSD1306_WHITE);
    display.drawPixel(66, 9, SSD1306_WHITE);
    break;
  case EyeAnimationId::LOOK_AROUND:
    display.drawRect(2, 2, 124, 60, SSD1306_WHITE);
    break;
  case EyeAnimationId::EYEBROW_BOUNCE:
    display.drawLine(60, 8 + bob, 64, 4 + bob, SSD1306_WHITE);
    display.drawLine(64, 4 + bob, 68, 8 + bob, SSD1306_WHITE);
    break;
  case EyeAnimationId::CURIOUS:
    display.drawCircle(112, 8, 3, SSD1306_WHITE);
    display.drawPixel(112, 14, SSD1306_WHITE);
    break;
  case EyeAnimationId::SLEEPY:
    drawTinyZ(104, 6);
    drawTinyZ(110, 2);
    break;
  case EyeAnimationId::SURPRISED:
    display.drawLine(64, 2, 64, 10, SSD1306_WHITE);
    display.drawCircle(64, 13, 1, SSD1306_WHITE);
    break;
  case EyeAnimationId::FOCUSED:
    display.drawCircle(64, 32, 25, SSD1306_WHITE);
    break;
  case EyeAnimationId::WINK_LEFT:
    drawSpark(18, 11);
    break;
  case EyeAnimationId::WINK_RIGHT:
    drawSpark(110, 11);
    break;
  case EyeAnimationId::SHY:
    display.drawLine(34, 50, 46, 50, SSD1306_WHITE);
    display.drawLine(82, 50, 94, 50, SSD1306_WHITE);
    break;
  case EyeAnimationId::EXCITED:
    drawSpark(18, 8);
    drawSpark(110, 8);
    drawSpark(64, 6);
    break;
  case EyeAnimationId::DETERMINED:
    display.drawLine(30, 53, 50, 53, SSD1306_WHITE);
    display.drawLine(78, 53, 98, 53, SSD1306_WHITE);
    break;
  case EyeAnimationId::SUSPICIOUS:
    display.drawLine(8, 44, 22, 44, SSD1306_WHITE);
    break;
  case EyeAnimationId::DIZZY:
    display.drawCircle(14, 50, 3, SSD1306_WHITE);
    display.drawCircle(114, 50, 3, SSD1306_WHITE);
    break;
  case EyeAnimationId::CHILL:
    display.drawLine(10, 52, 16, 49, SSD1306_WHITE);
    display.drawLine(16, 49, 22, 52, SSD1306_WHITE);
    display.drawLine(22, 52, 28, 49, SSD1306_WHITE);
    break;
  case EyeAnimationId::NERVOUS:
    drawTearDrop(22, 44);
    drawTearDrop(106, 44);
    break;
  case EyeAnimationId::PROUD:
    display.drawLine(58, 6, 64, 2, SSD1306_WHITE);
    display.drawLine(64, 2, 70, 6, SSD1306_WHITE);
    display.drawLine(58, 6, 70, 6, SSD1306_WHITE);
    break;
  case EyeAnimationId::SAD:
    drawTearDrop(26, 46 + (bob > 0 ? 1 : 0));
    drawTearDrop(102, 46 + (bob > 0 ? 1 : 0));
    break;
  case EyeAnimationId::ANGRY:
    display.drawLine(8, 8, 16, 4, SSD1306_WHITE);
    display.drawLine(120, 8, 112, 4, SSD1306_WHITE);
    break;
  case EyeAnimationId::DREAMY:
    drawSpark(22, 8);
    drawSpark(104, 8);
    break;
  case EyeAnimationId::SCAN_UP_DOWN:
    display.drawLine(120, 14, 120, 24, SSD1306_WHITE);
    display.drawLine(118, 16, 120, 14, SSD1306_WHITE);
    display.drawLine(122, 16, 120, 14, SSD1306_WHITE);
    display.drawLine(118, 22, 120, 24, SSD1306_WHITE);
    display.drawLine(122, 22, 120, 24, SSD1306_WHITE);
    break;
  case EyeAnimationId::CELEBRATE:
    drawSpark(10, 10);
    drawSpark(118, 10);
    drawSpark(64, 6 + bob);
    display.drawPixel(52, 8, SSD1306_WHITE);
    display.drawPixel(76, 8, SSD1306_WHITE);
    break;
  case EyeAnimationId::ALARM:
    if (((now / 180) % 2) == 0)
    {
      display.fillRect(2, 2, 7, 60, SSD1306_WHITE);
      display.fillRect(119, 2, 7, 60, SSD1306_WHITE);
    }
    break;
  case EyeAnimationId::HIGH_STONER:
    display.drawCircle(108, 10, 2, SSD1306_WHITE);
    display.drawCircle(111, 7, 2, SSD1306_WHITE);
    display.drawCircle(114, 5, 1, SSD1306_WHITE);
    break;
  case EyeAnimationId::CRYING:
    drawTearDrop(24, 44 + (now / 150) % 3);
    drawTearDrop(28, 48 + (now / 180) % 3);
    drawTearDrop(100, 44 + (now / 140) % 3);
    drawTearDrop(104, 48 + (now / 170) % 3);
    break;
  }
}

bool handleFaceCommand(const String &rawCommand)
{
  String command = rawCommand;
  command.trim();

  if (!command.startsWith("FACE-"))
  {
    return false;
  }

  String animationId = command.substring(5);
  animationId.trim();

  if (animationId.length() >= 2)
  {
    const char first = animationId.charAt(0);
    const char last = animationId.charAt(animationId.length() - 1);
    if ((first == '"' && last == '"') || (first == '\'' && last == '\''))
    {
      animationId = animationId.substring(1, animationId.length() - 1);
      animationId.trim();
    }
  }

  animationId.toLowerCase();

  if (animationId.isEmpty())
  {
    announce("FACE command error: missing animation id. Example: FACE-\"idle_soft\"");
    return true;
  }

  const EyeAnimationProfile *profile = eyeAnimationByName(animationId.c_str());
  if (profile == nullptr)
  {
    String msg = "FACE command error: unknown animation id '" + animationId + "'";
    announce(msg);
    return true;
  }

  defaultIdleAnimation = profile->id;
  lastDisplayStateChangeMs = millis();
  lastIdleRollMs = millis();
  activeIdleAnim = IdleAnim::NONE;
  announce(String("Idle face set to '") + profile->name + "'");
  return true;
}

void startIdleAnimation(IdleAnim anim, uint32_t now)
{
  activeIdleAnim = anim;
  idleAnimStartMs = now;
}

void maybeStartIdleAnimation(uint32_t now)
{
  if (activeIdleAnim != IdleAnim::NONE)
  {
    return;
  }

  if ((now - lastDisplayStateChangeMs) < IDLE_ANIM_TRIGGER_DELAY_MS)
  {
    return;
  }

  if ((now - lastIdleRollMs) < IDLE_ANIM_ROLL_INTERVAL_MS)
  {
    return;
  }

  lastIdleRollMs = now;

  if (random(100) >= IDLE_ANIM_ROLL_PERCENT)
  {
    return;
  }

  switch (random(3))
  {
  case 0:
    startIdleAnimation(IdleAnim::DOUBLE_BLINK, now);
    break;
  case 1:
    startIdleAnimation(IdleAnim::LOOK_AROUND, now);
    break;
  default:
    startIdleAnimation(IdleAnim::EYEBROW_BOUNCE, now);
    break;
  }
}

void updateIdleAnimationLifetime(uint32_t now)
{
  if (activeIdleAnim == IdleAnim::NONE)
  {
    return;
  }

  uint32_t durationMs = 0;
  switch (activeIdleAnim)
  {
  case IdleAnim::DOUBLE_BLINK:
    durationMs = 700;
    break;
  case IdleAnim::LOOK_AROUND:
    durationMs = 1100;
    break;
  case IdleAnim::EYEBROW_BOUNCE:
    durationMs = 800;
    break;
  case IdleAnim::NONE:
    break;
  }

  if ((now - idleAnimStartMs) >= durationMs)
  {
    activeIdleAnim = IdleAnim::NONE;
  }
}

void renderFace(Motion motion, uint32_t now)
{
  if (!displayReady)
  {
    return;
  }

  display.clearDisplay();

  const int16_t leftEyeX = 16;
  const int16_t rightEyeX = 74;
  int16_t eyeY = 19;
  const int16_t eyeW = 38;
  int16_t eyeH = 34;
  int16_t pupilOffsetX = triangleWave(now, 1300, 1);
  int16_t pupilOffsetY = triangleWave(now + 300, 1000, 1);
  int16_t pupilRadius = 6;
  int16_t stateOffsetX = 0;
  int16_t stateOffsetY = 0;
  int16_t browOffsetY = 0;
  int16_t leftBrowTilt = 0;
  int16_t rightBrowTilt = 0;
  const bool blink = (now % 2600) < 120;
  const EyeAnimationProfile *idleProfile = nullptr;

  switch (motion)
  {
  case Motion::TURN_LEFT:
    stateOffsetX = 8;
    eyeY = 21;
    eyeH = 30;
    leftBrowTilt = 2;
    rightBrowTilt = -2;
    break;
  case Motion::TURN_RIGHT:
    stateOffsetX = -8;
    eyeY = 21;
    eyeH = 30;
    leftBrowTilt = -2;
    rightBrowTilt = 2;
    break;
  case Motion::BACKWARD:
    // Cautious: narrower eyes, pupils lifted up.
    eyeY = 23;
    eyeH = 24;
    pupilRadius = 5;
    stateOffsetY = -5;
    browOffsetY = -3;
    leftBrowTilt = 2;
    rightBrowTilt = 2;
    break;
  case Motion::FORWARD:
    // Ready to go: wide eyes with a focused slight downward gaze.
    eyeY = 18;
    eyeH = 36;
    pupilRadius = 7;
    stateOffsetY = 3;
    leftBrowTilt = -3;
    rightBrowTilt = -3;
    break;
  case Motion::STOP:
    eyeY = 20;
    eyeH = 32;
    browOffsetY = -1;
    break;
  }

  if (motion == Motion::STOP)
  {
    idleProfile = eyeAnimationById(defaultIdleAnimation);
    const EyeAnimationProfile *profile = idleProfile;
    if (profile != nullptr)
    {
      eyeY += profile->eyeYOffset;
      eyeH += profile->eyeHeightDelta;
      stateOffsetX += profile->pupilOffsetX;
      stateOffsetY += profile->pupilOffsetY;
      pupilRadius += profile->pupilRadiusDelta;
      leftBrowTilt += profile->leftBrowTilt;
      rightBrowTilt += profile->rightBrowTilt;
      browOffsetY += profile->browYOffset;

      if (!profile->useWaveMotion)
      {
        pupilOffsetX = 0;
        pupilOffsetY = 0;
      }

      if (!profile->useAutoBlink)
      {
        // Suppress default blink by moving blink window out of range.
        // Idle animations can still force blinks explicitly.
      }
    }
  }

  if (activeIdleAnim == IdleAnim::LOOK_AROUND)
  {
    const uint32_t t = now - idleAnimStartMs;
    stateOffsetX += triangleWave(t, 500, 10);
  }

  if (activeIdleAnim == IdleAnim::EYEBROW_BOUNCE)
  {
    const uint32_t t = now - idleAnimStartMs;
    browOffsetY -= abs(triangleWave(t, 300, 4));
  }

  pupilOffsetX += stateOffsetX;
  pupilOffsetY += stateOffsetY;

  bool shouldBlink = blink;
  if (motion == Motion::STOP)
  {
    const EyeAnimationProfile *profile = idleProfile;
    if (profile != nullptr && !profile->useAutoBlink)
    {
      shouldBlink = false;
    }
  }

  if (activeIdleAnim == IdleAnim::DOUBLE_BLINK)
  {
    const uint32_t t = now - idleAnimStartMs;
    shouldBlink = (t < 140) || (t > 260 && t < 400);
  }

  eyeH = max<int16_t>(6, eyeH);
  pupilRadius = max<int16_t>(1, pupilRadius);

  if (shouldBlink)
  {
    eyeH = 8;
    pupilRadius = 2;
  }

  drawEye(leftEyeX, eyeY, eyeW, eyeH, pupilOffsetX, pupilOffsetY, pupilRadius);
  drawEye(rightEyeX, eyeY, eyeW, eyeH, pupilOffsetX, pupilOffsetY, pupilRadius);

  const int16_t browY = eyeY - 7 + browOffsetY;
  drawEyebrow(leftEyeX - 2, browY + leftBrowTilt, leftEyeX + eyeW + 1, browY - leftBrowTilt);
  drawEyebrow(rightEyeX - 2, browY + rightBrowTilt, rightEyeX + eyeW + 1, browY - rightBrowTilt);

  if (motion == Motion::STOP && idleProfile != nullptr)
  {
    drawIdlePizzazz(idleProfile->id, now);
  }

  display.display();
}

void updateFace(uint32_t now)
{
  const Motion displayMotion = activeDisplayMotion();

  if (displayMotion != lastDisplayMotion)
  {
    lastDisplayMotion = displayMotion;
    lastDisplayStateChangeMs = now;
    lastIdleRollMs = now;
    activeIdleAnim = IdleAnim::NONE;
  }

  updateIdleAnimationLifetime(now);
  maybeStartIdleAnimation(now);

  if (!displayReady || (now - lastFaceFrameMs) < FACE_FRAME_MS)
  {
    return;
  }

  lastFaceFrameMs = now;
  renderFace(displayMotion, now);
}

const char *motionToString(Motion motion)
{
  switch (motion)
  {
  case Motion::STOP:
    return "STOP";
  case Motion::FORWARD:
    return "FORWARD";
  case Motion::BACKWARD:
    return "BACKWARD";
  case Motion::TURN_LEFT:
    return "TURN_LEFT";
  case Motion::TURN_RIGHT:
    return "TURN_RIGHT";
  }

  return "UNKNOWN";
}

const char *driveStateToString(DriveState state)
{
  switch (state)
  {
  case DriveState::IDLE:
    return "IDLE";
  case DriveState::MOVING:
    return "MOVING";
  }

  return "UNKNOWN";
}

void announce(const String &message)
{
  Serial.println(message);
  if (SerialBT.hasClient())
  {
    SerialBT.println(message);
  }

  if (bleTxCharacteristic != nullptr && bleClientConnected)
  {
    String payload = message;
    payload += '\n';
    bleTxCharacteristic->setValue(reinterpret_cast<uint8_t *>(const_cast<char *>(payload.c_str())), payload.length());
    bleTxCharacteristic->notify();
  }
}

void announceState(const char *prefix)
{
  const Motion displayMotion = (driveState == DriveState::IDLE) ? Motion::STOP : currentMotion;
  String message = String(prefix) + " | state=" + driveStateToString(driveState) +
                   " | motion=" + motionToString(displayMotion) +
                   " | speedLevel=" + String(selectedSpeedLevel) +
                   " | duty=" + String(SPEED_LEVEL_DUTY[selectedSpeedLevel]);
  announce(message);
}

void setMotor(int16_t rightSpeed, int16_t leftSpeed)
{
  // rightSpeed/leftSpeed range: -255..255
  rightSpeed = constrain(rightSpeed, -255, 255);
  leftSpeed = constrain(leftSpeed, -255, 255);

  if (rightSpeed >= 0)
  {
    ledcWrite(CH_RIGHT_IN1, rightSpeed);
    ledcWrite(CH_RIGHT_IN2, 0);
  }
  else
  {
    ledcWrite(CH_RIGHT_IN1, 0);
    ledcWrite(CH_RIGHT_IN2, -rightSpeed);
  }

  if (leftSpeed >= 0)
  {
    ledcWrite(CH_LEFT_IN1, leftSpeed);
    ledcWrite(CH_LEFT_IN2, 0);
  }
  else
  {
    ledcWrite(CH_LEFT_IN1, 0);
    ledcWrite(CH_LEFT_IN2, -leftSpeed);
  }
}

void stopMotors()
{
  setMotor(0, 0);
}

void applyMotion(uint32_t now);

void handleMotionCommand(Motion newMotion, const char *label, uint32_t now)
{
  currentMotion = newMotion;
  driveState = DriveState::MOVING;
  lastMotionCommandMs = now;
  applyMotion(now);
  announceState(label);
}

void applyMotion(uint32_t now)
{
  const int16_t duty = SPEED_LEVEL_DUTY[selectedSpeedLevel];
  const int16_t turnArcDuty = (duty * TURN_ARC_SCALE_PERCENT) / 100;

  switch (currentMotion)
  {
  case Motion::STOP:
    setMotor(0, 0);
    break;
  case Motion::FORWARD:
    setMotor(duty, duty);
    break;
  case Motion::BACKWARD:
    setMotor(-duty, -duty);
    break;
  case Motion::TURN_LEFT:
    // Forward arc: right wheel faster, left wheel slower.
    setMotor(duty, turnArcDuty);
    break;
  case Motion::TURN_RIGHT:
    // Forward arc: left wheel faster, right wheel slower.
    setMotor(turnArcDuty, duty);
    break;
  }
}

void setupPwmChannel(uint8_t channel, uint8_t pin)
{
  ledcSetup(channel, PWM_FREQ, PWM_BITS);
  ledcAttachPin(pin, channel);
  ledcWrite(channel, 0);
}

void setup()
{
  Serial.begin(115200);
  SerialBT.begin("Car_Test_2_0");
  setupBle();
  randomSeed(static_cast<uint32_t>(micros()));

  Wire.begin(21, 22);
  displayReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (displayReady)
  {
    renderFace(Motion::STOP, millis());
  }
  else
  {
    announce("OLED init failed; running motor control only.");
  }

  setupPwmChannel(CH_RIGHT_IN1, RIGHT_IN1);
  setupPwmChannel(CH_RIGHT_IN2, RIGHT_IN2);
  setupPwmChannel(CH_LEFT_IN1, LEFT_IN1);
  setupPwmChannel(CH_LEFT_IN2, LEFT_IN2);

  currentMotion = Motion::STOP;
  applyMotion(millis());
  lastDisplayMotion = Motion::STOP;
  lastDisplayStateChangeMs = millis();
  lastIdleRollMs = millis();

  announce("Bluetooth Serial motor control ready.");
  announce("BLE motor control ready (service: Nordic UART style).");
  announce("Use FACE-\"animation_id\" to set idle face. Example: FACE-\"idle_soft\"");
  announceState("BOOT");
}

void loop()
{
  const uint32_t now = millis();
  bool motionCommandReceived = false;

  while (SerialBT.available())
  {
    const char command = static_cast<char>(SerialBT.read());
    processIncomingChar(command, btParser, "BT", now, motionCommandReceived);
  }

  char bleChar = 0;
  while (bleQueuePop(bleChar))
  {
    processIncomingChar(bleChar, bleParser, "BLE", now, motionCommandReceived);
  }

  if (bleRestartAdvertising)
  {
    BLEDevice::startAdvertising();
    bleRestartAdvertising = false;
    announce("BLE client disconnected; advertising resumed.");
  }

  // Stop only if no motion command refresh arrives within the timeout window.
  if (!motionCommandReceived && driveState == DriveState::MOVING && (now - lastMotionCommandMs) > MOTION_TIMEOUT_MS)
  {
    driveState = DriveState::IDLE;
    stopMotors();
    announceState("TIMEOUT STOP");
  }

  updateFace(now);
}

void processBufferedCommand(InputParserState &parser, const char *sourceLabel)
{
  if (parser.buffer.isEmpty())
  {
    parser.collectingCommand = false;
    return;
  }

  const String command = parser.buffer;
  parser.buffer = "";
  parser.collectingCommand = false;

  if (handleFaceCommand(command))
  {
    return;
  }

  announce(String("Unknown ") + sourceLabel + " command: " + command);
}

void processIncomingChar(char command, InputParserState &parser, const char *sourceLabel, uint32_t now, bool &motionCommandReceived)
{
  if (parser.collectingCommand)
  {
    if (command == '\r' || command == '\n')
    {
      processBufferedCommand(parser, sourceLabel);
    }
    else if (command >= 32 && command <= 126)
    {
      if (parser.buffer.length() < BT_COMMAND_MAX_LEN)
      {
        parser.buffer += command;
      }
    }
    return;
  }

  if (command == 'F' || command == 'f')
  {
    parser.collectingCommand = true;
    parser.buffer = "F";
    return;
  }

  switch (command)
  {
  case '1':
    selectedSpeedLevel = 1;
    if (driveState == DriveState::MOVING)
    {
      applyMotion(now);
    }
    announceState("CMD NUM 1");
    break;
  case '2':
    selectedSpeedLevel = 2;
    if (driveState == DriveState::MOVING)
    {
      applyMotion(now);
    }
    announceState("CMD NUM 2");
    break;
  case '3':
    selectedSpeedLevel = 3;
    if (driveState == DriveState::MOVING)
    {
      applyMotion(now);
    }
    announceState("CMD NUM 3");
    break;
  case 'W':
  case 'w':
    handleMotionCommand(Motion::FORWARD, "CMD FORWARD", now);
    motionCommandReceived = true;
    break;
  case 'S':
  case 's':
    handleMotionCommand(Motion::BACKWARD, "CMD BACKWARD", now);
    motionCommandReceived = true;
    break;
  case 'A':
  case 'a':
    handleMotionCommand(Motion::TURN_LEFT, "CMD TURN LEFT", now);
    motionCommandReceived = true;
    break;
  case 'D':
  case 'd':
    handleMotionCommand(Motion::TURN_RIGHT, "CMD TURN RIGHT", now);
    motionCommandReceived = true;
    break;
  case 'X':
  case 'x':
    driveState = DriveState::IDLE;
    currentMotion = Motion::STOP;
    stopMotors();
    announceState("CMD STOP");
    break;
  case '\r':
  case '\n':
  case ' ':
    break;
  default:
    break;
  }
}
