#include <Arduino.h>
#include <BluetoothSerial.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Motor pins (H-bridge inputs)
constexpr uint8_t RIGHT_IN1 = 32;
constexpr uint8_t RIGHT_IN2 = 14;
constexpr uint8_t LEFT_IN1 = 26;
constexpr uint8_t LEFT_IN2 = 27;

// PWM setup (ESP32 LEDC)
constexpr uint8_t PWM_BITS = 8;      // 0-255 duty
constexpr uint32_t PWM_FREQ = 15000; // Better low-speed torque while still mostly inaudible
constexpr uint8_t CH_RIGHT_IN1 = 0;
constexpr uint8_t CH_RIGHT_IN2 = 1;
constexpr uint8_t CH_LEFT_IN1 = 2;
constexpr uint8_t CH_LEFT_IN2 = 3;
constexpr uint8_t OLED_ADDR = 0x3D;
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

void renderFace(Motion motion, uint32_t now)
{
  if (!displayReady)
  {
    return;
  }

  (void)motion;

  display.clearDisplay();
  display.drawRoundRect(8, 6, 112, 52, 10, SSD1306_WHITE);

  const int16_t leftEyeX = 30;
  const int16_t rightEyeX = 76;
  const int16_t eyeY = 22;
  const int16_t eyeW = 22;
  int16_t eyeH = 14;
  int16_t pupilOffsetX = triangleWave(now, 1200, 1);
  int16_t pupilOffsetY = triangleWave(now + 300, 900, 1);
  int16_t pupilRadius = 3;
  const bool blink = (now % 2600) < 120;
  if (blink)
  {
    eyeH = 4;
    pupilRadius = 1;
  }

  drawEye(leftEyeX, eyeY, eyeW, eyeH, pupilOffsetX, pupilOffsetY, pupilRadius);
  drawEye(rightEyeX, eyeY, eyeW, eyeH, pupilOffsetX, pupilOffsetY, pupilRadius);

  // Happy eyebrows and smile, always shown for bring-up testing.
  display.drawLine(leftEyeX - 2, eyeY - 5, leftEyeX + eyeW + 1, eyeY - 8, SSD1306_WHITE);
  display.drawLine(rightEyeX - 2, eyeY - 8, rightEyeX + eyeW + 1, eyeY - 5, SSD1306_WHITE);
  display.drawPixel(52, 45, SSD1306_WHITE);
  display.drawPixel(76, 45, SSD1306_WHITE);
  display.drawLine(53, 46, 75, 46, SSD1306_WHITE);
  display.drawLine(55, 47, 73, 47, SSD1306_WHITE);
  display.drawLine(58, 48, 70, 48, SSD1306_WHITE);

  display.display();
}

void updateFace(uint32_t now)
{
  if (!displayReady || (now - lastFaceFrameMs) < FACE_FRAME_MS)
  {
    return;
  }

  lastFaceFrameMs = now;
  renderFace(activeDisplayMotion(), now);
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

  Wire.begin();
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

  announce("Bluetooth motor control ready.");
  announceState("BOOT");
}

void loop()
{
  const uint32_t now = millis();
  bool motionCommandReceived = false;

  while (SerialBT.available())
  {
    const char command = static_cast<char>(SerialBT.read());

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

  // Stop only if no motion command refresh arrives within the timeout window.
  if (!motionCommandReceived && driveState == DriveState::MOVING && (now - lastMotionCommandMs) > MOTION_TIMEOUT_MS)
  {
    driveState = DriveState::IDLE;
    stopMotors();
    announceState("TIMEOUT STOP");
  }

  updateFace(now);
}
