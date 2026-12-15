from pathlib import Path
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN
from pptx.enum.shapes import MSO_SHAPE

OUT = Path(__file__).resolve().parent
PPT_PATH = OUT / "MAPril_Project_Demo.pptx"
MD_PATH = OUT / "MAPril_Project_Demo.md"

MD = r'''# MAPril — Project Demo

## 1. Introduction

**MAPril** is an ESP32-based autonomous mapping robot and handheld controller platform.

The project combines:

- Differential-drive robot movement
- A lidar scanning platform
- TF-Luna distance sensing
- MPU6050 IMU sensing
- BLE communication
- A custom ST7789 touchscreen-style controller interface
- Host-side logging and map visualization
- Autonomous navigation experiments

---

## 2. Planning

### Project goals

1. Build a mobile sensing robot from practical hardware and modular firmware.
2. Allow control manually and through autonomous commands.
3. Record lidar, heading, and position data during mapping sessions.
4. Separate the robot and handheld controller for independent operation.
5. Build a usable UI for motion, map, sound, settings, and future apps.

### Current component diagram

```mermaid
flowchart LR
    classDef power fill:#f4a261,stroke:#264653,color:#111;
    classDef robot fill:#264653,stroke:#264653,color:#fff;
    classDef sensor fill:#2a9d8f,stroke:#264653,color:#fff;
    classDef control fill:#457b9d,stroke:#264653,color:#fff;
    classDef host fill:#8d99ae,stroke:#264653,color:#fff;

    Battery[Battery / Motor Supply]:::power --> Bridge[Motor H-Bridge]:::power
    Bridge --> Right[Right Motor]:::robot
    Bridge --> Left[Left Motor]:::robot

    ESP[Robot ESP32]:::robot --> Bridge
    ESP --> Speaker[Speaker]:::robot

    MPU[MPU6050 IMU]:::sensor -->|I2C: SDA 21, SCL 22| ESP
    Luna[TF-Luna Lidar]:::sensor -->|UART: 16 RX / 17 TX| ESP
    Stepper[4-Phase Lidar Stepper]:::sensor -->|18, 19, 23, 4| ESP

    ESP <-->|BLE UART: MAPril_Robot| Laptop[macOS + BLE Logger]:::host
    ESP <-->|BLE UART| Controller[AMOS RM Controller ESP32]:::control

    Controller --> Joy[Joystick]:::control
    Controller --> Display[ST7789 320x240]:::control
    Controller --> Cimu[Controller IMU]:::sensor

    Laptop --> CSV[CSV Map Capture]:::host
    Laptop --> Plot[Map Visualization]:::host
```

### Wiring summary

| Subsystem | GPIO connections |
|---|---|
| Right wheel | IN1 26, IN2 27 |
| Left wheel | IN1 32, IN2 14 |
| Speaker | 25 |
| Robot IMU | SDA 21, SCL 22 |
| TF-Luna | RX 16, TX 17 |
| Scan stepper | 18, 19, 23, 4 |
| Controller joystick | X 34, Y 35, button 27 |
| Controller display | CS 5, DC 21, RST 22, BL 4 |
| Controller IMU | SDA 26, SCL 25 |

The motor supply is separated from the ESP32 logic supply, with a common ground. Motor-decoupling capacitors and a bulk supply capacitor are identified as hardware fixes, not software features.

---

## 3. Process

### Development stages

1. **Basic PlatformIO firmware**
   - ESP32 build environment
   - GPIO and motor control foundations

2. **Hardware modules**
   - Differential wheel movement
   - MPU6050 pose/heading support
   - TF-Luna UART distance sampling
   - 4-phase lidar scanning stepper

3. **Mapping pipeline**
   - Session state and stop-point records
   - RAM-backed map storage/fallback
   - CSV dump generation
   - Host visualization scripts

4. **Communication migration**
   - Replaced Classic Bluetooth approach with NimBLE BLE UART
   - Added laptop logger, robot BLE server, and controller BLE client
   - Added partial-line buffering and disconnect diagnostics

5. **Controller UI**
   - Replaced OLED work with ST7789 320×240 UI
   - Added AMOS RM launcher with app-style tiles
   - Added proportional differential joystick control
   - Added MAPril, Dino, and Settings apps

6. **Hardware and reliability validation**
   - Motor soft-start/ramp
   - Stall and locomotion detection
   - BLE tuning and power-noise work

---

## 4. Setbacks

### BLE and power interference

Motor switching and current spikes caused BLE reliability concerns. The system needed:

- Maximum BLE transmit power
- Longer supervision timeout
- RSSI/disconnect logging
- Soft-start motor ramping
- Lower controller speed limits
- Hardware capacitor work
- Common-ground and power-separation review

### Communication framing

BLE notification boundaries do not correspond to complete command lines. Partial `#`, `!`, and `@` commands had to be buffered until newline framing arrived.

### Mapping reliability

The project encountered repeated scanning, incomplete dumps, and empty/late map payload states. The solution used:

- One-pass sweep control
- Alternating sweep direction memory
- RAM-only map fallback behavior
- MAP_BEGIN/MAP_END capture in the host logger
- Explicit stop/action logging

### Firmware/build instability

The ESP32 PlatformIO toolchain and controller code went through ELF/binary packaging, library, and API compatibility failures. These were resolved through clean rebuilds and compatibility updates.

### Position estimation

The IMU double-integrated position estimate is more uncertain than heading information. The map demo therefore emphasizes practical visualization and heading-based sampling rather than pretending the pose estimate is precise.

---

## 5. Compromises

- **No perfect odometry:** heading is more trusted than accumulated position.
- **Basic obstacle avoidance:** autonomous logic is functional as an experimental system, not a production navigation stack.
- **BLE instead of Classic Bluetooth:** BLE required a full protocol stack migration but gave a consistent mobile and controller workflow.
- **Drawn sprite UI:** custom simple pixel graphics were used instead of a font-heavy or image-heavy UI to conserve flash and RAM.
- **Landmark-focused demo:** live controller map streaming remains incomplete; laptop capture and CSV visualization are the primary validated mapping presentation.
- **Software refinements before final hardware:** several BLE, motor, and lidar fixes remain marked for complete hardware validation.
- **Joystick and IMU mapping:** orientation support is being designed around gravity-vector thresholds and joystick remapping rather than expensive sensor-fusion libraries.

---

## 6. Finished Results

### Robot firmware

- Differential wheel control with soft-start
- Three controller speed levels
- TF-Luna lidar sampling
- MPU6050 support
- Speaker actions
- Alternating one-pass lidar sweep behavior
- BLE UART command server
- Autonomous command handling
- Map session dump support
- Stall and locomotion logging

### Handheld controller

- 320×240 ST7789 UI
- AMOS RM launcher concept
- MAPril robot-control app
- Dino-run game app
- Settings app
- English, Spanish, and Kiswahili UI strings
- Brightness control
- Saturation control
- Orientation lock setting
- Controller accelerometer/IMU live tracker work
- Reusable app-style project structure

### Computer tools

- macOS Bleak-based BLE logger
- Robot discovery and connection handling
- Keyboard command interface
- Session log capture
- MAP_BEGIN/MAP_END CSV capture
- Map plotting/visualization script
- Legacy command-line flag compatibility

---

## 7. Features Demonstrated

### Manual control

The operator can command forward, reverse, left/right turns, stop, and three speed levels through the handheld controller or laptop logger.

### Mapping

The robot combines:

- TF-Luna range points
- IMU heading
- Lidar stepper angle
- Mapping session state
- CSV dump output

### Autonomous experiments

The robot accepts a target distance, performs obstacle-aware scans, turns toward clear sectors, and stops or reports completion.

### Controller app layout

The AMOS RM home screen contains three active app tiles:

- **MAPril control** — robot motion and features
- **Dino run** — independent runner game
- **Settings** — display, language, IMU, and orientation options

Other home slots remain available for later apps.

### Hardware diagnostics

The project logs:

- BLE disconnect reasons
- RSSI/link behavior
- Reset reasons
- Lidar sweep completion
- Autonomous action/state changes
- Locomotion/stall state

---

## 8. Future Improvements

### Highest priority

- Final laptop BLE discovery/reconnect reliability validation
- Motor-noise and disconnect validation with the recommended capacitors
- Live controller map rendering
- Continuous lidar sweeps in motion mode
- Robust IMU position estimation
- Real-time orientation switching and joystick remapping validation

### Robotics

- Closed-loop heading control
- Faster and repeatable obstacle avoidance
- Waypoint navigation
- EKF or complementary filter fusion
- Wheel encoder odometry
- Battery voltage monitoring
- Motor current sensing
- Mechanical stabilization of the lidar mast

### Software

- Persistent settings storage
- Controller settings brightness/contrast hardware validation
- Per-difficulty Dino highscores and help browser
- Binary BLE map protocol
- Controller map occupancy grid
- Error recovery after BLE reconnect
- Automated hardware test reports

### Physical hardware

- Shielded motor wiring
- 470–1000 µF motor-supply bulk capacitor
- 100 nF ceramics across motor terminals
- Separate regulated ESP32 power rail
- PCB/controller enclosure
- Cable strain relief
- Motor and sensor EMI protection

---

## Demo Summary

MAPril has progressed from a GPIO-based ESP32 robot to a modular sensing, communication, mapping, and handheld-controller platform. The strongest validated pieces are motor control, modular firmware, BLE architecture, custom controller UI, and host-side map capture. The remaining work is mainly hardware reliability, pose accuracy, live map streaming, and end-to-end autonomous validation.
'''

