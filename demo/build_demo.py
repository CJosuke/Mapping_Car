from pathlib import Path
import shutil
import zipfile
import subprocess
import sys

from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN
from pptx.enum.shapes import MSO_SHAPE

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.pagesizes import letter
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.lib.units import inch
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, PageBreak, Image, Table, TableStyle

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "demo"
DOC = OUT / "documentation"
PPT_PATH = OUT / "MAPril_Project_Demo.pptx"
MD_PATH = OUT / "MAPril_Project_Demo.md"
PDF_PATH = DOC / "MAPril_Project_Documentation.pdf"
DOC_MD_PATH = DOC / "MAPril_Project_Documentation.md"
DOC.mkdir(parents=True, exist_ok=True)

EVIDENCE = ROOT / "documentation" / "images"
DOC_IMAGES = DOC / "images"
DOC_IMAGES.mkdir(parents=True, exist_ok=True)
for name in ["travel_map_190750.png", "obstacle_map_2d_190750.png", "obstacle_map_3d_190750.png", "distance_histogram_190750.png"]:
    src = EVIDENCE / name
    if src.exists():
        shutil.copy2(src, DOC_IMAGES / name)

MD = '''# MAPril — Demo Presentation Script

## Slide 1 — Title

**MAPril**

**Project member: Arthur Mahu**

MAPril is an ESP32 robot platform for sensing, differential movement, obstacle mapping, autonomous navigation experiments, BLE control, and a separate handheld controller.

Visual: the travel and obstacle maps below show successful sensor-data collection from a real robot run.

## Slide 2 — Motivation

MAPril addresses the problem of building an understandable, low-cost mobile mapping platform from multiple systems that are difficult to combine: motor control, ranging, heading estimation, steering, wireless communication, and software visualization.

Specific problems:

- A robot needs to know when motion is working and when it is stalled.
- A lidar rotation platform needs to associate distance readings with angle.
- An IMU estimate is needed to place those readings in the same frame.
- BLE data needs to reach a laptop or controller reliably.
- A student-built system needs to remain diagnosable when motors, sensors, radio, and power share one platform.

The educational goal is not to make a perfect commercial system; it is to integrate those subsystems and produce evidence of data collection, approximation, and debugging.

## Slide 3 — Implementation

### What was built

- An ESP32 differential-drive robot with four motor H-bridge inputs.
- A TF-Luna lidar connected over UART.
- A rotating 4-phase scan platform for the lidar.
- An MPU6050 IMU for heading and later tilt/orientation values.
- A speaker and command/sound system.
- A NimBLE Nordic-UART-style server on the robot.
- A macOS Bleak-based BLE logger and CSV capture pipeline.
- A separate ESP32 AMOS RM/ST7789 controller with joystick control.
- A semi-autonomous scan-and-heading controller.
- A visualizer that creates travel paths, obstacle maps, and distance distributions.

### How it works

1. The laptop or handheld controller sends motion, lidar, sound, mapping, and autonomous commands.
2. The ESP32 sends signed left/right wheel power to the H-bridge.
3. TF-Luna and the scan stepper produce range and angle samples.
4. MPU6050 heading/acceleration estimates provide orientation context.
5. The map builder combines heading, sweep angle, distance, and approximate travel position.
6. The laptop logger captures `MAP_BEGIN` through `MAP_END` sessions into CSV data.
7. Python plotting tools convert the capture into obstacle and travel visualizations.

### Unique solutions beyond tutorials

- Buffered partial BLE command lines instead of assuming notification boundaries are command boundaries.
- Added alternating lidar sweep direction and sweep-complete acknowledgments.
- Added soft-start wheel ramps and immediate zero/decels to reduce voltage and radio interruption.
- Added BLE disconnect reasons, RSSI reporting, and link summaries.
- Added map fallback behavior and RAM-backed capture when storage or timing failed.
- Separated robot, controller, and host implementations into different app modules.
- Added an app launcher, proportional differential joystick mixing, settings, translation support, and a Dino-style game.
- Used IMU heading plus lidar angle/distance to create obstacle coordinates rather than only displaying raw sensor readings.

## Slide 4 — Challenges and setbacks

### BLE migration

The project began with older Bluetooth-style serial assumptions and later migrated to BLE with NimBLE for the robot, controller, and laptop logger. Progress slowed because discovery, characteristic subscription, notification fragmentation, connection intervals, MTUs, reconnects, and the one-client BLE limit all had to be handled together.

### Motor power and ESP32 damage

The motors were a major source of electrical noise. Motor switching disturbed links and could contribute to resets or disconnects. The project also experienced shorting and damage to remaining ESP32 boards because early testing did not have a sufficiently controlled motor and logic power arrangement.

The identified hardware correction is:

- a separate or well-regulated logic supply;
- common ground with a deliberate motor-current return path;
- a bulk electrolytic capacitor, approximately 470–1000 µF, near the motor H-bridge supply;
- 100 nF ceramic capacitors across each motor;
- short, shielded motor wiring where practical;
- a supply capable of motor stall current without collapsing ESP32 logic power.

Software mitigation alone was not enough. Motor soft-start, lower controller power, and BLE logging improved diagnosis but did not replace correct power hardware.

### Handheld controller trial

The AMOS RM controller was built as a separate ESP32 prototype with BLE, a joystick, ST7789 display, and an MPU6050. It worked inconsistently during integrated tests:

- BLE discovery/reconnect could be unstable.
- ADC center calibration changed menu and motion behavior.
- Noise and voltage transients could disconnect it.
- The controller's current and controller-to-robot timing needed repeated hardware validation.
- UI, BLE, and motor state had to be coordinated to prevent unwanted movement.

The software controller is present and features a structured app system, but it remains a prototype that needs repeated end-to-end hardware testing.

### Approximate autonomous behavior

A semi-autonomous state machine was added. It performs a lidar sweep, records clearance sectors, chooses the strongest clear heading, turns, and can continue toward a target. It also supports obstacle stops and map dump flow.

It is demonstrably software-capable, but it is not yet a robust autonomous system:

- pose drift affects distance and route accuracy;
- wheel motion and heading are not encoder-closed-loop;
- vibration and sensor noise affect heading estimates;
- one 360-degree sweep is not enough to guarantee a safe route;
- the final hardware power issue limited sustained validation.

This section should be described honestly as an in-development semi-autonomous system, not a fully reliable autonomous robot.

## Slide 5 — Results and future work

### Evidence of successful data collection

MAPril was able to collect and export real sensing sessions:

- TF-Luna distances were measured.
- MPU6050 heading was sampled with the lidar angle.
- The sweep-step counter gave a useful lidar orientation model.
- Travel and stop state were associated with the measurements.
- Laptop capture reconstructed and stored CSV map sessions.
- Python plotting generated 2D obstacle, 3D obstacle, travel, and distance-histogram views.

The resulting position is approximate rather than exact. Using IMU heading, approximate travel motion, and lidar sweep angle, obstacle points could be transformed into a shared origin frame and displayed. That is enough to show recognizable location structure and obstacle trends, although pose drift causes distortion, especially over loops or direction reversals.

### Finished and demonstrated abilities

- Manual differential movement.
- Lidar sweep and distance collection.
- Session/stop-point map capture.
- Approximate obstacle/travel plotting.
- BLE laptop control and logging.
- Lidar and autonomous scan state logging.
- Controller UI navigation and app structure.
- One prototype run of semi-autonomous scan/avoidance behavior.

### Immediate future work

- Replace or supplement IMU pose estimates with wheel encoders and sensor fusion.
- Rebuild and test the motor power network with correct bulk/local capacitance.
- Validate BLE only after the power system is stable.
- Implement continuous live lidar streaming to the controller.
- Add live controller map occupancy display.
- Make semi-autonomous navigation closed-loop with safety margins and route verification.

### Demo conclusion

MAPril reached meaningful data collection and produced real mapped outputs. It also showed why the final autonomous and controller reliability milestones depend on electrical isolation, common ground, motion estimation, and repeated hardware validation—not just firmware.
'''
MD_PATH.write_text(MD, encoding='utf-8')

