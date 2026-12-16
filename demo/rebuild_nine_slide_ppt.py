from pathlib import Path
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "demo"
DELIVERABLES = OUT / "MAPril_DELIVERABLES"
PPT_PATH = OUT / "MAPril_Project_Demo.pptx"

NAVY = RGBColor(18,31,43); CARD = RGBColor(29,50,66)
CYAN = RGBColor(72,190,210); GREEN = RGBColor(76,184,145)
ORANGE = RGBColor(240,162,97); RED = RGBColor(226,111,81)
WHITE = RGBColor(248,250,252); LIGHT = RGBColor(210,218,226); GREY = RGBColor(155,166,178)

prs = Presentation(); prs.slide_width=Inches(13.333); prs.slide_height=Inches(7.5)

def bg(slide):
    f=slide.background.fill; f.solid(); f.fore_color.rgb=NAVY

def tx(slide,x,y,w,h,text,size=18,color=WHITE,bold=False,align=PP_ALIGN.LEFT):
    sh=slide.shapes.add_textbox(Inches(x),Inches(y),Inches(w),Inches(h)); tf=sh.text_frame
    tf.clear(); tf.word_wrap=True; tf.margin_left=tf.margin_right=Inches(.04); tf.margin_top=tf.margin_bottom=Inches(.02); tf.vertical_anchor=MSO_ANCHOR.TOP
    p=tf.paragraphs[0]; p.text=text; p.font.name="Aptos"; p.font.size=Pt(size); p.font.bold=bold; p.font.color.rgb=color; p.alignment=align
    return sh

def title(slide,num,heading):
    tx(slide,.65,.28,12,.24,num.upper(),10,CYAN,True); tx(slide,.65,.58,12,.55,heading,28,WHITE,True)

def card(slide,x,y,w,h,head,body,accent=CYAN,size=12):
    sh=slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE,Inches(x),Inches(y),Inches(w),Inches(h)); sh.fill.solid(); sh.fill.fore_color.rgb=CARD; sh.line.color.rgb=accent
    tx(slide,x+.22,y+.16,w-.44,.38,head,15,accent,True); tx(slide,x+.22,y+.58,w-.44,h-.72,body,size,LIGHT)

def image(slide,path,x,y,w,h):
    if path.exists(): slide.shapes.add_picture(str(path),Inches(x),Inches(y),width=Inches(w),height=Inches(h))

# 1 Title
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s)
tx(s,.75,.70,11.8,.65,"MAPril",46,CYAN,True)
tx(s,.75,1.42,11.8,.45,"Autonomous Mapping Robot",25,WHITE,True)
tx(s,.75,1.98,11.8,.32,"Arthur Mahu",17,LIGHT,True)
early=DELIVERABLES/"MAPril_inside_normalized.jpg"
pcb=DELIVERABLES/"PCB_normalized.jpg"
image(s,early,.75,2.55,5.55,3.82); image(s,pcb,7.02,2.55,5.55,3.82)
tx(s,.75,6.58,5.55,.30,"Early physical build",12,GREY,True); tx(s,7.02,6.58,5.55,.30,"PCB / prototyping stage",12,GREY,True)

# 2 Motivation
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"01 / Motivation","The problem being solved")
card(s,.65,1.42,3.78,4.95,"One integrated system","A student robot combines motion, sensors, radio, power, controls, and software. Failure in one subsystem can interrupt every other area.",CYAN,14)
card(s,4.78,1.42,3.78,4.95,"Useful map data","Raw lidar and IMU readings are not enough. MAPril associates range, heading, sweep angle, and travel position to form approximate obstacle data.",GREEN,14)
card(s,8.91,1.42,3.78,4.95,"Project goal","Build an observable platform that moves, collects real sensor data, communicates over BLE, uses a controller, and attempts semi-autonomous mapping.",ORANGE,14)

