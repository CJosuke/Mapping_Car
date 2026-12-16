from pathlib import Path
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "demo"
EVIDENCE = ROOT / "documentation" / "images"
PPT_PATH = OUT / "MAPril_Project_Demo.pptx"

NAVY = RGBColor(18, 31, 43)
CARD = RGBColor(29, 50, 66)
CYAN = RGBColor(72, 190, 210)
GREEN = RGBColor(76, 184, 145)
ORANGE = RGBColor(240, 162, 97)
RED = RGBColor(226, 111, 81)
WHITE = RGBColor(248, 250, 252)
LIGHT = RGBColor(210, 218, 226)
GREY = RGBColor(155, 166, 178)

prs = Presentation()
prs.slide_width = Inches(13.333)
prs.slide_height = Inches(7.5)


def set_bg(slide):
    fill = slide.background.fill
    fill.solid()
    fill.fore_color.rgb = NAVY


def textbox(slide, x, y, w, h, text, size=18, color=WHITE, bold=False,
            align=PP_ALIGN.LEFT, valign=MSO_ANCHOR.TOP):
    shape = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = shape.text_frame
    tf.clear()
    tf.margin_left = Inches(0.04)
    tf.margin_right = Inches(0.04)
    tf.margin_top = Inches(0.02)
    tf.margin_bottom = Inches(0.02)
    tf.word_wrap = True
    tf.vertical_anchor = valign
    p = tf.paragraphs[0]
    p.text = text
    p.font.name = "Aptos"
    p.font.size = Pt(size)
    p.font.bold = bold
    p.font.color.rgb = color
    p.alignment = align
    p.space_after = Pt(0)
    return shape


def title(slide, number, heading):
    textbox(slide, 0.65, 0.28, 12.0, 0.24, number.upper(), 10, CYAN, True)
    textbox(slide, 0.65, 0.58, 12.0, 0.55, heading, 28, WHITE, True)


def card(slide, x, y, w, h, heading, body, accent=CYAN, body_size=12):
    shape = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE, Inches(x), Inches(y), Inches(w), Inches(h))
    shape.fill.solid()
    shape.fill.fore_color.rgb = CARD
    shape.line.color.rgb = accent
    shape.line.width = Pt(1.5)
    textbox(slide, x + 0.22, y + 0.16, w - 0.44, 0.38, heading, 15, accent, True)
    textbox(slide, x + 0.22, y + 0.58, w - 0.44, h - 0.72, body, body_size, LIGHT)


def add_image(slide, path, x, y, w, h):
    if path.exists():
        slide.shapes.add_picture(str(path), Inches(x), Inches(y), width=Inches(w), height=Inches(h))

# Slide 1 — Title
slide = prs.slides.add_slide(prs.slide_layouts[6])
set_bg(slide)
textbox(slide, 0.75, 0.75, 11.8, 0.72, "MAPril", 46, CYAN, True)
textbox(slide, 0.75, 1.48, 11.8, 0.50, "Autonomous Mapping Robot", 25, WHITE, True)
textbox(slide, 0.75, 2.08, 11.8, 0.35, "Arthur Mahu", 17, LIGHT, True)
textbox(slide, 0.75, 2.48, 11.8, 0.32, "ESP32  •  lidar  •  IMU  •  BLE  •  controller  •  map data", 13, GREY)
add_image(slide, EVIDENCE / "travel_map_190750.png", 0.75, 3.05, 5.55, 3.35)
add_image(slide, EVIDENCE / "obstacle_map_2d_190750.png", 7.02, 3.05, 5.55, 3.35)

# Slide 2 — Motivation
slide = prs.slides.add_slide(prs.slide_layouts[6])
set_bg(slide)
title(slide, "01 / Motivation", "The problem we were solving")
card(slide, 0.65, 1.42, 3.78, 4.95,
     "One integrated system",
     "A student robot combines motion, sensors, radio, power, controls, and software. A change in one area can interrupt every other area.",
     CYAN, 14)
card(slide, 4.78, 1.42, 3.78, 4.95,
     "Useful map data",
     "Raw lidar and IMU readings are not enough. The robot had to associate distance, heading, sweep angle, and travel position to form approximate obstacle information.",
     GREEN, 14)
card(slide, 8.91, 1.45, 3.78, 4.92,
     "Project goal",
     "Build a low-cost, observable platform that can move, collect real sensor data, communicate over BLE, demonstrate controller use, and attempt semi-autonomous mapping.",
     ORANGE, 14)