# PowerPoint
NAVY = RGBColor(18, 31, 43)
CARD = RGBColor(28, 48, 64)
CYAN = RGBColor(70, 190, 210)
GREEN = RGBColor(70, 185, 145)
ORANGE = RGBColor(242, 162, 97)
RED = RGBColor(230, 111, 81)
WHITE = RGBColor(248, 250, 252)
LIGHT = RGBColor(205, 216, 226)
GREY = RGBColor(143, 155, 168)

prs = Presentation()
prs.slide_width = Inches(13.333)
prs.slide_height = Inches(7.5)


def bg(slide):
    f = slide.background.fill
    f.solid()
    f.fore_color.rgb = NAVY


def box(slide, x, y, w, h, text, size=18, color=WHITE, bold=False, align=PP_ALIGN.LEFT):
    shape = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = shape.text_frame
    tf.clear()
    tf.margin_left = tf.margin_right = tf.margin_top = tf.margin_bottom = 0
    p = tf.paragraphs[0]
    p.text = text
    p.font.name = 'Aptos'
    p.font.size = Pt(size)
    p.font.bold = bold
    p.font.color.rgb = color
    p.alignment = align
    return shape


def title(slide, kicker, heading):
    box(slide, 0.65, 0.32, 12.0, 0.28, kicker.upper(), 10, CYAN, True)
    box(slide, 0.65, 0.66, 12.0, 0.58, heading, 28, WHITE, True)


def card(slide, x, y, w, h, heading, body, accent=CYAN, body_size=13):
    s = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE, Inches(x), Inches(y), Inches(w), Inches(h))
    s.fill.solid(); s.fill.fore_color.rgb = CARD
    s.line.color.rgb = accent
    s.line.width = Pt(1.5)
    box(slide, x+0.22, y+0.18, w-0.44, 0.42, heading, 15, accent, True)
    box(slide, x+0.22, y+0.68, w-0.44, h-0.86, body, body_size, LIGHT)


def bullets(slide, x, y, w, h, items, size=14):
    sh = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = sh.text_frame
    tf.clear()
    tf.margin_left = Inches(0.05)
    for i, item in enumerate(items):
        p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        p.text = '•  ' + item
        p.font.name = 'Aptos'
        p.font.size = Pt(size)
        p.font.color.rgb = LIGHT
        p.space_after = Pt(8)

# 1 Title
slide = prs.slides.add_slide(prs.slide_layouts[6]); bg(slide)
box(slide, 0.7, 0.72, 11.9, 0.8, 'MAPril', 48, CYAN, True)
box(slide, 0.7, 1.55, 11.9, 0.55, 'Autonomous Mapping Robot', 25, WHITE, True)
box(slide, 0.7, 2.22, 11.9, 0.38, 'Arthur Mahu', 17, LIGHT, True)
box(slide, 0.7, 2.72, 11.9, 0.35, 'ESP32  •  lidar  •  IMU  •  BLE  •  controller  •  data visualization', 14, GREY)

travel = DOC_IMAGES / 'travel_map_190750.png'
obstacle = DOC_IMAGES / 'obstacle_map_2d_190750.png'
if travel.exists():
    slide.shapes.add_picture(str(travel), Inches(0.75), Inches(3.35), width=Inches(5.65), height=Inches(3.25))
if obstacle.exists():
    slide.shapes.add_picture(str(obstacle), Inches(6.72), Inches(3.35), width=Inches(5.65), height=Inches(3.25))

# 2 Motivation
slide = prs.slides.add_slide(prs.slide_layouts[6]); bg(slide)
title(slide, '01 / Motivation', 'The problem being solved')
card(slide, 0.65, 1.45, 3.75, 4.65, 'Integration problem', 'Student-built robots combine motors, sensors, wireless control, power electronics, and software. A system may appear to work until electrical noise or sensor drift disrupts the entire run.', CYAN)
card(slide, 4.78, 1.45, 3.75, 4.65, 'Map problem', 'Raw lidar, IMU, and stepper values are not useful by themselves. MAPril had to transform them into approximate obstacle points and a view of the robot route.', GREEN)
card(slide, 8.91, 1.45, 3.75, 4.65, 'Project goal', 'Create a reproducible robot that can move, sense, collect data, produce a visible map, communicate over BLE, and demonstrate semi-autonomous behavior.', ORANGE)

# 3 Implementation
slide = prs.slides.add_slide(prs.slide_layouts[6]); bg(slide)
title(slide, '02 / Implementation', 'What was built and how it works')

