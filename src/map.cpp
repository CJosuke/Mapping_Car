#include "map.h"

#include <SPIFFS.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace robot_map
{
    namespace
    {
        constexpr float kDegToRad = 0.01745329251994329577f;
        constexpr char kIndexFile[] = "/map_sessions.idx";
    }

    void MapBuilder::begin(float stepAngleDeg, bool persistToStorage, const char *storagePath)
    {
        stepAngleRad_ = stepAngleDeg * kDegToRad;

        persistToStorage_ = persistToStorage;
        storageReady_ = false;

        if (storagePath != nullptr && storagePath[0] != '\0')
        {
            strncpy(storagePath_, storagePath, kStoragePathMaxLen - 1);
            storagePath_[kStoragePathMaxLen - 1] = '\0';

            constexpr size_t maxPrefixLen = kStoragePathMaxLen - 20;
            if (strlen(storagePath_) > maxPrefixLen)
            {
                storagePath_[maxPrefixLen] = '\0';
            }
        }

        if (!persistToStorage_)
        {
            return;
        }

        initializeStorage();
    }

    bool MapBuilder::addLidarSample(uint16_t lidarDistanceCm, const ImuPose &imuPose, int32_t lidarMotorStep, uint32_t timestampMs, bool stopPoint)
    {
        if (lidarDistanceCm == 0)
        {
            return false;
        }

        const float distance = static_cast<float>(lidarDistanceCm) / 100.0f;
        const float scanAngle = imuPose.headingRad;
        const float worldAngle = imuPose.headingRad;

        MapPoint point;
        point.worldX = imuPose.x + (distance * cosf(worldAngle));
        point.worldY = imuPose.y + (distance * sinf(worldAngle));
        point.worldZ = imuPose.z;
        point.distanceCm = static_cast<float>(lidarDistanceCm);
        point.lidarStep = lidarMotorStep;
        point.scanAngleRad = scanAngle;
        point.timestampMs = timestampMs;
        point.stopPoint = stopPoint;

        if (count_ < kMaxPoints)
        {
            points_[count_] = point;
            ++count_;
        }
        else
        {
            for (size_t i = 1; i < kMaxPoints; ++i)
            {
                points_[i - 1] = points_[i];
            }
            points_[kMaxPoints - 1] = point;
        }

        if (sessionActive_)
        {
            persistPoint(point);
        }
        return true;
    }

    bool MapBuilder::startSession()
    {
        if (!persistToStorage_)
        {
            return false;
        }

        if (!storageReady_ && !initializeStorage())
        {
            return false;
        }

        if (sessionActive_)
        {
            return true;
        }

        clear();
        const uint32_t nextIndex = allocateNextSessionIndex();
        if (nextIndex == 0)
        {
            return false;
        }

        if (!createSessionFile(nextIndex))
        {
            return false;
        }

        sessionFile_ = SPIFFS.open(currentSessionPath_, FILE_APPEND);
        if (!sessionFile_)
        {
            currentSessionPath_[0] = '\0';
            storageReady_ = false;
            return false;
        }

        currentSessionIndex_ = nextIndex;
        pendingFlushCount_ = 0;
        sessionActive_ = true;
        return true;
    }

    bool MapBuilder::stopSession()
    {
        if (!sessionActive_)
        {
            return true;
        }

        if (sessionFile_)
        {
            sessionFile_.flush();
            sessionFile_.close();
        }

        pendingFlushCount_ = 0;

        sessionActive_ = false;
        return true;
    }

    bool MapBuilder::isSessionActive() const
    {
        return sessionActive_;
    }

    size_t MapBuilder::pointCount() const
    {
        return count_;
    }

    const MapPoint *MapBuilder::points() const
    {
        return points_;
    }

    bool MapBuilder::latestPoint(MapPoint &outPoint) const
    {
        if (count_ == 0)
        {
            return false;
        }

        outPoint = points_[count_ - 1];
        return true;
    }

    bool MapBuilder::storageReady() const
    {
        return storageReady_;
    }

    const char *MapBuilder::storagePath() const
    {
        return storagePath_;
    }

    const char *MapBuilder::currentSessionPath() const
    {
        return currentSessionPath_;
    }

    uint32_t MapBuilder::currentSessionIndex() const
    {
        return currentSessionIndex_;
    }

    void MapBuilder::clear()
    {
        count_ = 0;
    }

    bool MapBuilder::persistPoint(const MapPoint &point)
    {
        if (!persistToStorage_ || !storageReady_ || !sessionActive_ || currentSessionPath_[0] == '\0')
        {
            return false;
        }

        if (!sessionFile_)
        {
            sessionFile_ = SPIFFS.open(currentSessionPath_, FILE_APPEND);
        }

        if (!sessionFile_)
        {
            storageReady_ = false;
            return false;
        }

        sessionFile_.print(point.timestampMs);
        sessionFile_.print(',');
        sessionFile_.print(point.lidarStep);
        sessionFile_.print(',');
        sessionFile_.print(point.distanceCm, 2);
        sessionFile_.print(',');
        sessionFile_.print(point.scanAngleRad, 5);
        sessionFile_.print(',');
        sessionFile_.print(point.worldX, 4);
        sessionFile_.print(',');
        sessionFile_.print(point.worldY, 4);
        sessionFile_.print(',');
        sessionFile_.print(point.worldZ, 4);
        sessionFile_.print(',');
        sessionFile_.println(point.stopPoint ? 1 : 0);

        ++pendingFlushCount_;
        if (pendingFlushCount_ >= 16)
        {
            sessionFile_.flush();
            pendingFlushCount_ = 0;
        }

        return true;
    }

    bool MapBuilder::initializeStorage()
    {
        if (!SPIFFS.begin(true))
        {
            storageReady_ = false;
            persistToStorage_ = false;
            return false;
        }

        storageReady_ = true;
        return true;
    }

    uint32_t MapBuilder::allocateNextSessionIndex()
    {
        uint32_t currentIndex = 0;

        if (SPIFFS.exists(kIndexFile))
        {
            File in = SPIFFS.open(kIndexFile, FILE_READ);
            if (in)
            {
                String indexText = in.readStringUntil('\n');
                in.close();
                indexText.trim();
                if (indexText.length() > 0)
                {
                    currentIndex = static_cast<uint32_t>(indexText.toInt());
                }
            }
        }

        const uint32_t nextIndex = currentIndex + 1;

        File out = SPIFFS.open(kIndexFile, FILE_WRITE);
        if (!out)
        {
            storageReady_ = false;
            return 0;
        }
        out.println(nextIndex);
        out.close();

        return nextIndex;
    }

    bool MapBuilder::createSessionFile(uint32_t sessionIndex)
    {
        constexpr int maxPrefixLen = static_cast<int>(kStoragePathMaxLen - 20);
        snprintf(currentSessionPath_, kStoragePathMaxLen, "%.*s_%04lu.csv", maxPrefixLen, storagePath_, static_cast<unsigned long>(sessionIndex));

        File file = SPIFFS.open(currentSessionPath_, FILE_WRITE);
        if (!file)
        {
            currentSessionPath_[0] = '\0';
            storageReady_ = false;
            return false;
        }

        file.println("timestamp_ms,lidar_step,distance_cm,scan_angle_rad,world_x,world_y,world_z");
        file.close();
        return true;
    }
} // namespace robot_map