# 3 Hardware components
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"02 / Hardware", "Hardware parts and connections")
card(s,.65,1.38,3.78,4.92,"Motion platform","• ESP32 main controller\n• Differential left/right motors\n• H-bridge motor inputs\n• 470–1000 µF bulk supply capacitor\n• Local motor decoupling capacitors",
CYAN,12)
card(s,4.78,1.38,3.78,4.92,"Sensing and scanning","• MPU6050 IMU\n• TF-Luna lidar\n• 4-phase lidar scan stepper\n• Speaker for state/sound output\n• Shared ground and separate motor supply",
GREEN,12)
card(s,8.91,1.38,3.78,4.92,"Controller and host","• ST7789 320×240 display\n• Joystick and button\n• ESP32 BLE controller\n• Controller MPU6050\n• Mac computer + Bleak logger",
ORANGE,12)

# 4 Firmware features
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"03 / Firmware", "Software features and control flow")
card(s,.65,1.38,3.75,2.10,"Motion firmware","PlatformIO/C++ • signed left/right wheel power • soft-start • stall detection • direction changes",CYAN,12)
card(s,4.78,1.38,3.75,2.10,"Sensor firmware","TF-Luna UART • lidar stepper • MPU6050 heading/acceleration • telemetry reads",GREEN,12)
card(s,8.91,1.38,3.75,2.10,"Communication firmware","NimBLE UART • partial-line buffering • # / ! / @ commands • laptop/controller BLE clients",ORANGE,12)
card(s,.65,3.82,5.88,2.42,"Mapping features","• Stop-point/session state\n• Alternating 360° sweep\n• Scan clearance sectors\n• RAM/CSV map capture\n• Approximate IMU/lidar coordinates",CYAN,11)
card(s,6.78,3.82,5.88,2.42,"Controller and host features","• AMOS RM app launcher\n• Proportional joystick mixing\n• Settings and localization\n• Dino-run app\n• Python Bleak logger and plots",GREEN,11)

# 4 System diagram
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"03 / System Architecture", "How components connect to the ESP32")

# Central MCU
mc=tx(s,5.05,2.55,3.23,1.05,"ROBOT ESP32\nMain MCU",19,CYAN,True,PP_ALIGN.CENTER)
mc.vertical_anchor=MSO_ANCHOR.MIDDLE

nodes=[
    (.55,1.38,2.45,1.05,"MOTOR H-BRIDGE\nGPIO 26, 27, 32, 14",ORANGE),
    (.55,3.02,2.45,1.05,"TF-LUNA LIDAR\nUART RX 16 / TX 17",GREEN),
    (.55,4.66,2.45,1.05,"MPU6050 IMU\nI2C SDA 21 / SCL 22",CYAN),
    (10.32,1.38,2.45,1.05,"SPEAKER\nGPIO 25",ORANGE),
    (10.32,3.02,2.45,1.05,"SCAN STEPPER\nGPIO 18, 19, 23, 4",GREEN),
    (10.32,4.66,2.45,1.05,"BLE / MAC / CONTROLLER\nNimBLE UART",CYAN),
]
for x,y,w,h,text,color in nodes:
    sh=tx(s,x,y,w,h,text,13,color,True,PP_ALIGN.CENTER)
    sh.vertical_anchor=MSO_ANCHOR.MIDDLE

# Power and host callouts
tx(s,.65,6.22,3.10,.32,"MOTOR SUPPLY + 470–1000 µF",11,GREY,True)
tx(s,5.05,6.22,3.23,.32,"SHARED GROUND",11,GREY,True,PP_ALIGN.CENTER)
tx(s,9.58,6.22,3.10,.32,"LOGIC POWER / SENSOR DATA",11,GREY,True,PP_ALIGN.CENTER)

# Connectors
for x1,y1,x2,y2 in [
    (3.00,1.90,5.05,2.80),
    (3.00,3.55,5.05,3.10),
    (3.00,5.18,5.05,3.35),
    (8.28,2.80,10.32,1.90),
    (8.28,3.10,10.32,3.55),
    (8.28,3.35,10.32,5.18),
]:
    line=s.shapes.add_connector(1,Inches(x1),Inches(y1),Inches(x2),Inches(y2))
    line.line.color.rgb=LIGHT
    line.line.width=Pt(2)