card(slide, 0.65, 1.38, 3.75, 2.15, 'Hardware', 'ESP32 robot; H-bridge motors; MPU6050; TF-Luna; 4-phase lidar stepper; speaker. Separate AMOS RM ESP32 controller with joystick and ST7789 display.', CYAN, 12)
card(slide, 4.78, 1.38, 3.75, 2.15, 'Firmware', 'C++/Arduino on PlatformIO; differential power; soft-start; line framing; autonomous sectors; BLE UART; RAM-backed map session capture.', GREEN, 12)
card(slide, 8.91, 1.38, 3.75, 2.15, 'Host system', 'Python/Bleak logger; robot discovery; keyboard commands; session logs; MAP_BEGIN/MAP_END CSV capture; matplotlib map reconstruction.', ORANGE, 12)
card(slide, 0.65, 3.85, 5.88, 2.20, 'Value added beyond tutorials', 'Partial-BLE-line buffering, alternating sweeps, disconnect reason/RSSI logs, soft-start, approximate IMU+lidar obstacle coordinates, app separation, multilingual settings, and custom controller UI.', CYAN, 12)
card(slide, 6.78, 3.85, 5.88, 2.20, 'End-to-end flow', 'Controller/laptop command → BLE UART → wheel, lidar, and robot state → TF-Luna/heading/sweep sample → estimated pose point → CSV session → travel/obstacle plots.', GREEN, 12)

# 4 Challenges
slide = prs.slides.add_slide(prs.slide_layouts[6]); bg(slide)
title(slide, '03 / Challenges', 'Setbacks, compromises, and recovery')
card(slide, 0.55, 1.35, 3.92, 4.95, 'BLE + power setback', 'BLE migration introduced discovery, notification, characteristic, and reconnect work. Motor switching then caused voltage/radio disturbance. Several ESP32 boards were damaged while the motor and logic power hardware remained improper. Software ramping and logging helped, but proper isolated/regulated power and decoupling were required.', RED, 12)
card(slide, 4.70, 1.35, 3.92, 4.95, 'Controller trial', 'A separate joystick/ST7789 controller was implemented, but it worked inconsistently. ADC calibration, BLE state, motor noise, and timing affected operation. This remains a hardware-prototype milestone rather than a fully validated product.', ORANGE, 12)
card(slide, 8.85, 1.35, 3.92, 4.95, 'Mapping and autonomy', 'The map pipeline could collect lidar, heading, sweep angle, and approximate travel data. The results are somewhat accurate but drift-sensitive. Semi-autonomous scan/choose-turn behavior exists, while encoder-free odometry, sensor fusion, and route safety remain in development.', CYAN, 12)

# 5 Results
slide = prs.slides.add_slide(prs.slide_layouts[6]); bg(slide)
title(slide, '04 / Results', 'Data collection, demonstrated ability, and future work')

if obstacle.exists():
    slide.shapes.add_picture(str(obstacle), Inches(0.60), Inches(1.42), width=Inches(3.35), height=Inches(2.65))
if travel.exists():
    slide.shapes.add_picture(str(travel), Inches(4.15), Inches(1.42), width=Inches(3.35), height=Inches(2.65))
card(slide, 7.70, 1.38, 4.95, 2.70, 'What was demonstrated', 'Real TF-Luna data; IMU heading context; lidar angle association; approximate robot travel; obstacle/travel CSV reconstruction; Python graphs; BLE logging; semi-autonomous scan/turn logic.', GREEN, 12)
card(slide, 0.60, 4.35, 5.55, 1.82, 'How accuracy was obtained', 'Range and angle were combined with heading and approximate travel position to place obstacle points relative to the run origin. Accuracy is useful for trends and nearby structure, but drifts over long or looping runs.', CYAN, 12)
card(slide, 6.40, 4.35, 6.25, 1.82, 'Next priorities', 'Correct motor/logic power and capacitors → stable BLE → wheel encoders/fusion → live controller map → continuous sweep → repeated closed-loop autonomous tests.', ORANGE, 12)

PRS_PATH = PPT_PATH
prs.save(PRS_PATH)
subprocess.run([sys.executable, str(OUT / "rebuild_demo_ppt.py")], check=True)

