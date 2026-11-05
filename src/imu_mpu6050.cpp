#include "imu_mpu6050.h"

namespace
{
    constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;
    constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;
    constexpr float ACCEL_SCALE_LSB_PER_G = 16384.0f;
    constexpr float GYRO_SCALE_LSB_PER_DPS = 131.0f;
    constexpr float kDegToRad = 0.01745329251994329577f;
} // namespace

bool ImuMpu6050::begin(TwoWire &wire, uint8_t i2cAddress)
{
    wire_ = &wire;
    address_ = i2cAddress;

    wire_->beginTransmission(address_);
    wire_->write(REG_PWR_MGMT_1);
    wire_->write(0x00);
    if (wire_->endTransmission(true) != 0)
    {
        return false;
    }

    delay(50);
    return update();
}

bool ImuMpu6050::setInitialZero(uint16_t samples)
{
    if (wire_ == nullptr || samples == 0)
    {
        return false;
    }

    int32_t sumX = 0;
    int32_t sumY = 0;
    int32_t sumZ = 0;
    int32_t sumGyroZ = 0;

    for (uint16_t i = 0; i < samples; ++i)
    {
        int16_t rawX = 0;
        int16_t rawY = 0;
        int16_t rawZ = 0;
        int16_t gyroX = 0;
        int16_t gyroY = 0;
        int16_t gyroZ = 0;
        if (!readAccelGyroRaw(rawX, rawY, rawZ, gyroX, gyroY, gyroZ))
        {
            return false;
        }

        sumX += rawX;
        sumY += rawY;
        sumZ += rawZ;
        sumGyroZ += gyroZ;
        delay(2);
    }

    zeroX_ = (static_cast<float>(sumX) / samples) / ACCEL_SCALE_LSB_PER_G;
    zeroY_ = (static_cast<float>(sumY) / samples) / ACCEL_SCALE_LSB_PER_G;
    zeroZ_ = (static_cast<float>(sumZ) / samples) / ACCEL_SCALE_LSB_PER_G;
    gyroZZeroDegPerSec_ = (static_cast<float>(sumGyroZ) / samples) / GYRO_SCALE_LSB_PER_DPS;
    yawRad_ = 0.0f;
    lastUpdateMs_ = 0;

    return true;
}

bool ImuMpu6050::update()
{
    int16_t rawX = 0;
    int16_t rawY = 0;
    int16_t rawZ = 0;
    int16_t gyroX = 0;
    int16_t gyroY = 0;
    int16_t gyroZ = 0;

    if (!readAccelGyroRaw(rawX, rawY, rawZ, gyroX, gyroY, gyroZ))
    {
        return false;
    }

    const float xG = static_cast<float>(rawX) / ACCEL_SCALE_LSB_PER_G;
    const float yG = static_cast<float>(rawY) / ACCEL_SCALE_LSB_PER_G;
    const float zG = static_cast<float>(rawZ) / ACCEL_SCALE_LSB_PER_G;

    x_ = xG - zeroX_;
    y_ = yG - zeroY_;
    z_ = zG - zeroZ_;

    const float gyroZDegPerSecRaw = static_cast<float>(gyroZ) / GYRO_SCALE_LSB_PER_DPS;
    gyroZDegPerSec_ = gyroZDegPerSecRaw - gyroZZeroDegPerSec_;

    const uint32_t nowMs = millis();
    if (lastUpdateMs_ != 0)
    {
        const float dt = static_cast<float>(nowMs - lastUpdateMs_) / 1000.0f;
        yawRad_ += (gyroZDegPerSec_ * kDegToRad) * dt;
    }
    lastUpdateMs_ = nowMs;

    return true;
}

float ImuMpu6050::getX() const
{
    return x_;
}

float ImuMpu6050::getY() const
{
    return y_;
}

float ImuMpu6050::getZ() const
{
    return z_;
}

float ImuMpu6050::getYawRad() const
{
    return yawRad_;
}

float ImuMpu6050::getGyroZDegPerSec() const
{
    return gyroZDegPerSec_;
}

void ImuMpu6050::zeroYaw()
{
    yawRad_ = 0.0f;
    lastUpdateMs_ = millis();
}

ImuAxes ImuMpu6050::getAxes() const
{
    return {x_, y_, z_};
}

bool ImuMpu6050::readAccelGyroRaw(int16_t &accelX, int16_t &accelY, int16_t &accelZ, int16_t &gyroX, int16_t &gyroY, int16_t &gyroZ)
{
    if (wire_ == nullptr)
    {
        return false;
    }

    wire_->beginTransmission(address_);
    wire_->write(REG_ACCEL_XOUT_H);
    if (wire_->endTransmission(false) != 0)
    {
        return false;
    }

    constexpr uint8_t bytesToRead = 14;
    const uint8_t bytesRead = wire_->requestFrom(address_, bytesToRead, true);
    if (bytesRead != bytesToRead)
    {
        return false;
    }

    accelX = (static_cast<int16_t>(wire_->read()) << 8) | wire_->read();
    accelY = (static_cast<int16_t>(wire_->read()) << 8) | wire_->read();
    accelZ = (static_cast<int16_t>(wire_->read()) << 8) | wire_->read();

    wire_->read();
    wire_->read();

    gyroX = (static_cast<int16_t>(wire_->read()) << 8) | wire_->read();
    gyroY = (static_cast<int16_t>(wire_->read()) << 8) | wire_->read();
    gyroZ = (static_cast<int16_t>(wire_->read()) << 8) | wire_->read();
    return true;
}
