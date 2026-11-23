# Autonomous driving

This folder contains the first autonomous-driving milestone for the robot.

## Purpose

The logic here is meant to be called from the main loop in the robot firmware so the robot can:

- start at a known origin
- drive toward a target distance from the starting point
- stop when it reaches that distance
- detect obstacles ahead using the forward-facing lidar
- rotate to find a clear path
- continue driving until the true distance-from-origin goal is reached

## Main controller

The main entry point is `SelfDrivingController` in `autonomous_driving.h`.

## Example usage

```cpp
#include "autonomous_driving/autonomous_driving.h"

autonomous_driving::SelfDrivingController driver;

void setup() {
    driver.begin(0.0f, 0.0f, 0.0f);
    driver.setGoal(1.0f, 30.0f, 180.0f, 120.0f);
}

void loop() {
    const float frontCm = lidar.getDistanceCm();
    const float leftCm = 80.0f;
    const float rightCm = 80.0f;

    driver.update(0.02f, frontCm, leftCm, rightCm);
    movement::moveDifferential(driver.leftPower(), driver.rightPower());
}
```

The key rule is that the robot stops based on distance from the starting point, not just total wheel travel.