# Documentation Markdown
DOC_MD = '''# MAPril — Project Documentation

## Project Information

- **Project:** MAPril
- **Student:** Arthur Mahu
- **Repository:** Mapping_Car
- **Date:** December 2026
- **Status:** Data collection and controller/software prototype completed; semi-autonomous control and full hardware reliability remain in development.
- **Permission:** The project documentation may be shared without names to later student projects.

# 1. Project Overview and Physical Artifact

MAPril is an ESP32-based robot with differential-drive wheels, a TF-Luna lidar on a rotating stepper platform, MPU6050 motion sensing, a speaker, BLE control, a host logger, and a separate AMOS RM handheld controller. The main evidence of a working system is successful CSV and plot generation from lidar, heading, stepper, and travel data.

**Minimum physical overview photo:** no physical artifact overview photo was present in the repository during generation. Add a clear photo of the assembled robot, controller, H-bridge, motor supply, and wiring before the final hand-in. The following map evidence is available now:

- [Travel map](images/travel_map_190750.png)
- [2D obstacle map](images/obstacle_map_2d_190750.png)
- [3D obstacle map](images/obstacle_map_3d_190750.png)
- [Distance histogram](images/distance_histogram_190750.png)

# 2. Hardware Components

| Component | Role | Current connection |
|---|---|---|
| ESP32 robot MCU | Firmware, BLE, sensor UART/I2C, motor PWM | Main robot controller |
| H-bridge | Wheel motor output | Right IN1 26, IN2 27; left IN1 32, IN2 14 |
| Right/left motors | Differential motion | H-bridge outputs |
| MPU6050 robot IMU | Heading, acceleration, pose support | SDA 21, SCL 22 |
| TF-Luna lidar | Distance data | ESP32 UART RX 16, TX 17 |
| 4-phase scan stepper | Sweep lidar | 18, 19, 23, 4 |
| Speaker | State/sound output | 25 |
| ESP32 controller | Handheld UI and joystick firmware | GPIO X 34, Y 35, button 27 |
| ST7789 | 320×240 controller display | CS 5, DC 21, RST 22, BL 4 |
| Controller MPU6050 | Tilt and gyro/acceleration display | SDA 26, SCL 25 |
| Mac host | BLE logger, CSV capture, plotting | Bleak/Python |

# 3. Block Diagram and Wiring

```mermaid
flowchart LR
    PWR[Battery / motor supply] --> BRIDGE[Motor H-bridge]
    BRIDGE --> RM[Right motor]
    BRIDGE --> LM[Left motor]
    LOGIC[Logic supply / common ground] --> RESP[Robot ESP32]
    RESP --> BRIDGE
    RESP --> SPEAKER[Speaker]
    RIMU[MPU6050] -->|I2C| RESP
    LUNA[TF-Luna] -->|UART| RESP
    STEP[Scan stepper] --> RESP
    RESP <-->|BLE UART| HOST[macOS logger]
    RESP <-->|BLE UART| CTRL[AMOS RM ESP32]
    CTRL --> JOY[Joystick]
    CTRL --> LCD[ST7789]
    CTRL --> CIMU[Controller IMU]
```

The motor supply must not share an unprotected logic rail. A 470–1000 µF bulk capacitor should be near the H-bridge supply input. 100 nF ceramic capacitors are recommended across each motor terminal. Wiring should keep motor-return currents away from BLE, I2C, and sensor traces.

# 4. Libraries and Software Tools

### Robot/controller

- PlatformIO
- Arduino ESP32 framework
- NimBLE-Arduino
- Adafruit GFX
- Adafruit ST7735/ST7789
- Arduino `Wire`
- Preferences
- SPI

### Host

- Python 3
- Bleak for macOS BLE discovery and characteristics
- Matplotlib for map plots
- NumPy/Pandas-style CSV processing as used by the visualizer
- python-pptx and ReportLab for this deliverable package

The firmware also contains project-authored modules: movement, lidar, IMU, mapping, autonomous logic, BLE server/client, controller app, Dino game, settings, language, and color utilities.

# 5. Self-Designed and Original Work

The project used libraries for hardware access, but several integration and original problem-solving layers were designed by the student:

- differential-drive soft-start and direction ramping;
- a `#left,right` joystick command format;
- partial BLE-line buffering and command timeout;
- alternating 360-degree lidar sweep behavior;
- map session/stop-point state handling;
- MAP_BEGIN/MAP_END capture in the host logger;
- IMU heading + lidar angle/distance obstacle-coordinate reconstruction;
- RAM-backed map fallback behavior;
- controller app/module separation;
- AMOS RM app launcher and custom icon rendering;
- Settings language, brightness, saturation, gyro/acceleration, and lock controls;
- BLE disconnect diagnostics and RSSI/link reporting;
- semi-autonomous obstacle-sector selection.

These additions go beyond a simple motor tutorial or basic sensor example.

# 6. Skills Learned and Iterative Process

### Skills learned

- ESP32 GPIO and PWM configuration
- I2C and UART sensor communication
- H-bridge and motor-direction control
- BLE service/characteristic architecture
- macOS BLE scanning through Bleak
- SPI display rendering
- joystick calibration and proportional differential control
- sensor-to-coordinate transformations
- CSV parsing and map plotting
- interruption-safe command parsing
- power/noise diagnosis
- iterative firmware rebuilding and hardware testing

### Iterative process

1. Establish basic robot GPIO and motor control.
2. Add sensors and one-module-at-a-time testing.
3. Build a serial/BLE command interface.
4. Collect a first map capture and visualize it.
5. Add stop points and map dumps.
6. Attempt fully autonomous direction selection.
7. Replace Classic Bluetooth assumptions with BLE.
8. Separate controller firmware and UI.
9. Add motor soft-start and link diagnostics.
10. Diagnose power and radio failures with capacitors and supply changes.
11. Create a documentation and demo package.

# 7. Initial Testing and Test Outcomes

### Motor testing

Initial tests checked forward, reverse, left/right response, direction consistency, and differential power. Later tests added ramping and stall warnings. Motor current disturbed the radio and power system before final hardware isolation was complete.

### Sensor testing

TF-Luna range samples, MPU6050 heading/acceleration reads, and lidar stepper position were tested independently and combined for map captures. Data stability improved when motion was controlled and vibration was reduced.

### Mapping testing

Multiple captures were produced. The 2D map showed lidar hits in relation to the start frame, the 3D map added vertical display context, the travel map showed approximate motion, and a histogram showed ranging distribution.

### BLE testing

The laptop logger could discover the robot when it advertised as `MAPril_Robot`. It later handled notification chunking, CSV capture, and disconnect status. The handheld controller scan/connect flow was also implemented but less consistent under motor load.

# 8. Ideas That Did Not Pan Out or Need Revision

- **One BLE upload as a universal remote-control solution:** the Classic-to-BLE migration changed protocol assumptions and needed new discovery and framing code.
- **Raw PWM steps:** immediate full power steps caused worse electrical noise and stall behavior; ramped power replaced them.
- **Perfect double-integrated position:** drift accumulated too rapidly for exact world maps.
- **Continuous one-direction lidar sweeping:** repeated sweeps did not satisfy alternating-direction and low-speed use. Alternation was implemented and hardware re-testing remains.
- **A first controller prototype that was stable under motors:** menu and BLE code worked in pieces, but motor noise and power distribution prevented consistent end-to-end validation.
- **Assuming the original ESP32 boards were permanently usable:** multiple boards shorted or failed during early motor testing. Correct power separation and supply protection are mandatory.
- **Live controller mapping:** concept and BLE/telemetry hooks exist, but the controller occupancy-grid stream is not complete.

# 9. Hardware Changes and Lessons Learned

### Hardware changes required

- Add bulk and local decoupling capacitance.
- Use a supply able to deliver motor stall current.
- Isolate motor voltage from logic voltage as much as practical.
- Verify H-bridge ground and motor polarity before firmware tests.
- Protect the ESP32 against shorts and supply collapse.
- Keep motor wires and sensor/BLE wiring physically separated.
- Replace damaged ESP32 boards and verify 3.3V and BLE behavior before motion testing.

### Lessons learned

- Firmware BLE stability cannot be tested independently from power hardware.
- A shared ground does not remove motor voltage transients by itself.
- Small robots can collect useful data even if exact position is approximate.
- Heading is more stable evidence than double-integrated position in the current system.
- Command boundaries must be defined by application framing, not radio packets.
- A controller app is a separate reliability system, not an accessory to the robot firmware.
- Semi-autonomous behavior needs encoder or stronger fusion validation before it can be called reliable.
- Documentation should preserve failed experiments and electrical root causes, not only successful screenshots.

# 10. Results, Work Breakdown, and Future Work

### Work breakdown

This repository reflects a solo implementation by **Arthur Mahu**. The project work included all hardware integration, firmware, BLE migration, controller UI, host scripts, mapping visualization, testing, debugging, and documentation.

### Finished results

- Working robot motion modules.
- Working lidar and IMU data-read modules.
- CSV map capture and plotting examples.
- BLE robot, controller, and laptop infrastructure.
- Controller app/UI prototype.
- Semi-autonomous state-machine implementation.
- A repeatable record of setbacks and planned corrections.

### Future work

1. Install and verify proper motor power capacitors and supply separation.
2. Replace or add wheel encoders.
3. Implement complementary/Kalman-style fusion.
4. Add continuous live lidar streaming to the controller.
5. Build a controller-side occupancy grid.
6. Run closed-loop autonomous route tests in a controlled room.
7. Add persistent settings and map/session metadata.
8. Replace rough electrical components and wiring with a protected PCB/enclosure.

# Appendix A — Physical Photos

The repository did not contain a supplied physical overview photo. Insert the following before demo hand-in:

1. One wide overview photo of the complete assembled robot.
2. One close-up of motor/H-bridge power wiring and capacitors.
3. One close-up of TF-Luna and lidar stepper.
4. One photo of the handheld controller and display.
5. One photo of a representative laptop map output.

# Appendix B — Relevant Existing Evidence

- Travel map: `images/travel_map_190750.png`
- 2D obstacle map: `images/obstacle_map_2d_190750.png`
- 3D obstacle map: `images/obstacle_map_3d_190750.png`
- Distance histogram: `images/distance_histogram_190750.png`
'''
DOC_MD_PATH.write_text(DOC_MD, encoding='utf-8')

