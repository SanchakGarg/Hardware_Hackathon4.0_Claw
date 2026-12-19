<div align="center">

# Claw

**A three-finger robot gripper whose tools snap on with magnets, and which senses how hard it is squeezing.**

Hardware Hackathon 4.0 &nbsp;·&nbsp; Factory Floor Intelligence &nbsp;·&nbsp; Problem 01: Adaptive Robotic End-Effector Mechanisms for Industrial Automation

![PCB: KiCad](https://img.shields.io/badge/PCB-KiCad-314CB0)
![MCU: ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3-E7352C)
![Firmware: PlatformIO and ESP-IDF](https://img.shields.io/badge/firmware-PlatformIO%20%2B%20ESP--IDF-F5822A)
![CAD: Onshape and STEP](https://img.shields.io/badge/CAD-Onshape%20%2B%20STEP-2E8B57)

<img src="cad-simulation/docs/gripper.png" alt="The Claw gripper from three angles: a round mount on standoffs, the servo and worm in the middle, and three two-segment fingers" width="820">

[**PCB**](pcb) &nbsp;|&nbsp; [**Firmware**](firmware) &nbsp;|&nbsp; [**CAD and simulation**](cad-simulation) &nbsp;|&nbsp; [STEP file](cad-simulation/cad/gripper.step) &nbsp;|&nbsp; [Gerbers](pcb/gripper-wrist-pcb_gerbers.zip) &nbsp;|&nbsp; [Schematic](pcb/docs/gripper-wrist-pcb_schematic.pdf)

</div>

---

## The problem

Factories use robot arms for material handling, machine tending, sorting, assembly and packaging, but each job usually needs its own end-effector. Parts on a line vary in shape, size, weight, rigidity and surface finish, so changing products often means stopping the line to swap and rewire a gripper. A plain gripper also can't tell how hard it is squeezing: it drops heavy parts, crushes fragile ones, and can't confirm it has really let go.

Hardware Hackathon 4.0's **Problem 01** asks for a modular or adaptive end-effector that handles a diverse range of industrial objects without extensive mechanical reconfiguration, with reliable gripping, controlled gripping force and object-release verification.

### How Claw solves it

**It adapts to the object's shape on its own.** The servo turns a worm, and the worm turns three gears at once, one at the base of each finger. Each gear drives the finger through a four-bar linkage: two links and two finger segments, a base and a tip. The tip is held straight by a light spring. As the gear turns, the whole finger first swings inward as one piece. When the base segment touches the object it can't go further, but the gear keeps turning, so the linkage now pushes on the tip instead: the tip overcomes its spring and curls inward until it presses on the object too. Every finger does this by itself. A finger that touches the object early curls its tip further than one that touches late, so the three fingers settle around the object's real outline instead of closing to a fixed position. That's why one gripper, with nothing changed, picks up a ball, a box, an egg, a can, a bottle, a cube and a capsule in the simulation.

**It's modular.** The finger tool snaps onto the wrist with four magnets, and those magnets also carry the tool's power and signals. A different tool goes on in seconds, with no screws and no rewiring.

**It holds reliably and knows when it has a full grip.** A worm can't be turned backwards by the gear it drives, so once the fingers are closed, nothing pushing on them can open them, even with the power off. Claw tells when the grip is complete from the servo's current. While the fingers are moving, the servo draws a small, steady current. Once all three are tight against the object they can't move any further, so the servo stalls and its current jumps. When the current stays high for 0.3 s, the board switches the servo off, and the worm keeps the fingers clamped exactly where they stopped.

**It controls the grip force.** The current level that counts as a full grip sets how hard the fingers squeeze before they stop. An operator sets it from a phone: low for fragile parts, so the fingers stop as soon as they touch, and higher for heavy parts, for a firmer hold.

**It verifies the release.** When the gripper opens, the servo's current drops back to its idle level as soon as the fingers stop pushing on the object, which shows the part has been let go.

### From the first idea to this design

The first idea went further. Each finger would have had its own motors at its base, letting it turn in yaw, pitch and roll. The gripper could then have oriented each finger to suit the object: spreading them wide around a large box, bringing two together to pinch a thin part, or angling them to cradle a round one. That would have made it adaptable not just in how the fingers close, but in where they point.

With the time, parts and budget available at the hackathon, we narrowed it down. The three fingers now have a fixed orientation, and each finger has 2 degrees of freedom, a base segment and a tip segment, all driven together by one servo through the worm. The fingers can't be re-aimed, but the linkage still lets each one wrap around the object as described above, so the gripper handles a wide variety of shapes and sizes with one motor, a simpler build and far fewer parts. The original design, with motors at each finger base, is the natural next step.

## What Claw does

- **Tools swap in seconds.** The finger tool holds onto the wrist with 4 neodymium magnets, and those magnets also carry the servo's 5 V, ground, control signal and position feedback. There's no connector to unplug.
- **One servo closes three fingers.** An MG995 servo turns a worm, which drives three 30-tooth gears, one per finger. A worm can't be turned backwards by its gear, so the grip holds even with the power off.
- **Fingers adapt to the object.** Each finger is a four-bar linkage with a sprung tip: it swings in until its base touches the object, then the tip curls around it.
- **It knows when it has a grip.** When the fingers close on an object and stall, the servo's current spikes. The board detects that, cuts servo power, and the worm holds the grip, which also protects the servo and the gears.
- **Phone control, with no app.** The board runs its own Wi-Fi network with a control page: live state, power, grip and release buttons, a live current graph and servo range settings.
- **State at a glance.** An LCD on the controller, a 16-LED ring, a buzzer and a push button.

## Who it's for

- **Factory automation teams** running robot arms for machine tending, sorting, packaging and assembly, who need one gripper that copes with changing products.
- **Small manufacturers** who can't afford an industrial tool changer or a gripper for every part, and want a low-cost end-effector they can repair themselves.
- **Line operators** changing between products often, who need to swap or reset a tool in seconds without an engineer.
- **Training labs and makerspaces** teaching robotic handling on low-cost arms.

## Why it's good

- **Swapping a tool takes seconds.** Pull the tool off, snap the next one on: power and signals connect through the same magnets that hold it. No screws, no rewiring and no connector to wear out.
- **It holds on when the power goes.** The worm can't be turned backwards by the fingers, so a power cut, a reset or a tool swap doesn't drop what the gripper is holding.
- **It protects itself.** Servo power stays off until the firmware turns it on, and it's cut automatically if the current stays too high, so a jam or a stall doesn't burn out the servo or strip the gears.
- **It grips odd shapes with one motor.** The fingers wrap around whatever they meet, so a ball, a box, an egg and a bottle all work without changing anything.
- **Anyone can drive it.** Any phone or laptop with a browser can control it. There's no app, cloud or internet connection, and nothing to install.
- **Cheap, common parts.** An MG995 hobby servo, an ACS712 sensor, an ESP32-S3 board and 3D-printed parts, all easy to buy and replace.
- **Fully open and checked before building.** The PCB, firmware and CAD are all here. The mechanism was tested in simulation before printing, and the board passes its electrical and design-rule checks.

## How it works

<p align="center"><img src="docs/system.svg" alt="System diagram: the 5 V adapter feeds input protection on the wrist board, which powers the Glyph S3 Lucid, the LED ring, buzzer and button, and a servo power switch. Servo power runs through the ACS712 current sensor to the 4 magnets and the MG995 in the finger tool, which turns the worm, three gears and three fingers. The Glyph switches servo power on GPIO8, reads current on GPIO10, and drives the servo and reads its pot through the magnets." width="100%"></p>

## See it work

The gripper picking up a ball in the MuJoCo simulation, built from the same CAD: it lowers, closes, lifts, holds, puts the ball down and lets go.

<p align="center"><img src="cad-simulation/docs/sim-pick-ball.gif" alt="Simulation: the gripper lowers over a ball, closes its three fingers around it, lifts it, puts it down and opens" width="600"></p>

It picks up a box, an egg, a can, a bottle, a cube and a capsule as well: see the [simulation section](cad-simulation/README.md#simulation).

## Circuit features

The wrist board sits between the 5 V supply, the controller and the finger tool. It protects the input from spikes and smooths the supply for the servo's sudden current draw. A power switch keeps the servo off until the controller turns it on, so nothing moves while the board starts up, and lets the firmware cut servo power at any moment. A current sensor on the servo's supply measures how hard the servo is working, which is how Claw knows it has gripped something. The board also carries the servo signal and power out to the magnets, drives the LED ring, buzzer and button, and holds the Glyph S3 Lucid in a socket. It's a small 2-layer board with hand-solderable parts, with the wiring printed on its back.

## What's in this repo

| Folder | Contents |
|---|---|
| [`pcb/`](pcb) | The wrist board in KiCad: schematic, 2-layer layout, Gerbers ready to order, BOM, pick-and-place, renders, and wiring and assembly notes |
| [`firmware/platformio/`](firmware/platformio) | PlatformIO (Arduino) firmware: grip and release, over-current cut-off, LCD and LED ring animations, Wi-Fi control page with a live current graph |
| [`firmware/firmgen/`](firmware/firmgen) | ESP-IDF firmware made with FirmGen, plus the exported FirmGen chat and task list screenshots |
| [`cad-simulation/`](cad-simulation) | The gripper CAD (STEP of the whole assembly, STL of every part, Onshape link) and a MuJoCo pick-and-place simulation |

Each folder has its own README with the details.

## Build it

1. **Order the board.** Upload [`pcb/gripper-wrist-pcb_gerbers.zip`](pcb/gripper-wrist-pcb_gerbers.zip) to a PCB fab as a 2-layer, 1.6 mm board. Solder it following the [assembly notes](pcb/README.md#assembly-notes), then check the 5 V rail with the Glyph unplugged.
2. **Print the gripper.** Print the parts in [`cad-simulation/cad/assets/`](cad-simulation/cad/assets). Open [`gripper.step`](cad-simulation/cad/gripper.step) in any CAD program to see how they fit together.
3. **Wire it up** using the [wiring table](#wiring) below.
4. **Flash the firmware.** Unplug the 5 V adapter first: the Glyph's USB 5 V is wired straight to the board's 5 V rail.
   - PlatformIO version: run `pio run -t upload` inside `firmware/platformio`.
   - ESP-IDF version: run `idf.py build flash` inside `firmware/firmgen/espidf_starter`.
5. **Set the servo range.** Join the open Wi-Fi network **Gripper-Wrist** and open **http://192.168.4.1**. Power the servo on, then adjust the open and closed positions until the fingers just open and just close. The [firmware README](firmware/platformio/README.md#setting-the-servo-range) walks through it.

## Wiring

| Board connector | Goes to | Notes |
|---|---|---|
| J1 DC IN | 5 V 2 A DC jack | Centre +, solder pads |
| J2 ACS712 loop | ACS712 screw terminals IP+ and IP− | The servo's 5 V runs through the sensor |
| J3 ACS712 | ACS712 VCC, OUT, GND pins | Jumper wires |
| J4 Tool port | The 4 wrist magnets | 5 V and GND on 10 mm magnets, signal and feedback on 5 mm magnets |
| J5 LED ring | WS2812B ring: 5 V, DIN, GND | 16 LEDs |
| J6 Button | Push button to GND | Short press: servo power. Hold: grip or release |
| U1 | Glyph S3 Lucid | Plugs in display-up, USB-C end to the left |

Glyph pins used: GPIO1 servo signal, GPIO2 LED data, GPIO4 servo pot, GPIO5 button, GPIO6 buzzer, GPIO8 servo power, GPIO10 servo current. The [PCB README](pcb/README.md) has the full pin map.

## Bill of materials

**On the board** (full list: [`pcb/docs/gripper-wrist-pcb_bom.csv`](pcb/docs/gripper-wrist-pcb_bom.csv))

| Part | Qty | Used for |
|---|---|---|
| Glyph S3 Lucid (ESP32-S3) | 1 | Controller, LCD, Wi-Fi |
| SI2323DS P-MOSFET, SOT-23 | 1 | Servo power switch |
| BC847 NPN transistor, SOT-23 | 2 | Switch driver, buzzer driver |
| BSS138 N-MOSFET, SOT-23 | 1 | 3.3 V to 5 V level shifter for the LED ring |
| SMBJ5.0A TVS diode, SMB | 1 | Input surge protection |
| 220 µF 50 V electrolytic capacitor | 2 | Input and servo bulk capacitors |
| 1 µF capacitor, 0805 | 4 | Decoupling and sensor filters |
| Resistors, 0805: 10 k, 4.7 k, 470 Ω | 6, 4, 2 | Pull-ups, dividers, series resistors |
| 5 V active buzzer, 12 mm | 1 | Beeps |
| Female headers, 2.54 mm | 40 pins | Glyph socket and J3–J6 |

**Off the board**

| Part | Qty |
|---|---|
| MG995 servo | 1 |
| ACS712-05B current sensor module | 1 |
| WS2812B LED ring, 16 LEDs | 1 |
| Push button | 1 |
| 5 V 2 A adapter and panel DC jack | 1 |
| Neodymium magnets: 10 mm and 5 mm | 2 of each, per side |
| 3D-printed parts (PLA) | 1 set |
| M3 screws, hookup wire, jumper wires | as needed |

## FirmGen

The ESP-IDF firmware was built with FirmGen. Its exported chat is in [`firmware/firmgen/`](firmware/firmgen/chat-a348ff68-8fca-4422-be7f-e4eb1cc99cdc.html), and the task lists it worked through are below. The [FirmGen README](firmware/firmgen/README.md) has more.

<img src="firmware/firmgen/docs/firmgen-tasks-3-gripper-progress.png" alt="FirmGen task list: Glyph gripper integration, 2 of 5 done" width="640">

<img src="firmware/firmgen/docs/firmgen-tasks-5-web-progress.png" alt="FirmGen task list: web setup and full gripper integration, 2 of 5 done" width="640">

<details>
<summary>FirmGen's full plans (10, 14 and 18 steps)</summary>

<img src="firmware/firmgen/docs/firmgen-tasks-1-lcd.png" alt="FirmGen plan: LCD bring-up, 10 steps" width="640">

<img src="firmware/firmgen/docs/firmgen-tasks-2-gripper.png" alt="FirmGen plan: gripper integration, 14 steps" width="640">

<img src="firmware/firmgen/docs/firmgen-tasks-4-web.png" alt="FirmGen plan: web setup and full integration, 18 steps" width="640">

</details>

## Limitations

- **Magnets limit the payload.** The magnets that hold the tool on are also its only mechanical joint, so a heavy object, a sideways knock or a twisting load can pull the tool off. Magnet-to-magnet contacts are also small, which suits a small servo's current but not a big motor's.
- **Four contacts per tool.** The magnet interface carries only power, ground, one signal and one feedback line. A tool with more motors or sensors would need more contacts or a data bus.
- **No live position reading.** The firmware knows where it told the servo to go, not where the fingers actually are, so it can't report how far they closed around an object.
- **Grip force is inferred, not measured.** Servo current also depends on speed, friction and gear wear. Without sensors in the fingertips, the gripper can't feel where it touches or notice an object slipping.
- **One motor for three fingers.** The fingers close together and adapt to the object's shape, but they can't move independently or change where they point, so precise pinches and in-hand repositioning are out of reach. The original three-motor design would address this.
- **Slow by design.** The worm keeps the grip without power, but loses much of the motor's power to friction, so closing is slow.
- **Small servo, plastic gears.** A 5 V hobby servo and printed gears suit light objects. Heavier loads need a stronger motor and metal or nylon gears.