NAVY = RGBColor(19, 33, 46)
CYAN = RGBColor(62, 196, 215)
WHITE = RGBColor(245, 248, 250)
LIGHT = RGBColor(210, 220, 228)
GREEN = RGBColor(64, 185, 145)
ORANGE = RGBColor(244, 162, 97)
RED = RGBColor(231, 111, 81)
GREY = RGBColor(141, 153, 174)

prs = Presentation()
prs.slide_width = Inches(13.333)
prs.slide_height = Inches(7.5)


def set_bg(slide, color=NAVY):
    bg = slide.background
    fill = bg.fill
    fill.solid()
    fill.fore_color.rgb = color


def textbox(slide, x, y, w, h, text, size=22, color=WHITE, bold=False, align=PP_ALIGN.LEFT):
    box = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = box.text_frame
    tf.clear()
    tf.margin_left = 0
    tf.margin_right = 0
    tf.margin_top = 0
    tf.margin_bottom = 0
    p = tf.paragraphs[0]
    p.text = text
    p.alignment = align
    p.font.name = "Aptos"
    p.font.size = Pt(size)
    p.font.bold = bold
    p.font.color.rgb = color
    return box


def title(slide, text, kicker=None):
    if kicker:
        textbox(slide, 0.65, 0.35, 12, 0.28, kicker.upper(), 10, CYAN, True)
    textbox(slide, 0.65, 0.65, 12, 0.58, text, 30, WHITE, True)