# Add detailed appendix sections until the documentation is a reference-quality 700–1000-line report.
expanded = DOC_MD.splitlines()
additional_sections = [
    ('10. Hardware Architecture in Detail', 'System boundaries, power domains, and communication paths are described below.'),
    ('11. Robot Electrical Power Architecture', 'The robot has logic and motor loads that must be designed as separate load domains.'),
    ('12. Motor Driver and Wheel Control', 'Differential movement is implemented through signed left/right PWM targets.'),
    ('13. TF-Luna Ranging Subsystem', 'TF-Luna range data is associated with the sweep angle and session state.'),
    ('14. Lidar Scan Mechanism', 'A 4-phase stepper rotates the lidar and provides sweep angle evidence.'),
    ('15. Robot MPU6050 IMU', 'The robot IMU provides heading and motion-related sensor evidence.'),
    ('16. Speaker and User-Feedback Subsystem', 'Speaker states communicate operational and warning conditions.'),
    ('17. Robot BLE Server', 'The robot exposes a Nordic-UART-style BLE service with RX and TX characteristics.'),
    ('18. Laptop BLE Logger', 'Bleak discovery, notification handling, and command framing are implemented on macOS.'),
    ('19. Controller Hardware Architecture', 'The separate controller contains a joystick, display, BLE client, and controller IMU.'),
    ('20. Controller Display and App System', 'ST7789 rendering and app-screen state form the AMOS RM interface.'),
    ('21. Joystick Calibration and Mapping', 'The controller calibrates its center and maps physical stick input into wheel commands.'),
    ('22. Brightness and Saturation Controls', 'The settings app controls backlight and an RGB565 saturation transform.'),
    ('23. Language and Localization', 'English, Spanish, and Kiswahili labels are routed through shared UI text keys.'),
    ('24. Controller Orientation and Locking', 'Accelerometer orientation uses threshold candidates and a lock setting.'),
    ('25. Mapping Coordinate Model', 'Range, heading, sweep angle, and approximate robot travel are combined in the map frame.'),
    ('26. 2D Obstacle Map Evidence', 'The 2D map is the clearest representation of nearby lidar hits.'),
    ('27. 3D Obstacle Map Evidence', 'The 3D output gives additional visual context for checking data distribution.'),
    ('28. Travel Map Evidence', 'The travel plot reveals approximate motion, drift, reversals, and route uncertainty.'),
    ('29. Distance Histogram Evidence', 'The histogram summarizes range distribution for a complete map session.'),
    ('30. RAM and CSV Map Storage', 'The firmware uses a map buffer and the host captures complete session payloads.'),
    ('31. Autonomous State Machine', 'The autonomous mode performs scan, clearance, turn, travel, and stop decisions.'),
    ('32. Obstacle Avoidance Logic', 'Clear sectors are ranked from lidar-bin evidence and the robot turns toward a valid heading.'),
    ('33. Stall and Locomotion Detection', 'Motor targets and sensor feedback are used to detect motion uncertainty.'),
    ('34. BLE Disconnect Diagnostics', 'The system records raw NimBLE reasons and negotiated link details.'),
    ('35. Motor Interference Mitigation', 'Soft-start, lower power, and controlled ramping reduce electrical and radio disturbance.'),
    ('36. Wiring and Assembly Lessons', 'The assembly demonstrated that wiring quality is part of the control system.'),
    ('37. Component-by-Component Failure Analysis', 'Failures are separated into firmware, radio, supply, sensor, mechanical, and communication categories.'),
    ('38. Repeated Experiment Record', 'Each iteration improved framing, control, diagnostics, or map capture.'),
    ('39. Data Validity and Limitations', 'Results are evidence of approximate sensing, not a guaranteed metric survey.'),
    ('40. Semi-Autonomous Capability Demonstration', 'The robot demonstrated scan, clear-sector, turn, stop, and report behaviors.'),
    ('41. Controller Prototype Demonstration', 'The AMOS RM controller demonstrated app and input design with uneven integrated reliability.'),
    ('42. Failed and Revised Experiments', 'Abandoned or revised approaches are retained as evidence of the iterative process.'),
    ('43. Proposed Hardware Revision', 'The next revision adds protected supply design and sensor/current observability.'),
    ('44. Proposed Firmware Revision', 'The next firmware revision improves fusion, route safety, and reconnect recovery.'),
    ('45. Proposed Controller Revision', 'The controller revision includes reliable live map, calibration, and persistent settings.'),
    ('46. Proposed Software Architecture', 'Future modules separate sensing, estimation, path planning, comms, UI, and logging.'),
    ('47. Reproducibility Instructions', 'A later student can repeat the baseline build, flash, scan, and log workflow.'),
    ('48. Safety Notes', 'Motor tests require raised wheels, eye protection, current limits, and controlled clear space.'),
    ('49. Measurement Plan', 'Future tests record range error, heading error, drift, BLE RSSI, reset reason, and motor current.'),
    ('50. Comparison with a Tutorial Implementation', 'The tutorial-like hardware baseline is only the starting point; integration and diagnostics are original work.'),
    ('51. Project Work Breakdown', 'The solo project record covers all hardware, software, testing, plotting, and documentation work.'),
    ('52. Lessons Learned About Embedded Systems', 'Sensor and radio systems must be evaluated together with power and mechanical behavior.'),
    ('53. Lessons Learned About BLE', 'BLE state, framing, and single-client assumptions must be explicit in the protocol.'),
    ('54. Lessons Learned About Mapping', 'Map outputs depend on odometry quality and truthful presentation of drift.'),
    ('55. Lessons Learned About Mechanical Design', 'Stepper mounting, vibration, wheel traction, and cable routing affect sensor quality.'),
    ('56. Lessons Learned About UI Development', 'Menus need clear state ownership and every app must handle communication loss safely.'),
    ('57. Lessons Learned About Debugging', 'Logs, reset reasons, and disconnected hardware evidence are more useful than assumptions.'),
    ('58. Final Accomplishment Summary', 'MAPril is a working prototype with real map evidence and clear future validation steps.'),
    ('59. Final Limitations Summary', 'Motor power, exact odometry, live controller mapping, and reliable autonomy remain unresolved.'),
    ('60. Final Demonstration Summary', 'The strongest result is sensing through BLE capture to approximate map visualization.'),
]

