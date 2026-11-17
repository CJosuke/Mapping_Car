#pragma once

#include <Arduino.h>

namespace autonomous_driving
{
    enum class DriveState : uint8_t
    {
        IDLE,
        PRE_SCAN,
        DRIVING,
        ROTATING_TO_CLEAR,
        GOAL_REACHED,
        STOPPED
    };

    struct AutonomousGoal
    {
        float targetDistanceMeters = 1.0f;
        float safeClearanceCm = 30.0f;
        float drivePower = 180.0f;
        float rotationPower = 120.0f;
        float maxRotationMs = 4000.0f;
    };

    struct ObstacleMemory
    {
        static constexpr uint8_t GRID_SIZE = 18;
        static constexpr float GRID_CELL_SIZE_M = 0.25f;

        bool blocked[GRID_SIZE][GRID_SIZE] = {{false}};
        bool visited[GRID_SIZE][GRID_SIZE] = {{false}};

        void clear();
        void clearVisited();
        bool containsCell(int xIndex, int yIndex) const;
        void setBlockedCell(int xIndex, int yIndex);
        bool isBlockedCell(int xIndex, int yIndex) const;
        void setVisitedCell(int xIndex, int yIndex);
        bool isVisitedCell(int xIndex, int yIndex) const;
        int gridIndexFor(float valueMeters) const;
    };

    class SelfDrivingController
    {
    public:
        SelfDrivingController();

        void begin(float startX, float startY, float startYawRad);
        void setGoal(float targetDistanceMeters,
                     float safeClearanceCm = 30.0f,
                     float drivePower = 180.0f,
                     float rotationPower = 120.0f,
                     float maxRotationMs = 4000.0f);

        void reset();
        void updatePose(float x, float y, float yawRad);
        void rememberObstacle(float worldX, float worldY);
        void rememberVisitedPosition(float worldX, float worldY);
        bool knowsBlockedPath(float worldX, float worldY) const;
        bool isVisitedArea(float worldX, float worldY) const;

        void update(float dtSeconds,
                    float frontDistanceCm,
                    float leftDistanceCm,
                    float rightDistanceCm,
                    uint32_t nowMs = millis());

        bool isActive() const;
        bool reachedGoal() const;
        float distanceFromStartMeters() const;
        float remainingDistanceMeters() const;
        float targetDistanceMeters() const;

        int16_t leftPower() const;
        int16_t rightPower() const;
        DriveState state() const;

        static float distanceBetween(float x1, float y1, float x2, float y2);

    private:
        void setDriveCommand(int16_t leftPower, int16_t rightPower);
        void rememberDetectedObstacles(float frontDistanceCm,
                                       float leftDistanceCm,
                                       float rightDistanceCm);
        float preferredTurnDirection(float frontDistanceCm,
                                     float leftDistanceCm,
                                     float rightDistanceCm) const;
        bool hasKnownClearSide(float worldAngleRad, float clearanceCm) const;
        bool hasUnvisitedClearSide(float worldAngleRad, float clearanceCm) const;
        void executeDrivingState(float frontDistanceCm,
                                 float leftDistanceCm,
                                 float rightDistanceCm,
                                 uint32_t nowMs);
        void executeRotateToClearState(float leftDistanceCm,
                                       float rightDistanceCm,
                                       uint32_t nowMs);

        DriveState state_ = DriveState::IDLE;
        AutonomousGoal goal_{};
        ObstacleMemory map_{};

        float startX_ = 0.0f;
        float startY_ = 0.0f;
        float currentX_ = 0.0f;
        float currentY_ = 0.0f;
        float currentYawRad_ = 0.0f;

        float rotationDirection_ = 1.0f;
        uint32_t rotationStartMs_ = 0;
        bool goalActive_ = false;
        bool goalReached_ = false;

        int16_t leftPower_ = 0;
        int16_t rightPower_ = 0;
    };
} // namespace autonomous_driving
