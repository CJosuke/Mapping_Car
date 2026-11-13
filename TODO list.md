# TODO List

## Current feature: joystick motion controller

- [x] Create joystick angle-to-motor power functions for 0-360 degree motion targeting
  - Angle convention: 90 = forward, 0 = right, 180 = backward, 270 = left
  - Convert the joystick direction into left and right wheel power adjustments
  - Include a deadzone and speed scaling layer

- [x] Add a controller ESP32 project under a dedicated controller folder with its own PlatformIO build
  - Create the controller firmware structure separately from the robot firmware
  - Keep the controller code isolated from the main car project for easier testing

- [ ] Build the OLED + joystick controller main menu
  - Motion
  - Sounds
  - Speed
  - Map
  - Help

- [ ] Implement the motion menu using the new angle-based drive functions
  - Use the joystick angle to choose direction
  - Use the joystick distance/strength to choose movement power
  - Confirm the car can drive smoothly in all directions

- [ ] Implement the sounds menu
  - Show the available sound list
  - Trigger the selected sound on the robot or controller output

- [ ] Implement the speed menu
  - Allow speed selection and apply it to the motion commands

- [ ] Implement the help screen
  - Show basic controller instructions and menu behavior

- [ ] Add a placeholder map display for the map option
  - For now, show the real-time map data stream or a basic placeholder view
  - Full map logic will be handled later in a separate branch

- [ ] Validate the joystick controller on hardware
  - Test direction accuracy across the 0-360 degree range
  - Verify wall and obstacle behavior during motion tests
  - Confirm OLED and joystick input feel stable during operation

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

> Add any future work requests to this file as needed.