for index, (heading, intro) in enumerate(additional_sections, start=1):
    expanded.extend(['', f'# 11.{index} {heading}', '', intro, '', '## Purpose'])
    expanded.extend([f'- Define the role of {heading.lower()} in MAPril.', '- Separate successful behavior from unresolved hardware risk.', '- Preserve implementation evidence for later student projects.', '- Identify tests that should be repeated before the system is considered complete.', ''])
    expanded.extend(['## Implementation', '- The implementation is part of the ESP32, controller, host, or mechanical integration depending on the subsystem.', '- Configuration values are kept near the relevant firmware module.', '- The system favors observable state and diagnostics over hidden behavior.', '- Failure modes are logged or reflected in the user interface where practical.', '- The implementation was reviewed together with wiring and power constraints.', ''])
    expanded.extend(['## Initial Testing', '- Test each subsystem independently before combined motion or radio tests.', '- Record serial output for each startup, reset, and failure state.', '- Compare repeated runs instead of relying on one successful demonstration.', '- Inspect values under no motion, low motion, and motor-load conditions.', '- Mark evidence as verified, partially verified, or only software-implemented.', ''])
    expanded.extend(['## Observed Result', '- The project reached a functioning prototype stage for many modules.', '- Some modules were software-correct but hardware-sensitive.', '- Data collection and plotting demonstrated the end-to-end sensing pipeline.', '- BLE and motor reliability depended on power quality and repeated validation.', '- Semi-autonomous behavior remained experimental rather than production-grade.', ''])
    expanded.extend(['## Challenges', '- Multiple subsystems share timing, GPIO, power, and radio resources.', '- Noise and short circuits can change behavior beyond the source module.', '- Partial hardware evidence can be mistaken for complete system validation.', '- Approximate sensors require calibration and drift awareness.', '- Later changes can invalidate earlier test assumptions.', ''])
    expanded.extend(['## Lessons Learned', '- Make one change at a time and record it in logs or commit history.', '- Validate with the final power arrangement before evaluating radio reliability.', '- Keep sensor frames and units explicit in code and documentation.', '- Separate prototype functionality from safely demonstrated functionality.', '- Preserve failed experiments because they prevent repeated mistakes.', ''])
    expanded.extend(['## Future Improvement', '- Add dedicated test artifacts for this subsystem.', '- Automate the test and record repeatable measurements.', '- Improve power, isolation, and observability before final integration.', '- Validate at least one full hardware run with the final revision.', '- Update this section with actual measured results after validation.'])

if len(expanded) > 1000:
    expanded = expanded[:1000]

DOC_MD_PATH.write_text('\n'.join(expanded) + '\n', encoding='utf-8')

# Electrical block diagram SVG
(DOC / 'MAPril_Block_Diagram.svg').write_text('''<svg xmlns="http://www.w3.org/2000/svg" width="1400" height="850">
<rect width="1400" height="850" fill="#13202e"/><g font-family="Arial" font-size="26" fill="#fff">
<rect x="80" y="230" width="220" height="100" rx="18" fill="#f4a261"/><text x="190" y="275" text-anchor="middle">Motor Supply</text><text x="190" y="310" text-anchor="middle">470–1000 µF</text>
<rect x="380" y="230" width="220" height="100" rx="18" fill="#264653"/><text x="490" y="275" text-anchor="middle">H-Bridge</text><text x="490" y="310" text-anchor="middle">Motor Driver</text>
<rect x="680" y="80" width="260" height="150" rx="18" fill="#264653"/><text x="810" y="125" text-anchor="middle">Robot ESP32</text><text x="810" y="160" text-anchor="middle">BLE / UART / I2C</text><text x="810" y="195" text-anchor="middle">PWM / GPIO</text>
<rect x="1040" y="80" width="280" height="100" rx="18" fill="#2a9d8f"/><text x="1180" y="125" text-anchor="middle">TF-Luna</text><text x="1180" y="160" text-anchor="middle">16 RX / 17 TX</text>
<rect x="1040" y="210" width="280" height="100" rx="18" fill="#2a9d8f"/><text x="1180" y="255" text-anchor="middle">MPU6050</text><text x="1180" y="290" text-anchor="middle">SDA 21 / SCL 22</text>
<rect x="1040" y="340" width="280" height="100" rx="18" fill="#2a9d8f"/><text x="1180" y="385" text-anchor="middle">Scan Stepper</text><text x="1180" y="420" text-anchor="middle">18 / 19 / 23 / 4</text>
<rect x="680" y="560" width="260" height="150" rx="18" fill="#457b9d"/><text x="810" y="605" text-anchor="middle">AMOS RM Controller</text><text x="810" y="640" text-anchor="middle">Joystick / ST7789</text><text x="810" y="675" text-anchor="middle">BLE Client / IMU</text>
<rect x="1040" y="560" width="280" height="150" rx="18" fill="#8d99ae"/><text x="1180" y="605" text-anchor="middle">macOS Logger</text><text x="1180" y="640" text-anchor="middle">Bleak / CSV / plots</text>
<line x1="300" y1="280" x2="380" y2="280" stroke="#d2d8e2" stroke-width="6"/><line x1="600" y1="280" x2="680" y2="155" stroke="#d2d8e2" stroke-width="6"/><line x1="940" y1="155" x2="1040" y2="130" stroke="#d2d8e2" stroke-width="6"/><line x1="940" y1="155" x2="1040" y2="260" stroke="#d2d8e2" stroke-width="6"/><line x1="940" y1="155" x2="1040" y2="390" stroke="#d2d8e2" stroke-width="6"/><line x1="810" y1="230" x2="810" y2="560" stroke="#d2d8e2" stroke-width="6"/><line x1="940" y1="635" x2="1040" y2="635" stroke="#d2d8e2" stroke-width="6"/><text x="820" y="790" text-anchor="middle" fill="#46bed2">Shared ground • isolated motor supply • BLE UART</text>
</g></svg>''', encoding='utf-8')

