#pragma once

#include <Arduino.h>
#include <Wire.h>

struct ImuAxes
{
    float x;
    float y;
    float z;
};

class ImuMpu6050
{
public:
    bool begin(TwoWire &wire = Wire, uint8_t i2cAddress = 0x68);

    // Captures a baseline so future X/Y/Z calls are relative to your chosen start position.
    bool setInitialZero(uint16_t samples = 200);

    bool update();
    float getX() const;
    float getY() const;
    float getZ() const;
    float getYawRad() const;
    float getGyroZDegPerSec() const;
    void zeroYaw();
    ImuAxes getAxes() const;

private:
    bool readAccelGyroRaw(int16_t &accelX, int16_t &accelY, int16_t &accelZ, int16_t &gyroX, int16_t &gyroY, int16_t &gyroZ);

    TwoWire *wire_ = nullptr;
    uint8_t address_ = 0x68;

    float zeroX_ = 0.0f;
    float zeroY_ = 0.0f;
    float zeroZ_ = 0.0f;

    float x_ = 0.0f;
    float y_ = 0.0f;
    float z_ = 0.0f;

    float gyroZZeroDegPerSec_ = 0.0f;
    float gyroZDegPerSec_ = 0.0f;
    float yawRad_ = 0.0f;
    uint32_t lastUpdateMs_ = 0;
};
