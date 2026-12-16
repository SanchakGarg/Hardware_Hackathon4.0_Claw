# Gripper Wrist Controller: rev A

This is the wrist board for a 3-finger gripper. One MG995 servo closes all three fingers through a push plate. The finger tool attaches to the wrist with **4 neodymium magnets that also carry power and signals**, so tools swap in seconds. The board handles power protection and switching, servo current sensing (grip force and contact), servo position feedback, a WS2812 status ring, a buzzer and a button. A **Glyph S3 Lucid** (ESP32-S3) on jumper wires controls everything.

![top](docs/render_top.png)

| | |
|---|---|
| Board | 64 × 46 mm, 2-layer FR-4, 1.6 mm, HASL, green; 4 × M3 holes at 57 × 39 mm |
| Rules | 0.2 mm clearance, 0.25 mm signal / 0.8 mm power tracks, 0.3/0.6 mm vias, GND pour on both layers |
| Checks | ERC 0, DRC 0 violations / 0 unconnected, schematic parity OK |
| Fab files | [`gripper-wrist-pcb_gerbers.zip`](gripper-wrist-pcb_gerbers.zip): upload as-is to JLCPCB / PCBWay |

## How it works

```
DC jack 5V 2A ──► J1 ──┬─ D1 SMBJ5.0A TVS, C1 220µF, C3 1µF
                       ├─► +5V: Glyph 5V (J7), LED ring (J5), buzzer, ACS712 VCC
                       └─► Q1 SI2323DS high-side switch ◄─ Q2 BC847 ◄─ PWR_EN (GPIO)
                                 │ +5V_SW
                                 ▼
                       J2 ─► ACS712 IP+ … IP- ─► J2 ─► SERVO_5V ─ C2 220µF, C5 1µF
                                                          │
                                         J4 TOOL ─► magnets: 5V · GND · PWM · FB ─► MG995 in the tool
```

- **Servo power switch (EJECT / e-fuse).** Servo power is **off at boot** (R3 holds Q2 off). Firmware sets `PWR_EN` high to power the tool. It drops `PWR_EN` to eject a tool safely, or when the current stays above about 1.2–1.5 A for too long (a software e-fuse).
- **Force and contact sensing.** The ACS712 (5 A, 185 mV/A) output passes through a 4.7k/10k divider (×0.68) plus 1 µF, giving 1.70 V at 0 A to `I_SENSE`. Current rises when the fingers meet resistance. Calibrate against a kitchen scale.
- **Position feedback.** A wire is soldered to the MG995 pot wiper and runs to magnet 4. It goes through a 10k/10k divider plus 1 µF to `POT_FB`. Commanded angle versus actual angle gives:
  - contact or stall detection;
  - soft or hard object detection;
  - slip or drop detection;
  - "probe close" release verification.
- **Status.** The WS2812 data line is shifted from 3.3 V to 5 V by the BSS138 (Q3). Bridge **JP1** to bypass the shifter if your ring accepts 3.3 V data directly. Keep the ring at about 20% brightness.
- **Buzzer** is driven by a BC847 (Q4). The **button** uses the ESP32's internal pull-up.

## J7: wiring to the Glyph S3 Lucid

These GPIOs are suggestions only; any free GPIO works because this is a jumper-wire link. The ADC signals must be on ADC1 (GPIO1–10). Check that none of these pins are used by the Lucid's LCD.

| J7 pin | Signal | Glyph pin | Notes |
|---|---|---|---|
| 1 | 5V | 5V | Powers the Glyph from the adapter (USB can stay plugged in for programming) |
| 2 | GND | GND | |
| 3 | 3V3 | 3V3 | Reference for the level shifter |
| 4 | PWM | GPIO18 | Servo PWM, 50 Hz (470 Ω series on board) |
| 5 | FB | GPIO1 (ADC1) | Servo pot ÷2 |
| 6 | ISNS | GPIO2 (ADC1) | ACS712 × 0.68 |
| 7 | LED | GPIO14 | WS2812 data (3.3 V side) |
| 8 | BUZ | GPIO15 | High = beep |
| 9 | BTN | GPIO16 | `INPUT_PULLUP`, low = pressed |
| 10 | EN | GPIO17 | High = servo/tool powered |

## Other connections

| Ref | What | Wiring |
|---|---|---|
| J1 | DC IN | Panel DC jack: centre (+) → `+5V` pad, sleeve → `GND` pad. Use the red/black hookup wire |
| J2 | ACS712 loop | `IP+` pad → ACS712 screw terminal 1, ACS712 terminal 2 → `IP-` pad |
| J3 | ACS712 | 5V · OUT · GND to the module's 3-pin header |
| J4 | Tool port | 5V · GND · PWM · FB to the 4 wrist magnets (10 mm magnets for 5V/GND, 5 mm magnets for PWM/FB) |
| J5 | LED ring | 5V · DIN · GND to the ring's JST lead |
| J6 | Button | Round push button between BTN and GND |

**Magnet contacts.** Don't solder onto the magnets: above about 80 °C they lose their magnetism. Clamp the stripped wire under the magnet in a printed pocket instead. Use keyed alignment pins so the tool can only attach one way round.

## Assembly notes

- Every SMD part is 0805 or SOT-23 on the top side, with hand-solder pads.
- Solder in this order: SOT-23 transistors → resistors and capacitors → D1 (stripe = cathode, on the +5V side) → headers → buzzer → C1/C2 (the + mark is the long leg).
- Before plugging in the Glyph: power up with nothing connected and check 5 V on J7.1. Check that J4.1 reads 0 V, and reads 5 V only when EN is pulled to 3V3.
- **Footprint assumptions.** Check your parts against these before ordering:
  - C1/C2: 10 mm diameter, 5.0 mm lead pitch
  - BZ1: 12 mm active buzzer, 7.6 mm pin pitch
  - 1 µF: 0805

## Files

| Path | Contents |
|---|---|
| `gripper-wrist-pcb.kicad_{pro,sch,pcb}` | KiCad 10 project |
| `gerbers/`, `gripper-wrist-pcb_gerbers.zip` | Gerbers (F/B Cu, Mask, Silk, F Paste, Edge.Cuts) and Excellon drills (PTH / NPTH) |
| `docs/` | Schematic PDF/SVG, BOM CSV, pick-and-place CSV, renders, layer SVGs, DRC/ERC reports |
| `scripts/build_board.py` | Placement, outline, silkscreen, 2-layer grid router, GND pours/stitching (runs in KiCad's Python) |
| `scripts/make.sh` | Rebuild, then run DRC/ERC and all exports. `--export` skips the rebuild |

To rebuild after editing the schematic: in pcbnew run *Update PCB from Schematic* (F8) and save, then run `scripts/make.sh`.

![iso](docs/render_iso.png)