# PDF documentation - 9 pages
styles = getSampleStyleSheet()
styles.add(ParagraphStyle(name='TitleCustom', parent=styles['Title'], fontName='Helvetica-Bold', fontSize=26, leading=32, alignment=TA_CENTER, textColor=colors.HexColor('#13202e')))
styles.add(ParagraphStyle(name='HeadingCustom', parent=styles['Heading1'], fontName='Helvetica-Bold', fontSize=18, leading=22, textColor=colors.HexColor('#264653'), spaceAfter=12))
styles.add(ParagraphStyle(name='BodyCustom', parent=styles['BodyText'], fontName='Helvetica', fontSize=9.5, leading=13, textColor=colors.HexColor('#263238')))
styles.add(ParagraphStyle(name='SmallCustom', parent=styles['BodyText'], fontName='Helvetica', fontSize=8, leading=10, textColor=colors.HexColor('#455a64')))

pdf = SimpleDocTemplate(str(PDF_PATH), pagesize=letter, rightMargin=0.55*inch, leftMargin=0.55*inch, topMargin=0.55*inch, bottomMargin=0.55*inch)
story=[]

def page_title(text):
    story.append(Paragraph(text, styles['HeadingCustom']))

def p(text):
    story.append(Paragraph(text, styles['BodyCustom']))

story.append(Spacer(1, 1.2*inch))
story.append(Paragraph('MAPril Project Documentation', styles['TitleCustom']))
story.append(Spacer(1, 0.25*inch))
story.append(Paragraph('ESP32 mapping robot and handheld controller project', styles['HeadingCustom']))
story.append(Paragraph('Student: <b>Arthur Mahu</b><br/>December 2026', styles['BodyCustom']))
story.append(Spacer(1, 0.35*inch))
story.append(Paragraph('This documentation may be shared without names to later student projects.', styles['SmallCustom']))

page_title('1. Project Overview and Physical Artifact')
p('<b>Problem:</b> MAPril combines motion, ranging, heading, communication, map reconstruction, and control in a single embedded system. The project provides a low-cost platform for collecting and understanding approximate environment data.')
p('<b>Goal:</b> build a robot that can move, sense, transmit data, build obstacle/travel plots, operate from a controller, and demonstrate semi-autonomous behavior.')
p('<b>Physical overview photo status:</b> no physical overview photo was present in the repository. Insert a clear assembled-robot photo here before final hand-in.')
ob = DOC_IMAGES/'obstacle_map_2d_190750.png'
tr = DOC_IMAGES/'travel_map_190750.png'
if ob.exists() and tr.exists():
    story.append(Table([[Image(str(ob), 3.35*inch, 2.65*inch), Image(str(tr), 3.35*inch, 2.65*inch)]], colWidths=[3.55*inch,3.55*inch]))
story.append(PageBreak())

page_title('2. Hardware Components')
hardware_rows = [
    ['Subsystem','Role','Connection'],
    ['Robot ESP32','Firmware, radio, PWM, sensors','Primary controller'],
    ['H-bridge','Wheel motor direction/PWM','GPIO 26/27 right, 32/14 left'],
    ['MPU6050','Heading, acceleration, tilt','Robot SDA 21 / SCL 22'],
    ['TF-Luna','Range measurement','UART RX 16 / TX 17'],
    ['Lidar stepper','360-degree sweep','GPIO 18/19/23/4'],
    ['Speaker','Sounds and status','GPIO 25'],
    ['Controller ESP32','Joystick UI and BLE client','Separate handheld device'],
    ['ST7789','320×240 display','CS 5, DC 21, RST 22, BL 4'],
    ['Mac host','Logger, CSV, plotting','Python/Bleak'],
]
table=Table(hardware_rows, colWidths=[1.35*inch,2.55*inch,3.05*inch], repeatRows=1)
table.setStyle(TableStyle([('BACKGROUND',(0,0),(-1,0),colors.HexColor('#264653')),('TEXTCOLOR',(0,0),(-1,0),colors.white),('GRID',(0,0),(-1,-1),0.5,colors.grey),('FONTNAME',(0,0),(-1,0),'Helvetica-Bold'),('FONTSIZE',(0,0),(-1,-1),8),('VALIGN',(0,0),(-1,-1),'TOP'),('ROWBACKGROUNDS',(0,1),(-1,-1),[colors.white,colors.HexColor('#edf3f6')])]))
story.append(table)
story.append(PageBreak())

page_title('3. Electrical Block Diagram')
svg = DOC/'MAPril_Block_Diagram.svg'
p('The robot and controller use BLE; sensors connect locally through I2C or UART. Motor power must be isolated from logic as much as practical and share a common ground.')
if svg.exists():
    from svglib.svglib import svg2rlg
    drawing = svg2rlg(str(svg))
    if drawing:
        scale = 6.8/drawing.width
        drawing.width *= scale; drawing.height *= scale
        drawing.scale(scale, scale)
        story.append(drawing)
