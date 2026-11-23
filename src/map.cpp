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

    bool MapBuilder::startSession(bool persistToFlash)
    {
        if (sessionActive_)
        {
            return true;
        }

        // Flash is only used when requested, available, and not nearly full. A full SPIFFS
        // partition makes writes and file close very slow or fail; in that case the session
        // runs from RAM only (the last kMaxPoints samples, which is what the dump sends).
        constexpr size_t kMinFreeFlashBytes = 150000U;
        ramOnly_ = !persistToFlash || !persistToStorage_;
        if (!ramOnly_)
        {
            if (!storageReady_ && !initializeStorage())
            {
                ramOnly_ = true;
            }
            else if ((SPIFFS.totalBytes() - SPIFFS.usedBytes()) < kMinFreeFlashBytes)
            {
                ramOnly_ = true;
            }
        }

        if (ramOnly_)
        {
            clear();
            pendingFlushCount_ = 0;
            writeBufLen_ = 0;
            currentSessionPath_[0] = '\0';
            currentSessionIndex_ = 0;
            sessionActive_ = true;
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
        writeBufLen_ = 0;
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
            flushWriteBuffer();
            sessionFile_.flush();
            sessionFile_.close();
        }

        pendingFlushCount_ = 0;
        writeBufLen_ = 0;

        sessionActive_ = false;
        return true;
    }

    bool MapBuilder::isSessionActive() const
    {
        return sessionActive_;
    }

    bool MapBuilder::isRamOnly() const
    {
        return ramOnly_;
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
        if (ramOnly_ || !persistToStorage_ || !storageReady_ || !sessionActive_ || currentSessionPath_[0] == '\0')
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

        char line[112];
        const int lineLen = snprintf(line, sizeof(line), "%lu,%ld,%.2f,%.5f,%.4f,%.4f,%.4f,%d\n",
                                     static_cast<unsigned long>(point.timestampMs),
                                     static_cast<long>(point.lidarStep),
                                     static_cast<double>(point.distanceCm),
                                     static_cast<double>(point.scanAngleRad),
                                     static_cast<double>(point.worldX),
                                     static_cast<double>(point.worldY),
                                     static_cast<double>(point.worldZ),
                                     point.stopPoint ? 1 : 0);
        if (lineLen <= 0)
        {
            return false;
        }

        const size_t len = static_cast<size_t>(lineLen) < sizeof(line) ? static_cast<size_t>(lineLen) : sizeof(line) - 1;
        if ((writeBufLen_ + len) > kWriteBufferSize)
        {
            flushWriteBuffer();
        }

        memcpy(writeBuf_ + writeBufLen_, line, len);
        writeBufLen_ += len;
        return true;
    }

    // One large write per ~30 rows instead of ~16 small writes per row; the SPIFFS flush happens
    // only when the session stops, so the main loop (and lidar stepper) is not stalled mid-run.
    void MapBuilder::flushWriteBuffer()
    {
        if (writeBufLen_ == 0)
        {
            return;
        }

        if (sessionFile_)
        {
            sessionFile_.write(reinterpret_cast<const uint8_t *>(writeBuf_), writeBufLen_);
        }
        writeBufLen_ = 0;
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
