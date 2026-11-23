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

## Controller UI redesign (AMOS RM)

Goal: turn the controller into a general launcher so features beyond MAPril control can be added later.
Screen is the 320x240 ST7789 in landscape. Settle the open decisions below first, then build in order.

- [x] Settle the open UI decisions (the bracketed defaults were used; change on request)
  - Intro text layout: two lines AMOS / RM, or one line AMOS RM [two lines]
  - Joystick navigation of the 3x2 grid [left/right/up/down move a highlight, button press opens]
  - Look of the 5 unused squares [dim outlined empty squares]
  - Content of the MAPril control square [text label, optional simple drawn icon]
  - How to get back to the square menu from MAPril control [a Back row at the top level of the MAPril menu, or long-press the button]
  - Colour style [keep black background with cyan accent]

- [x] Replace the intro screen
  - Keep the 1.5 s duration, change the text from "MAPril / controller" to "AMOS RM"
  - Keep the joystick calibration right after the intro (it already runs on the first loop pass)

- [x] Add a top-level square menu screen
  - Grid of 3 columns x 2 rows = 6 squares
  - Layout for 320x240: 28 px header (title and robot link status), squares about 96x96 px, 8 px horizontal gaps, about 6 px vertical gaps
  - Only the first square is active for now: "MAPril control"; the other five are placeholders
  - Draw a clear highlight on the selected square and skip or ignore empty squares when navigating
  - Redraw only the squares that changed to avoid full-screen flicker over SPI

- [x] Wire the MAPril control square to the existing menu
  - Implemented: a "Back" row at the bottom of the MAPril menu returns to the square menu
  - Selecting the square opens the current Motion / Sounds / Map / Help menu with no change to its logic
  - Add the agreed way back to the square menu
  - Make sure motion mode is stopped (stop command sent) when leaving MAPril control

- [x] Structure the code for future features
  - Implemented: screen enum (Home, MaprilControl), a tile table of 6 slots, and shared drawing helpers; a new feature is a table entry plus a case in openHomeTile()
  - Add a screen-state enum (intro, square menu, MAPril control) instead of the current implicit flags
  - Add a small feature table (name, colour, enter handler) so a new square is one entry
  - Keep drawing helpers (drawRow, drawCentered) shared between screens

- [ ] Validate the UI on hardware
  - Intro, calibration, square menu, entering and leaving MAPril control
  - Joystick navigation feels stable with no ghost moves or double presses

## Controller to robot link

- [ ] Motor-caused BLE disconnects (motors confirmed as the trigger: any motor power drops the link)
  - Done in software: motor soft-start (PWM climbs gradually instead of stepping), lower max drive power from the controller, BLE disconnect reason logging on both ends
  - Still to do in hardware: 0.1 uF ceramic capacitor across each motor's terminals, bulk capacitor (470-1000 uF) on the motor supply and near the ESP32, or give the ESP32 its own regulator or battery with a common ground
  - Note: low PWM duty on a stalled motor still draws stall current in pulses, so low power does not mean low electrical noise
  - Check the disconnect reason in the logs: 0x08 means the link was lost (noise or reset), 0x16 means the robot's own software ended it

- [x] Fix lidar sweep when turned on from the controller (done in software, still needs a hardware check)
  - Fixed: the robot's manual sweep now alternates direction using the remembered direction (shared with the autonomous scan), and announces when a sweep finishes so the controller's Stepper ON/OFF toggle resets itself
  - Problem was: turning the lidar on from the controller did one 360 degree pass in the same direction every time
  - Wanted: act like the terminal controls: sweep 360 degrees and remember which way it turned last, then sweep the opposite way next time
  - Re-test from both the controller and the terminal on the robot

- [x] Fix command framing on the robot (can cause disconnects with the new drive command) (done in software, still needs a hardware check)
  - Fixed: partial # / ! / @ lines are now buffered until their newline arrives and dropped after 0.5 s if it never does
  - Problem: a drive line like #120,-240 or a sound line like !happy1 can arrive in pieces; the leftover characters are then read as single-letter commands, and 0 means disconnect Bluetooth
  - Fix: keep the partly received line in a buffer between loop passes and process it only when the newline arrives

- [x] Add autonomous mode to the controller (inside the MAPril control menu) (done in software, still needs a hardware check)
  - Implemented: an "Autonomous" row under Motion (row height now 32 px for six rows), a setup screen with the distance picker (1 to 10 m), Start session and Exit rows, and a running screen showing target, elapsed time, the robot's current action and a Stop row
  - Implemented: the robot accepts "@auto,<metres>" and "@auto,stop", sends AUTO_DRIVE_GOAL_REACHED or AUTO_DRIVE_STOPPED before the map dump so the controller returns to the setup screen straight away
  - Not implemented: the elapsed-distance readout (the robot does not report distance travelled yet)
  - Original steps kept below for the hardware validation
  - Add an "Autonomous" row directly under "Motion" (the menu becomes Motion, Autonomous, Sounds, Map, Help, Back, so shrink the row height from 38 px to about 32 px so six rows still fit)
  - Selecting it opens a distance screen: choose the distance in metres from 1 to 10 (joystick changes the value, show it large)
  - On that screen add "Start session" and "Exit" rows (Exit goes back to the MAPril menu)
  - Start sends the autonomous start command with the chosen distance; the robot currently always uses its 5 m default with the G toggle, so add a command that carries the distance (for example "@auto,<metres>") and check the 60 s per metre timeout uses it
  - While running show a running screen with a Stop row (sends the stop; the robot then dumps the map over BLE)
  - Keep the robot link status visible, and block Start when the robot is not connected
  - Validate on hardware: start, stop, timeout, and the map dump arriving after the run

> Add any future work requests to this file as needed.
