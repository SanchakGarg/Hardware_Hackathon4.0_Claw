<div align="center">

# Claw

**A three-finger robot gripper whose tools snap on with magnets, and which senses how hard it is squeezing.**

Hardware Hackathon 4.0

![PCB: KiCad](https://img.shields.io/badge/PCB-KiCad-314CB0)
![MCU: ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3-E7352C)
![Firmware: PlatformIO and ESP-IDF](https://img.shields.io/badge/firmware-PlatformIO%20%2B%20ESP--IDF-F5822A)
![CAD: Onshape and STEP](https://img.shields.io/badge/CAD-Onshape%20%2B%20STEP-2E8B57)

<img src="cad-simulation/docs/gripper.png" alt="The Claw gripper from three angles: a round mount on standoffs, the servo and worm in the middle, and three two-segment fingers" width="820">

[**PCB**](pcb) &nbsp;|&nbsp; [**Firmware**](firmware) &nbsp;|&nbsp; [**CAD and simulation**](cad-simulation) &nbsp;|&nbsp; [STEP file](cad-simulation/cad/gripper.step) &nbsp;|&nbsp; [Gerbers](pcb/gripper-wrist-pcb_gerbers.zip) &nbsp;|&nbsp; [Schematic](pcb/docs/gripper-wrist-pcb_schematic.pdf)

</div>

---

## The problem

Most hobby and classroom robot arms carry one gripper, bolted on and wired in. Changing to a different tool means unscrewing it and rewiring its servo. A plain hobby servo also has no sense of touch: it pushes to the position it was told, so the gripper either drops an object or crushes it, and a jammed finger can burn out the servo.

## What Claw does

- **Tools swap in seconds.** The finger tool holds onto the wrist with 4 neodymium magnets, and those magnets also carry the servo's 5 V, ground, control signal and position feedback. There's no connector to unplug.
- **One servo closes three fingers.** An MG995 servo turns a worm, which drives three 30-tooth gears, one per finger. A worm can't be turned backwards by its gear, so the grip holds even with the power off.
- **Fingers adapt to the object.** Each finger is a four-bar linkage with a sprung tip: it swings in until its base touches the object, then the tip curls around it.
- **It senses grip force.** A current sensor on the servo supply shows the current rising as the fingers meet resistance. The firmware cuts servo power if the current stays too high, which protects the servo and the gears.
- **Phone control, with no app.** The board runs its own Wi-Fi network with a control page: live state, power, grip and release buttons, a live current graph and servo range settings.
- **State at a glance.** An LCD on the controller, a 16-LED ring, a buzzer and a push button.

## Who it's for

- Students and makers building robot arms who want a gripper with interchangeable tools.
- Makerspaces and robotics classes, where one arm is shared across projects and tools change often.
- Demos and hackathons, where a gripper has to be driven from a phone without installing anything.

## How it works

```
 5 V 2 A adapter
       │
       ▼
 ┌──────────────────── wrist board ────────────────────┐
 │  surge protection ──► Glyph S3 Lucid (ESP32-S3)      │  LCD, Wi-Fi control page
 │                   ──► LED ring, buzzer, button       │
 │                   ──► servo power switch ◄── GPIO8   │  off at boot
 │                             │                        │
 │                   ACS712 current sensor ──► GPIO10   │  grip force
 └─────────────────────────────┼────────────────────────┘
                               ▼
          4 magnets: 5 V, GND, servo signal, pot feedback
                               ▼
      MG995 ──► worm ──► three 30T gears ──► three fingers     (finger tool)
```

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

- **Not yet tested on the assembled gripper.** Both firmware versions compile, but the servo direction, the servo range and the current reading still have to be checked on first power-up.
- **Servo travel needs checking.** In the simulation the worm turns about 3 full turns from open to closed, while a standard MG995 turns only about half a turn. Check how far the fingers really close; a 360° or continuous-rotation servo may be needed.
- **Grip force is estimated, not measured.** It's inferred from the servo current, which also depends on speed and friction. Calibrate it against a kitchen scale before relying on it.
- **The gears are the weak point.** The simulation puts far more force on each PLA gear tooth at full servo torque than it can survive. Keep the trip current low, or print the gears in a stronger material.
- **The Wi-Fi is open.** Anyone in range who joins "Gripper-Wrist" can move the gripper.
- **USB and the adapter must not be plugged in together,** because the Glyph's USB 5 V back-feeds into the adapter rail.
- **The servo pot feedback** is wired on the board, but the firmware only reports it; it doesn't use it to detect contact or slip yet.
- **The STEP file has no mates**, because STEP can't store them. The movable model is in Onshape.

## Submission checklist

- [x] Public GitHub repo named `Hardware_Hackathon4.0_Claw`
- [x] Detailed README: problem, target users, build steps, wiring, BOM, limitations
- [x] PCB files: KiCad source and Gerbers, in [`pcb/`](pcb)
- [x] Firmware source code, documented, in [`firmware/`](firmware)
- [x] FirmGen task list screenshots, in [this README](#firmgen)
- [x] FirmGen exported chat, in [`firmware/firmgen/`](firmware/firmgen)
- [x] CAD STEP file, uploaded and linked: [`gripper.step`](cad-simulation/cad/gripper.step)