def card(slide, x, y, w, h, heading, body, accent=CYAN):
    shape = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE, Inches(x), Inches(y), Inches(w), Inches(h))
    shape.fill.solid()
    shape.fill.fore_color.rgb = RGBColor(28, 48, 64)
    shape.line.color.rgb = accent
    shape.line.width = Pt(1.5)
    textbox(slide, x+0.25, y+0.22, w-0.5, 0.36, heading, 16, accent, True)
    textbox(slide, x+0.25, y+0.72, w-0.5, h-0.88, body, 12, LIGHT)


def bullet_list(slide, x, y, w, h, items, size=16, color=LIGHT, accent=CYAN):
    box = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = box.text_frame
    tf.clear()
    tf.margin_left = Inches(0.08)
    for i, item in enumerate(items):
        p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        p.text = item
        p.level = 0
        p.font.name = "Aptos"
        p.font.size = Pt(size)
        p.font.color.rgb = color
        p.text = "•  " + p.text
        p.space_after = Pt(10)
    return box

# Slide 1
slide = prs.slides.add_slide(prs.slide_layouts[6])
set_bg(slide)
textbox(slide, 0.75, 1.25, 11.8, 0.8, "MAPril", 46, CYAN, True)
textbox(slide, 0.75, 2.12, 11.8, 0.7, "ESP32 Mapping Robot + AMOS RM Controller", 25, WHITE, True)
textbox(slide, 0.75, 3.15, 10.8, 1.0,
        "Motion • Sensing • Autonomous Mapping • BLE Control • Custom UI",
        18, LIGHT)
textbox(slide, 0.75, 6.55, 11.8, 0.32,
        "Project demo  |  Introduction → Planning → Process → Setbacks → Results → Future",
        11, GREY)

# Slide 2
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide); title(slide, "Introduction", "01 / Mission")
card(slide, 0.65, 1.55, 3.75, 4.75, "The goal", "Build a practical robot platform that can move, sense obstacles, record maps, and be controlled from a handheld device.", CYAN)
card(slide, 4.78, 1.55, 3.75, 4.75, "The system", "ESP32 robot + AMOS RM controller + macOS BLE logger. Modular firmware separates sensing, movement, mapping, communications, and UI.", GREEN)
card(slide, 8.91, 1.55, 3.75, 4.75, "The outcome", "A reusable prototype with manual control, lidar sweeps, autonomous experiments, CSV map capture, and a custom app-style controller UI.", ORANGE)

