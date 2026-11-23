#include "autonomous_driving/autonomous_driving.h"

#include <math.h>

namespace autonomous_driving
{
    namespace
    {
        float clamp01(float value)
        {
            if (value < 0.0f)
            {
                return 0.0f;
            }
            if (value > 1.0f)
            {
                return 1.0f;
            }
            return value;
        }

        int16_t clampPower(float power)
        {
            if (power < -255.0f)
            {
                return -255;
            }
            if (power > 255.0f)
            {
                return 255;
            }
            return static_cast<int16_t>(power);
        }

        bool isClear(float sensorDistanceCm, float clearanceCm)
        {
            return sensorDistanceCm > clearanceCm;
        }

        int wrapMapIndex(int index)
        {
            if (index < 0)
            {
                return 0;
            }
            if (index >= static_cast<int>(ObstacleMemory::GRID_SIZE))
            {
                return static_cast<int>(ObstacleMemory::GRID_SIZE) - 1;
            }
            return index;
        }
    } // namespace

    void ObstacleMemory::clear()
    {
        for (uint8_t y = 0; y < GRID_SIZE; ++y)
        {
            for (uint8_t x = 0; x < GRID_SIZE; ++x)
            {
                blocked[x][y] = false;
                visited[x][y] = false;
            }
        }
    }

    void ObstacleMemory::clearVisited()
    {
        for (uint8_t y = 0; y < GRID_SIZE; ++y)
        {
            for (uint8_t x = 0; x < GRID_SIZE; ++x)
            {
                visited[x][y] = false;
            }
        }
    }

    bool ObstacleMemory::containsCell(int xIndex, int yIndex) const
    {
        return xIndex >= 0 && xIndex < static_cast<int>(GRID_SIZE) &&
               yIndex >= 0 && yIndex < static_cast<int>(GRID_SIZE);
    }

    void ObstacleMemory::setBlockedCell(int xIndex, int yIndex)
    {
        if (!containsCell(xIndex, yIndex))
        {
            return;
        }
        blocked[xIndex][yIndex] = true;
    }

    bool ObstacleMemory::isBlockedCell(int xIndex, int yIndex) const
    {
        return containsCell(xIndex, yIndex) && blocked[xIndex][yIndex];
    }

    void ObstacleMemory::setVisitedCell(int xIndex, int yIndex)
    {
        if (!containsCell(xIndex, yIndex))
        {
            return;
        }
        visited[xIndex][yIndex] = true;
    }

    bool ObstacleMemory::isVisitedCell(int xIndex, int yIndex) const
    {
        return containsCell(xIndex, yIndex) && visited[xIndex][yIndex];
    }

    int ObstacleMemory::gridIndexFor(float valueMeters) const
    {
        const int raw = static_cast<int>(valueMeters / GRID_CELL_SIZE_M);
        return wrapMapIndex(raw + static_cast<int>(GRID_SIZE / 2));
    }

    SelfDrivingController::SelfDrivingController()
    {
        reset();
    }

    void SelfDrivingController::begin(float startX, float startY, float startYawRad)
    {
        startX_ = startX;
        startY_ = startY;
        currentX_ = startX;
        currentY_ = startY;
        currentYawRad_ = startYawRad;
        goalActive_ = false;
        goalReached_ = false;
        state_ = DriveState::PRE_SCAN;
        map_.clear();
        setDriveCommand(0, 0);
    }

    void SelfDrivingController::setGoal(float targetDistanceMeters,
                                        float safeClearanceCm,
                                        float drivePower,
                                        float rotationPower,
                                        float maxRotationMs)
    {
        goal_.targetDistanceMeters = targetDistanceMeters;
        goal_.safeClearanceCm = safeClearanceCm;
        goal_.drivePower = drivePower;
        goal_.rotationPower = rotationPower;
        goal_.maxRotationMs = maxRotationMs;

        goalActive_ = true;
        goalReached_ = false;
        state_ = DriveState::DRIVING;
        rotationStartMs_ = millis();
        setDriveCommand(0, 0);
    }

    void SelfDrivingController::reset()
    {
        begin(0.0f, 0.0f, 0.0f);
        goal_ = AutonomousGoal{};
        goalActive_ = false;
        goalReached_ = false;
    }

    void SelfDrivingController::updatePose(float x, float y, float yawRad)
    {
        currentX_ = x;
        currentY_ = y;
        currentYawRad_ = yawRad;
        rememberVisitedPosition(x, y);
    }

    void SelfDrivingController::rememberObstacle(float worldX, float worldY)
    {
        const int xIndex = map_.gridIndexFor(worldX - startX_);
        const int yIndex = map_.gridIndexFor(worldY - startY_);
        map_.setBlockedCell(xIndex, yIndex);
    }

    bool SelfDrivingController::knowsBlockedPath(float worldX, float worldY) const
    {
        const int xIndex = map_.gridIndexFor(worldX - startX_);
        const int yIndex = map_.gridIndexFor(worldY - startY_);
        return map_.isBlockedCell(xIndex, yIndex);
    }