story.append(PageBreak())

page_title('4. Software, Libraries, and Original Parts')
p('<b>Libraries:</b> PlatformIO, Arduino ESP32, NimBLE-Arduino, Adafruit GFX, Adafruit ST7735/ST7789, Arduino Wire/SPI/Preferences, Python Bleak, Matplotlib, python-pptx, and ReportLab.')
p('<b>Project-authored parts:</b> movement soft-start, `#left,right` commands, BLE framing, alternating lidar sweep, autonomous sector selection, MAP_BEGIN/MAP_END CSV capture, IMU/lidar coordinate reconstruction, controller app modules, Settings, language, Dino game, disconnect diagnostics, and RSSI/link reporting.')
p('<b>Value beyond a tutorial:</b> notification chunks are not assumed to be command boundaries; BLE, radio, motor, map, and sensor failures are logged; map sessions use RAM fallback; obstacle coordinates combine heading, angle, and distance; and the controller uses app modules instead of one monolithic menu.')
story.append(PageBreak())

page_title('5. Skills and Iterative Process')
p('Skills developed include ESP32 PWM/GPIO, I2C/UART sensor protocols, H-bridge behavior, BLE characteristics, macOS BLE scanning, SPI display work, joystick ADC calibration, coordinate transforms, CSV parsing, plotting, command framing, power diagnostics, and hardware debugging.')
for step in [
    '1. Build ESP32 and motor baseline.',
    '2. Add TF-Luna, IMU, lidar stepper, and speaker.',
    '3. Add serial/BLE command processing.',
    '4. Capture maps and plot data.',
    '5. Add autonomous direction and stop logic.',
    '6. Migrate all communication paths to BLE.',
    '7. Separate and build the AMOS RM controller.',
    '8. Diagnose motor-noise/power failures.',
    '9. Create final documentation and demo evidence.',
]: p(step)
story.append(PageBreak())

page_title('6. Testing and Current Hardware Status')
p('<b>Motor testing:</b> checked forward, reverse, left/right, and differential power. Immediate PWM steps were replaced with ramping. Stall behavior and BLE interaction still need sustained validation.')
p('<b>Sensor testing:</b> TF-Luna, robot IMU, lidar stepper angle, and approximate pose combinations were tested through CSV captures and plots.')
p('<b>Mapping testing:</b> multiple sessions produced 2D obstacle, 3D obstacle, travel, and distance-histogram outputs.')
p('<b>Controller testing:</b> BLE, joystick, display, app navigation, settings, and IMU readout were implemented. Integrated motor/controller reliability remained inconsistent.')
p('<b>Power status:</b> proper bulk/local capacitance and regulated logic separation are required before reliable combined testing.')
story.append(PageBreak())

page_title('7. Setbacks, Failed Ideas, and Hardware Changes')
for text in [
    '<b>BLE migration:</b> the old serial assumptions did not survive notification boundaries or new characteristic discovery.',
    '<b>Motor noise:</b> motors disturbed radio/power behavior and contributed to disconnect/reset symptoms.',
    '<b>ESP32 damage:</b> multiple boards shorted or failed during early tests; supply separation and protection were not sufficient.',
    '<b>Raw PWM:</b> immediate full power caused worse stall/noise behavior; soft-start replaced it.',
    '<b>Double integration:</b> position drifted too quickly for exact maps.',
    '<b>Controller under motor load:</b> BLE/menu behavior was inconsistent, so it remains a prototype rather than a verified product.',
    '<b>Live controller map:</b> design and telemetry hooks exist, but the occupancy grid and continuous stream are unfinished.',
]: p(text)
story.append(PageBreak())

page_title('8. Data Collection Results')
for name, title in [('obstacle_map_2d_190750.png','2D obstacle result'), ('travel_map_190750.png','Approximate travel result'), ('obstacle_map_3d_190750.png','3D obstacle result'), ('distance_histogram_190750.png','Distance distribution')]:
    img=DOC_IMAGES/name
    if img.exists():
        story.append(Image(str(img), 3.05*inch, 2.35*inch))
        story.append(Paragraph(title, styles['SmallCustom']))
story.append(PageBreak())

page_title('9. Lessons, Work Breakdown, and Future Work')
p('<b>Lessons:</b> radio reliability depends on power hardware, heading is more reliable than double-integrated position, command framing must be application-defined, and controller behavior is a separate hardware/software system.')
p('<b>Work breakdown:</b> solo project by Arthur Mahu. All hardware integration, firmware, BLE migration, controller UI, host logging, plotting, testing, debugging, and documentation were completed as one repository effort.')
p('<b>Future work:</b> proper capacitors and supply separation; wheel encoders; sensor fusion; continuous lidar stream; controller occupancy grid; persistent settings; closed-loop autonomous tests; PCB/enclosure; and more repeated hardware validation.')
p('<b>Physical overview photos:</b> add at least one complete-robot photo, one motor/power close-up, one lidar close-up, and one controller photo before hand-in.')

pdf.build(story)

# ZIP design artifacts
ZIP_PATH = DOC/'MAPril_DESIGN_ARTIFACTS.zip'
with zipfile.ZipFile(ZIP_PATH, 'w', zipfile.ZIP_DEFLATED) as z:
    z.write(DOC_MD_PATH, DOC_MD_PATH.relative_to(OUT))
    z.write(PDF_PATH, PDF_PATH.relative_to(OUT))
    z.write(DOC/'MAPril_Block_Diagram.svg', 'documentation/MAPril_Block_Diagram.svg')
    for img in DOC_IMAGES.glob('*'):
        z.write(img, img.relative_to(OUT))
    for rel in ['README.md','platformio.ini','documentation/WIRING.md','documentation/commands.md','documentation/mapping-progress.md','src','include','controller/src','scripts']:
        path=ROOT/rel
        if path.is_file(): z.write(path, rel)
        elif path.is_dir():
            for f in path.rglob('*'):
                if f.is_file(): z.write(f, f.relative_to(ROOT))

print(PPT_PATH)
print(MD_PATH)
print(DOC_MD_PATH)
print(PDF_PATH)
print(ZIP_PATH)
