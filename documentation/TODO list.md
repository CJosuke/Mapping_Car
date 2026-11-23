# TODO List

## Current feature: joystick motion controller

- [x] Create joystick angle-to-motor power functions for 0-360 degree motion targeting
  - Angle convention: 90 = forward, 0 = right, 180 = backward, 270 = left
  - Convert the joystick direction into left and right wheel power adjustments
  - Include a deadzone and speed scaling layer

- [x] Add a controller ESP32 project under a dedicated controller folder with its own PlatformIO build
  - Create the controller firmware structure separately from the robot firmware
  - Keep the controller code isolated from the main car project for easier testing

- [x] Build the OLED + joystick controller main menu
  - Motion
  - Sounds
  - Map
  - Help

- [x] Implement the motion menu using the new angle-based drive functions
  - Use the joystick angle to choose direction
  - Use joystick distance/strength as the speed control
  - Full stick deflection should produce the fastest drive, near-center should be slowest
  - Confirm the car can drive smoothly in all directions

- [x] Implement the sounds menu
  - Show the available sound list
  - Trigger the selected sound on the robot or controller output

- [x] Implement the help screen
  - Show basic controller instructions and menu behavior

- [x] Add a placeholder map display for the map option
  - For now, show the real-time map data stream or a basic placeholder view
  - Full map logic will be handled later in a separate branch

- [ ] Validate the joystick controller on hardware
  - Test direction accuracy across the 0-360 degree range
  - Verify wall and obstacle behavior during motion tests
  - Confirm OLED and joystick input feel stable during operation

## Autonomous driving roadmap

- [ ] Implement autonomous driving
  - Add a driving mode that follows a high-level route or waypoint objective without direct joystick input
  - Validate low-level motor control and heading correction during autonomous motion
  - Confirm stop, turn, and obstacle avoidance behaviors in real hardware tests

- [ ] Implement autonomous mapping
  - Add a mapping mode that drives the robot while collecting lidar and IMU data automatically
  - Generate map updates in real time from the robot pose and sensor readings
  - Confirm obstacle and trajectory data are stable enough for repeatable mapping runs

- [ ] Implement combined autonomous driving + autonomous mapping
  - Connect autonomous navigation and mapping into a single mode
  - Let the robot move strategically while continuously updating the environment map
  - Validate the combined behavior on hardware and compare the resulting map quality to manual runs

## Current hardware test tasks

- [ ] Test movement via hardware
  - Verify forward, backward, left turn, right turn, and stop behavior
  - Check wheel response, traction, and motor direction
  - Confirm the robot moves as expected under real hardware conditions

- [ ] Test locomotion detection logic via hardware
  - Validate that movement detection matches actual robot motion
  - Check for false positives or missed motion during turning and stopping
  - Confirm locomotion state updates correctly during real operation

- [ ] Test lidar usage via hardware
  - Verify TF-Luna distance readings are stable and accurate
  - Confirm lidar scanning behavior while the robot is moving
  - Check that readings are usable for mapping and obstacle detection

- [ ] Test sounds via hardware
  - Verify speaker outputs for happy, mad, thinking, and curious states
  - Confirm sound triggers fire at the correct times
  - Check audio volume and clarity on the actual robot hardware

- [ ] Pair controller to robot over Bluetooth
  - We were not able to complete pairing in the current setup
  - Controller-to-robot connection needs a dedicated follow-up fix before full end-to-end testing

> Add any future work requests to this file as needed.