    void SelfDrivingController::rememberVisitedPosition(float worldX, float worldY)
    {
        const int xIndex = map_.gridIndexFor(worldX - startX_);
        const int yIndex = map_.gridIndexFor(worldY - startY_);
        map_.setVisitedCell(xIndex, yIndex);
    }

    bool SelfDrivingController::isVisitedArea(float worldX, float worldY) const
    {
        const int xIndex = map_.gridIndexFor(worldX - startX_);
        const int yIndex = map_.gridIndexFor(worldY - startY_);
        return map_.isVisitedCell(xIndex, yIndex);
    }

    void SelfDrivingController::rememberDetectedObstacles(float frontDistanceCm,
                                                          float leftDistanceCm,
                                                          float rightDistanceCm)
    {
        const float frontX = currentX_ + (cosf(currentYawRad_) * (frontDistanceCm / 100.0f));
        const float frontY = currentY_ + (sinf(currentYawRad_) * (frontDistanceCm / 100.0f));

        const float leftHeading = currentYawRad_ + (static_cast<float>(M_PI) / 2.0f);
        const float rightHeading = currentYawRad_ - (static_cast<float>(M_PI) / 2.0f);

        if (frontDistanceCm <= goal_.safeClearanceCm)
        {
            rememberObstacle(frontX, frontY);
        }

        if (leftDistanceCm <= goal_.safeClearanceCm)
        {
            const float leftX = currentX_ + (cosf(leftHeading) * (leftDistanceCm / 100.0f));
            const float leftY = currentY_ + (sinf(leftHeading) * (leftDistanceCm / 100.0f));
            rememberObstacle(leftX, leftY);
        }

        if (rightDistanceCm <= goal_.safeClearanceCm)
        {
            const float rightX = currentX_ + (cosf(rightHeading) * (rightDistanceCm / 100.0f));
            const float rightY = currentY_ + (sinf(rightHeading) * (rightDistanceCm / 100.0f));
            rememberObstacle(rightX, rightY);
        }
    }

    float SelfDrivingController::preferredTurnDirection(float frontDistanceCm,
                                                        float leftDistanceCm,
                                                        float rightDistanceCm) const
    {
        const float leftYaw = currentYawRad_ + (static_cast<float>(M_PI) / 2.0f);
        const float rightYaw = currentYawRad_ - (static_cast<float>(M_PI) / 2.0f);

        const float leftCheckX = currentX_ + (cosf(leftYaw) * (goal_.safeClearanceCm / 100.0f));
        const float leftCheckY = currentY_ + (sinf(leftYaw) * (goal_.safeClearanceCm / 100.0f));
        const float rightCheckX = currentX_ + (cosf(rightYaw) * (goal_.safeClearanceCm / 100.0f));
        const float rightCheckY = currentY_ + (sinf(rightYaw) * (goal_.safeClearanceCm / 100.0f));

        const bool leftClear = hasUnvisitedClearSide(leftYaw, goal_.safeClearanceCm) && leftDistanceCm > goal_.safeClearanceCm;
        const bool rightClear = hasUnvisitedClearSide(rightYaw, goal_.safeClearanceCm) && rightDistanceCm > goal_.safeClearanceCm;

        if (frontDistanceCm <= goal_.safeClearanceCm)
        {
            if (leftClear)
            {
                return 1.0f;
            }
            if (rightClear)
            {
                return -1.0f;
            }
            if (hasUnvisitedClearSide(leftYaw, goal_.safeClearanceCm))
            {
                return 1.0f;
            }
            if (hasUnvisitedClearSide(rightYaw, goal_.safeClearanceCm))
            {
                return -1.0f;
            }
        }

        return (leftDistanceCm >= rightDistanceCm) ? 1.0f : -1.0f;
    }

    bool SelfDrivingController::hasKnownClearSide(float worldAngleRad, float clearanceCm) const
    {
        const float checkX = currentX_ + (cosf(worldAngleRad) * (clearanceCm / 100.0f));
        const float checkY = currentY_ + (sinf(worldAngleRad) * (clearanceCm / 100.0f));
        return !knowsBlockedPath(checkX, checkY);
    }

    bool SelfDrivingController::hasUnvisitedClearSide(float worldAngleRad, float clearanceCm) const
    {
        const float checkX = currentX_ + (cosf(worldAngleRad) * (clearanceCm / 100.0f));
        const float checkY = currentY_ + (sinf(worldAngleRad) * (clearanceCm / 100.0f));
        return !knowsBlockedPath(checkX, checkY) && !isVisitedArea(checkX, checkY);
    }

