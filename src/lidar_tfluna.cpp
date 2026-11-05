#include "lidar_tfluna.h"

bool TfLunaLidar::begin(HardwareSerial &serial, int8_t rxPin, int8_t txPin, uint32_t baud)
{
    serial_ = &serial;
    serial_->begin(baud, SERIAL_8N1, rxPin, txPin);
    return true;
}

bool TfLunaLidar::update()
{
    if (serial_ == nullptr)
    {
        return false;
    }

    while (serial_->available() >= 9)
    {
        if (serial_->peek() != 0x59)
        {
            serial_->read();
            continue;
        }

        uint8_t frame[9];
        const size_t bytes = serial_->readBytes(frame, sizeof(frame));
        if (bytes != sizeof(frame))
        {
            return false;
        }

        if (frame[0] != 0x59 || frame[1] != 0x59)
        {
            continue;
        }

        uint16_t checksum = 0;
        for (uint8_t i = 0; i < 8; ++i)
        {
            checksum += frame[i];
        }

        if ((checksum & 0xFF) != frame[8])
        {
            continue;
        }

        distanceCm_ = static_cast<uint16_t>(frame[2] | (frame[3] << 8));
        strength_ = static_cast<uint16_t>(frame[4] | (frame[5] << 8));

        const uint16_t tempRaw = static_cast<uint16_t>(frame[6] | (frame[7] << 8));
        temperatureC_ = (static_cast<float>(tempRaw) / 8.0f) - 256.0f;
        return true;
    }

    return false;
}

uint16_t TfLunaLidar::getDistanceCm() const
{
    return distanceCm_;
}

uint16_t TfLunaLidar::getSignalStrength() const
{
    return strength_;
}

float TfLunaLidar::getTemperatureC() const
{
    return temperatureC_;
}