# Slide 3 architecture
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide); title(slide, "Planning & current components", "02 / Architecture")

# helper for architecture blocks

def node(x, y, w, h, text, fill, line=CYAN, size=13):
    s = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE, Inches(x), Inches(y), Inches(w), Inches(h))
    s.fill.solid(); s.fill.fore_color.rgb = fill
    s.line.color.rgb = line
    textbox(slide, x+0.12, y+0.12, w-0.24, h-0.24, text, size, WHITE, True, PP_ALIGN.CENTER)

node(0.55, 2.05, 1.65, 0.75, "BATTERY\n+ MOTOR SUPPLY", RGBColor(170,92,54))
node(2.45, 2.05, 1.55, 0.75, "H-BRIDGE", RGBColor(125,92,54))
node(4.25, 1.35, 1.55, 0.75, "RIGHT MOTOR", RGBColor(38,70,83))
node(4.25, 2.55, 1.55, 0.75, "LEFT MOTOR", RGBColor(38,70,83))
node(6.10, 1.75, 2.05, 1.25, "ROBOT ESP32\nMAPril_Robot", RGBColor(38,70,83), CYAN, 16)

node(8.75, 0.95, 1.95, 0.75, "MPU6050\nSDA 21 / SCL 22", RGBColor(42,157,143))
node(8.75, 1.95, 1.95, 0.75, "TF-LUNA\nRX 16 / TX 17", RGBColor(42,157,143))
node(8.75, 2.95, 1.95, 0.75, "STEPPER\n18 / 19 / 23 / 4", RGBColor(42,157,143))
node(8.75, 3.95, 1.95, 0.75, "SPEAKER\nGPIO 25", RGBColor(42,157,143))

node(6.10, 4.95, 2.05, 1.15, "AMOS RM\nCONTROLLER ESP32", RGBColor(69,123,157), GREEN, 15)
node(8.75, 5.15, 1.95, 0.75, "ST7789 DISPLAY\nJOYSTICK", RGBColor(69,123,157))
node(10.95, 4.95, 1.75, 1.15, "macOS\nBLE Logger", RGBColor(141,153,174), GREY, 15)

# arrows
for (x1,y1,x2,y2) in [(2.20,2.42,2.45,2.42),(4.0,2.42,6.10,2.42),(5.80,1.73,6.10,2.10),(5.80,2.92,6.10,2.55),(8.15,2.38,8.75,1.32),(8.15,2.38,8.75,2.32),(8.15,2.38,8.75,3.32),(8.15,2.38,8.75,4.32),(7.13,3.00,7.13,4.95),(8.15,5.52,8.75,5.52),(8.15,5.52,10.95,5.52)]:
    line = slide.shapes.add_connector(1, Inches(x1), Inches(y1), Inches(x2), Inches(y2))
    line.line.color.rgb = LIGHT
    line.line.width = Pt(2)
textbox(slide, 0.65, 6.55, 12.0, 0.38,
        "Communication: BLE UART (Nordic UART Service)  •  Host: CSV and visualization  •  Robot logic: C++ / PlatformIO",
        11, LIGHT)

# Slide 4 process
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide); title(slide, "Process", "03 / Build stages")
steps = [
    ("1", "Platform & wiring", "ESP32, GPIO map, H-bridge, sensors", CYAN),
    ("2", "Motion & sensing", "Differential drive, IMU, TF-Luna, stepper", GREEN),
    ("3", "Mapping pipeline", "Scan records, stop points, CSV dumps", ORANGE),
    ("4", "BLE migration", "Robot server, controller client, laptop logger", CYAN),
    ("5", "AMOS RM UI", "App launcher, three apps, settings", GREEN),
    ("6", "Reliability", "Soft-start, logging, stall tests, decoupling", ORANGE),
]
for i,(num,head,body,accent) in enumerate(steps):
    x = 0.65 + (i%3)*4.18
    y = 1.55 + (i//3)*2.45
    card(slide, x, y, 3.78, 1.95, f"{num}  {head}", body, accent)

# Slide 5 setbacks
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide); title(slide, "Setbacks", "04 / Problems and debugging")
card(slide, 0.65, 1.55, 3.75, 4.65, "BLE interference", "Motor switching produced disconnect pressure. Added soft-start, lower speed limits, TX-power/max supervision tuning, RSSI and disconnect logging.", RED)
card(slide, 4.78, 1.55, 3.75, 4.65, "Notification framing", "BLE chunks do not follow command boundaries. Added line buffering for #, !, and @ command traffic.", ORANGE)
card(slide, 8.91, 1.55, 3.75, 4.65, "Mapping and build issues", "Repeated sweeps, incomplete dumps, ELF packaging errors, and uncertain odometry required fallback mapping and clean rebuild testing.", CYAN)

