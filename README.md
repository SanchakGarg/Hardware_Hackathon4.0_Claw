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

Claw handles different objects without any mechanical changes. Its three fingers are four-bar linkages with sprung tips, so they wrap around whatever they meet: in simulation the same gripper picks up a ball, a box, an egg, a can, a bottle, a cube and a capsule. It is also modular. The finger tool snaps onto the wrist with four magnets that carry its power and signals as well, so a different tool goes on in seconds without screws or rewiring.

The grip is reliable because a worm drives all three fingers together, and a worm can't be turned backwards by its load, so the gripper keeps hold of a part through a power cut or a reset. Grip force is controlled by watching the servo's current, which rises as the fingers squeeze. An operator sets the force limit from a phone, low for fragile parts and higher for heavy ones, and the board cuts servo power within 0.3 s if the limit is passed. For release verification, the servo's position feedback runs back through the magnets to the controller, so the actual finger position can be checked against the command after the gripper lets go.

## What Claw does

- **Tools swap in seconds.** The finger tool holds onto the wrist with 4 neodymium magnets, and those magnets also carry the servo's 5 V, ground, control signal and position feedback. There's no connector to unplug.
- **One servo closes three fingers.** An MG995 servo turns a worm, which drives three 30-tooth gears, one per finger. A worm can't be turned backwards by its gear, so the grip holds even with the power off.
- **Fingers adapt to the object.** Each finger is a four-bar linkage with a sprung tip: it swings in until its base touches the object, then the tip curls around it.
- **It senses grip force.** A current sensor on the servo supply shows the current rising as the fingers meet resistance. The firmware cuts servo power if the current stays too high, which protects the servo and the gears.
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

The wrist board is a 64 × 70 mm, 2-layer PCB that sits between the 5 V supply, the Glyph S3 Lucid and the finger tool. It does the following:

- **Protects the input.** An SMBJ5.0A TVS diode clamps spikes on the 5 V input, and a 220 µF capacitor plus a 1 µF capacitor smooth the supply when the servo draws current suddenly.
- **Switches servo power.** An SI2323DS P-MOSFET, driven by a BC847 transistor from GPIO8, turns the tool's 5 V on and off. A resistor holds it off at boot, so the servo can't twitch while the ESP32 starts up or is being flashed. Turning it off also makes a tool safe to pull off, and lets the firmware act as an electronic fuse.
- **Measures servo current.** An ACS712 sits in the servo supply only, so it reads the servo's current and nothing else. Its output goes through a 4.7k/10k divider into the ESP32's 3.3 V range, with a 1 µF filter, to GPIO10. This is what lets Claw sense grip force and cut power on a jam.
- **Reads the servo's position.** A wire from the servo's pot comes back through the fourth magnet, through a 10k/10k divider and 1 µF filter, to GPIO4, giving the fingers' actual position.
- **Steadies the servo supply.** A second 220 µF and a 1 µF capacitor at the tool port supply the servo's current bursts locally.
- **Connects the tool through magnets.** The J4 tool port carries 5 V, ground, the servo signal and the position feedback to the four wrist magnets.
- **Drives the LED ring.** A BSS138 level shifter turns the ESP32's 3.3 V data into the 5 V the WS2812B ring expects. A solder jumper bypasses it for rings that accept 3.3 V.
- **Beeps and reads a button.** A BC847 switches the buzzer, and the push button uses the ESP32's internal pull-up.
- **Holds the controller.** The Glyph S3 Lucid plugs into sockets. Every signal uses ADC1 pins, which keep working while Wi-Fi is on, and none uses the ESP32's boot-mode pins.
- **Easy to build.** It uses hand-solderable 0805 and SOT-23 parts on one side. The wiring table and pin map are printed on the back, and the board passes ERC and DRC with no errors.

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
- **Grip force is inferred, not measured.** Servo current also depends on speed, friction and gear wear. Without sensors in the fingertips, the gripper can't feel where it touches or notice an object slipping.
- **One motor for three fingers.** The fingers close together and adapt to the object's shape, but they can't move independently, so precise pinches and in-hand repositioning are out of reach.
- **Slow by design.** The worm keeps the grip without power, but loses much of the motor's power to friction, so closing is slow.
- **Small servo, plastic gears.** A 5 V hobby servo and printed gears suit light objects. Heavier loads need a stronger motor and metal or nylon gears.