# 5 CAD chassis
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"04 / Mechanical Design", "CAD chassis and physical assembly")
image(s,DELIVERABLES/"Chasis.png",.65,1.38,5.85,4.55)
image(s,DELIVERABLES/"Chasis top.png",6.82,1.38,5.85,4.55)
tx(s,.65,6.30,5.85,.32,"Bottom chassis / CAD",12,GREY,True); tx(s,6.82,6.30,5.85,.32,"Top chassis / CAD",12,GREY,True)

# 6 Controller
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"05 / Controller", "Abilities and limitations")
card(s,.65,1.38,3.78,4.92,"Controller abilities","• ESP32 BLE client\n• ST7789 320×240 UI\n• Joystick proportional control\n• MAPril, Dino, and Settings apps\n• Language, brightness, saturation\n• Controller IMU tracker",
CYAN,12)
card(s,4.78,1.38,3.78,4.92,"Controller prototype failures","• BLE discovery/reconnect inconsistency\n• Joystick calibration sensitivity\n• Noise and power disruption\n• Motor load affected link stability\n• Orientation mode remained experimental",
RED,12)
card(s,8.91,1.38,3.78,4.92,"Future controller work","• Persistent settings\n• Reliable live map stream\n• Continuous lidar visualization\n• Encoder/fusion data\n• More repeatable motion testing",
GREEN,12)

# 7 Data collection
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"06 / Data Collection", "Sensor evidence and resulting maps")
obstacle=ROOT/"documentation"/"images"/"obstacle_map_2d_190750.png"
travel=ROOT/"documentation"/"images"/"travel_map_190750.png"
image(s,obstacle,.65,1.38,5.70,2.70); image(s,travel,6.98,1.38,5.70,2.70)
card(s,.65,4.32,3.78,2.05,"Collected data","TF-Luna range • lidar angle • MPU heading • approximate travel • stop/session state",CYAN,12)
card(s,4.78,4.32,3.78,2.05,"Approximate position","Heading and travel estimates placed obstacle points into a shared run frame.",GREEN,12)
card(s,8.91,4.32,3.78,2.05,"Observed limitation","Pose drift caused distortion. Data is useful for trends and nearby structure, not exact surveying.",ORANGE,12)

# 8 Movement and PCB evidence
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"07 / Physical Evidence", "Chassis movement and PCB stage")
poster=DELIVERABLES/"movement_demo.jpg"
image(s,poster,.65,1.38,6.10,4.45)
play=tx(s,2.15,5.40,3.10,.42,"▶ OPEN Movement.mov",17,WHITE,True,PP_ALIGN.CENTER)
play.click_action.hyperlink.address="Movement.mov"
image(s,pcb,7.05,1.38,5.62,4.45)
tx(s,.65,6.30,6.10,.30,"91-second movement demonstration",12,GREY,True)
tx(s,7.05,6.30,5.62,.30,"PCB / wiring stage",12,GREY,True)

# 9 Summary and future work
s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); title(s,"08 / Results & Future", "What was completed and what remains")
card(s,.65,1.38,3.78,4.92,"Completed","• Differential robot motion\n• TF-Luna/lidar/IMU data\n• BLE control and logging\n• CSV maps and plots\n• Controller prototype\n• CAD chassis\n• PCB/prototyping stage",GREEN,12)
card(s,4.78,1.38,3.78,4.92,"Current limitations","• Motor-noise/power issues\n• ESP32 damage during testing\n• Approximate odometry\n• Controller reliability\n• Live controller map unfinished\n• Autonomous route safety",ORANGE,12)
card(s,8.91,1.38,3.78,4.92,"Immediate next steps","• Correct capacitors and supply\n• Stable BLE testing\n• Wheel encoders\n• Sensor fusion\n• Live map stream\n• Repeatable autonomous runs",CYAN,12)

prs.save(PPT_PATH)
print(PPT_PATH)
print("slides",len(prs.slides))