# Slide 3 — Implementation
slide = prs.slides.add_slide(prs.slide_layouts[6])
set_bg(slide)
title(slide, "02 / Implementation", "What we built and how it works")
card(slide, 0.65, 1.38, 3.75, 2.10,
     "Hardware",
     "ESP32 robot • H-bridge motors • TF-Luna • lidar stepper • MPU6050 • speaker • ST7789 handheld controller",
     CYAN, 12)
card(slide, 4.78, 1.38, 3.75, 2.10,
     "Firmware",
     "PlatformIO/C++ • signed wheel PWM • lidar sweep • IMU reads • BLE UART • map sessions • semi-autonomous scan states",
     GREEN, 12)
card(slide, 8.91, 1.38, 3.75, 2.10,
     "Host tools",
     "macOS Python/Bleak logger • keyboard commands • session logs • CSV capture • 2D/3D obstacle and travel plots",
     ORANGE, 12)
card(slide, 0.65, 3.82, 5.90, 2.45,
     "Unique solutions beyond tutorials",
     "• Buffered partial BLE lines and timed incomplete commands\n• Alternating 360° sweep with completion reports\n• Motor soft-start and immediate stop ramps\n• BLE RSSI/disconnect diagnostics\n• Custom controller apps and proportional wheel mixing\n• IMU + lidar coordinate reconstruction",
     CYAN, 11)
card(slide, 6.78, 3.82, 5.88, 2.45,
     "End-to-end flow",
     "Command → BLE UART → wheel/lidar state → TF-Luna range → sweep angle → heading/travel estimate → coordinate → CSV → map plot",
     GREEN, 12)

# Slide 4 — Challenges
slide = prs.slides.add_slide(prs.slide_layouts[6])
set_bg(slide)
title(slide, "03 / Challenges", "Setbacks and partial controller progress")
card(slide, 0.65, 1.38, 3.78, 4.92,
     "BLE + power setback",
     "The BLE migration introduced discovery, characteristic, notification, and reconnect complexity. Motor switching caused voltage/radio disturbance. Multiple ESP32 boards were damaged or shorted during early combined testing. Software mitigation worked, but proper motor supply isolation and decoupling were necessary.",
     RED, 12)
card(slide, 4.78, 1.38, 3.78, 4.92,
     "Controller trial",
     "A separate joystick/ST7789/BLE controller was attempted. It worked inconsistently due to joystick calibration, reconnect timing, motor noise, and power problems. Its software contains motion, menus, settings, and app structure, but sustained hardware reliability was not achieved.",
     ORANGE, 12)
card(slide, 8.91, 1.38, 3.78, 4.92,
     "Mapping + autonomy",
     "The robot could collect and visualize real data, but pose drift affected long runs. Semi-autonomous scan/choose-turn/stop behavior was implemented and demonstrated in software/hardware iterations, but encoder-free odometry and route safety remain under development.",
     CYAN, 12)

# Slide 5 — Results
slide = prs.slides.add_slide(prs.slide_layouts[6])
set_bg(slide)
title(slide, "04 / Results", "Evidence collected and next steps")
add_image(slide, EVIDENCE / "obstacle_map_2d_190750.png", 0.65, 1.35, 3.45, 2.45)
add_image(slide, EVIDENCE / "travel_map_190750.png", 4.30, 1.35, 3.45, 2.45)
card(slide, 7.95, 1.35, 4.70, 2.45,
     "Data we collected",
     "TF-Luna ranges • lidar angles • IMU heading • approximate travel • stop/session state • CSV logs • obstacle/travel plots",
     GREEN, 13)
card(slide, 0.65, 4.15, 3.75, 2.05,
     "Accurate in context",
     "Nearby obstacle trends and recognizable route structure were approximately recovered using heading, sweep angle, distance, and travel estimates.",
     CYAN, 12)
card(slide, 4.78, 4.15, 3.75, 2.05,
     "Demonstrated abilities",
     "Manual movement • lidar sweep • data capture • plotting • BLE control • controller UI • experimental scan-and-turn autonomy",
     GREEN, 12)
card(slide, 8.91, 4.15, 3.75, 2.05,
     "Immediate future work",
     "Correct motor power/capacitors • stable BLE • wheel encoders • sensor fusion • live controller map • repeated autonomy tests",
     ORANGE, 12)

prs.save(PPT_PATH)
print(PPT_PATH)
print("slides", len(prs.slides))
