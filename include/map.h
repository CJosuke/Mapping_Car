#pragma once

#include <Arduino.h>
#include <FS.h>

namespace robot_map
{
    struct ImuPose
    {
        float x;
        float y;
        float z;
        float headingRad;
    };

    struct MapPoint
    {
        float worldX;
        float worldY;
        float worldZ;
        float distanceCm;
        int32_t lidarStep;
        float scanAngleRad;
        uint32_t timestampMs;
        bool stopPoint = false;
    };

    class MapBuilder
    {
    public:
        static constexpr size_t kMaxPoints = 768;

        // stepAngleDeg: estimated angular change of lidar sweep motor per step index increment.
        void begin(float stepAngleDeg = 1.8f, bool persistToStorage = true, const char *storagePath = "/map_session");

        // Ingest one fused sample: lidar distance + IMU pose + lidar sweep step index.
        bool addLidarSample(uint16_t lidarDistanceCm, const ImuPose &imuPose, int32_t lidarMotorStep, uint32_t timestampMs = millis(), bool stopPoint = false);

        bool startSession(bool persistToFlash = true);
        bool stopSession();
        bool isSessionActive() const;
        bool isRamOnly() const;

        size_t pointCount() const;
        const MapPoint *points() const;
        bool latestPoint(MapPoint &outPoint) const;
        bool storageReady() const;
        const char *storagePath() const;
        const char *currentSessionPath() const;
        uint32_t currentSessionIndex() const;
        void clear();

    private:
        bool persistPoint(const MapPoint &point);
        void flushWriteBuffer();
        bool initializeStorage();
        uint32_t allocateNextSessionIndex();
        bool createSessionFile(uint32_t sessionIndex);

        MapPoint points_[kMaxPoints]{};
        static constexpr size_t kWriteBufferSize = 2048;
        char writeBuf_[kWriteBufferSize] = {0};
        size_t writeBufLen_ = 0;
        size_t count_ = 0;
        float stepAngleRad_ = 0.0f;
        bool persistToStorage_ = false;
        bool storageReady_ = false;
        bool sessionActive_ = false;
        bool ramOnly_ = false;
        static constexpr size_t kStoragePathMaxLen = 80;
        char storagePath_[kStoragePathMaxLen] = "/map_session";
        char currentSessionPath_[kStoragePathMaxLen] = "";
        uint32_t currentSessionIndex_ = 0;
        File sessionFile_;
        uint16_t pendingFlushCount_ = 0;
    };
} // namespace robot_map