# Slide 6 compromises
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide); title(slide, "Compromises", "05 / Design decisions")
bullet_list(slide, 0.75, 1.55, 5.75, 4.9, [
    "Heading is more trusted than double-integrated position.",
    "Autonomous navigation is experimental, not a production stack.",
    "BLE became the main control transport for robot, controller, and laptop.",
    "Custom simple graphics preserve RAM and flash resources.",
    "Laptop CSV capture is the most complete map demonstration today.",
    "Hardware reliability and live controller map streaming remain ongoing.",
], 17)
card(slide, 7.05, 1.55, 5.55, 4.9, "Engineering tradeoff",
     "The project deliberately prioritizes modularity and visible prototypes over perfect sensor fusion or production-grade navigation.",
     GREEN)

# Slide 7 finished
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide); title(slide, "Finished results & features", "06 / What exists now")
card(slide, 0.65, 1.45, 3.75, 2.05, "Robot", "Differential drive • TF-Luna • MPU6050 • stepper sweep • speaker • BLE server • map dump", CYAN)
card(slide, 4.78, 1.45, 3.75, 2.05, "AMOS RM controller", "ST7789 UI • joystick • MAPril/Dino/Settings apps • brightness • language • IMU tracker", GREEN)
card(slide, 8.91, 1.45, 3.75, 2.05, "Laptop tools", "Bleak logger • BLE commands • session logs • MAP_BEGIN/END CSV capture • plots", ORANGE)
card(slide, 0.65, 3.85, 5.88, 2.35, "Control modes", "Manual proportional joystick • lidar toggle • autonomous command • sound triggers • live telemetry", CYAN)
card(slide, 6.78, 3.85, 5.88, 2.35, "Diagnostics", "RSSI • reset reason • disconnect reason • autonomous state • locomotion/stall logs • sweep completion", RED)

# Slide 8 future
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide); title(slide, "Future improvements", "07 / Next priorities")
card(slide, 0.65, 1.45, 3.75, 2.15, "Robotics", "Wheel encoders • closed-loop heading • waypoint control • better sensor fusion • battery sensing", CYAN)
card(slide, 4.78, 1.45, 3.75, 2.15, "Mapping", "Live controller occupancy grid • continuous sweeping • binary BLE map stream • accurate world-fixed pose", GREEN)
card(slide, 8.91, 1.45, 3.75, 2.15, "Reliability", "Motor capacitors • separate motor/logic power • EMI protection • reconnect recovery • PCB/enclosure", ORANGE)
card(slide, 2.25, 4.05, 8.85, 1.55, "Immediate sequence", "Finish motor-noise validation → live map stream → pose fusion → full autonomous hardware test", RED)

# Slide 9 summary
slide = prs.slides.add_slide(prs.slide_layouts[6]); set_bg(slide)
textbox(slide, 0.75, 0.75, 11.8, 0.65, "MAPril — Demo Summary", 34, CYAN, True)
textbox(slide, 0.75, 1.85, 11.8, 1.15,
        "A practical ESP32 mapping platform with modular robot firmware, custom controller UI, BLE tooling, and host-side visualization.",
        24, WHITE, True)
card(slide, 0.75, 3.45, 3.78, 2.25, "Strongest pieces", "Hardware control • BLE architecture • app UI • capture pipeline", GREEN)
card(slide, 4.78, 3.45, 3.78, 2.25, "Primary challenge", "Noise, odometry, and reliable autonomous hardware behavior", ORANGE)
card(slide, 8.81, 3.45, 3.78, 2.25, "Next milestone", "Reliable end-to-end mapping and live controller visualization", CYAN)

MD_PATH.write_text(MD, encoding="utf-8")
prs.save(PPT_PATH)
print(PPT_PATH)
print(MD_PATH)