    void SelfDrivingController::update(float dtSeconds,
                                       float frontDistanceCm,
                                       float leftDistanceCm,
                                       float rightDistanceCm,
                                       uint32_t nowMs)
    {
        (void)dtSeconds;

        rememberDetectedObstacles(frontDistanceCm, leftDistanceCm, rightDistanceCm);

        if (!goalActive_)
        {
            setDriveCommand(0, 0);
            state_ = DriveState::IDLE;
            return;
        }

        if (reachedGoal())
        {
            goalReached_ = true;
            setDriveCommand(0, 0);
            state_ = DriveState::GOAL_REACHED;
            return;
        }

        if (state_ == DriveState::DRIVING)
        {
            executeDrivingState(frontDistanceCm, leftDistanceCm, rightDistanceCm, nowMs);
            return;
        }

        if (state_ == DriveState::ROTATING_TO_CLEAR)
        {
            executeRotateToClearState(leftDistanceCm, rightDistanceCm, nowMs);
            return;
        }

        setDriveCommand(0, 0);
        state_ = DriveState::STOPPED;
    }

    bool SelfDrivingController::isActive() const
    {
        return goalActive_ && !goalReached_;
    }

    bool SelfDrivingController::reachedGoal() const
    {
        return goalActive_ && distanceFromStartMeters() >= goal_.targetDistanceMeters;
    }

    float SelfDrivingController::distanceFromStartMeters() const
    {
        return distanceBetween(currentX_, currentY_, startX_, startY_);
    }

    float SelfDrivingController::remainingDistanceMeters() const
    {
        if (!goalActive_)
        {
            return 0.0f;
        }

        const float remaining = goal_.targetDistanceMeters - distanceFromStartMeters();
        return (remaining > 0.0f) ? remaining : 0.0f;
    }

    float SelfDrivingController::targetDistanceMeters() const
    {
        return goal_.targetDistanceMeters;
    }

    int16_t SelfDrivingController::leftPower() const
    {
        return leftPower_;
    }

    int16_t SelfDrivingController::rightPower() const
    {
        return rightPower_;
    }

    DriveState SelfDrivingController::state() const
    {
        return state_;
    }

    float SelfDrivingController::distanceBetween(float x1, float y1, float x2, float y2)
    {
        const float dx = x1 - x2;
        const float dy = y1 - y2;
        return sqrtf(dx * dx + dy * dy);
    }

    void SelfDrivingController::setDriveCommand(int16_t leftPower, int16_t rightPower)
    {
        leftPower_ = leftPower;
        rightPower_ = rightPower;
    }

    void SelfDrivingController::executeDrivingState(float frontDistanceCm,
                                                    float leftDistanceCm,
                                                    float rightDistanceCm,
                                                    uint32_t nowMs)
    {
        if (frontDistanceCm <= goal_.safeClearanceCm)
        {
            rotationDirection_ = preferredTurnDirection(frontDistanceCm, leftDistanceCm, rightDistanceCm);
            rotationStartMs_ = nowMs;
            state_ = DriveState::ROTATING_TO_CLEAR;
            setDriveCommand(0, 0);
            return;
        }

        const float speedScale = clamp01(remainingDistanceMeters() / goal_.targetDistanceMeters);
        const float drivePower = goal_.drivePower * (0.5f + 0.5f * speedScale);

        setDriveCommand(clampPower(drivePower), clampPower(drivePower));
        state_ = DriveState::DRIVING;
    }

    void SelfDrivingController::executeRotateToClearState(float leftDistanceCm,
                                                          float rightDistanceCm,
                                                          uint32_t nowMs)
    {
        const uint32_t rotationElapsedMs = nowMs - rotationStartMs_;

        if (rotationElapsedMs >= goal_.maxRotationMs)
        {
            setDriveCommand(0, 0);
            state_ = DriveState::STOPPED;
            return;
        }

        const float leftCheck = currentYawRad_ + (static_cast<float>(M_PI) / 2.0f);
        const float rightCheck = currentYawRad_ - (static_cast<float>(M_PI) / 2.0f);
        const bool leftClear = hasKnownClearSide(leftCheck, goal_.safeClearanceCm) && leftDistanceCm > goal_.safeClearanceCm;
        const bool rightClear = hasKnownClearSide(rightCheck, goal_.safeClearanceCm) && rightDistanceCm > goal_.safeClearanceCm;

        if (rotationDirection_ > 0.0f && leftClear)
        {
            state_ = DriveState::DRIVING;
            setDriveCommand(clampPower(goal_.drivePower), clampPower(goal_.drivePower));
            return;
        }

        if (rotationDirection_ < 0.0f && rightClear)
        {
            state_ = DriveState::DRIVING;
            setDriveCommand(clampPower(goal_.drivePower), clampPower(goal_.drivePower));
            return;
        }

        const int16_t turnPower = clampPower(goal_.rotationPower);
        if (rotationDirection_ > 0.0f)
        {
            setDriveCommand(turnPower, -turnPower);
        }
        else
        {
            setDriveCommand(-turnPower, turnPower);
        }

        state_ = DriveState::ROTATING_TO_CLEAR;
    }
} // namespace autonomous_driving
