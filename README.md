# Gripper Wrist Controller: rev A

This is the wrist board for a 3-finger gripper. One MG995 servo closes all three fingers through a push plate. The finger tool attaches to the wrist with **4 neodymium magnets that also carry power and signals**, so tools swap in seconds. The board handles power protection and switching, servo current sensing (grip force and contact), servo position feedback, a WS2812 status ring, a buzzer and a button. A **Glyph S3 Lucid** (ESP32-S3) plugs into female-header sockets on the board and controls everything.

![top](docs/render_top.png)

| | |
|---|---|
| Board | 64 × 70 mm, 2-layer FR-4, 1.6 mm, HASL, green; 4 × M3 holes at 57 × 63 mm |
| Rules | Fab limits: track ≥ 0.25 mm, gap ≥ 0.254 mm, drill ≥ 0.356 mm, via OD ≥ 0.71 mm. Board uses 0.3 mm gap, 0.3 mm signal / 0.8 mm power tracks, 0.8 mm vias with 0.4 mm drill, GND pour on both layers, one GND via beside each SMD ground pad (no stitching grid) |
| Checks | ERC 0, DRC 0 violations / 0 unconnected, schematic parity OK |
| Fab files | [`gripper-wrist-pcb_gerbers.zip`](gripper-wrist-pcb_gerbers.zip): upload as-is to JLCPCB / PCBWay |

## How it works

```
DC jack 5V 2A ──► J1 ──┬─ D1 SMBJ5.0A TVS, C1 220µF, C3 1µF
                       ├─► +5V: Glyph 5V (U1), LED ring (J5), buzzer, ACS712 VCC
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

## U1: Glyph S3 Lucid socket

The Lucid's 0.91" LCD is on the **back** of its PCB, so it plugs in **flipped: display facing up, USB-C end pointing left**. Solder the Glyph's male headers with the long pins sticking out of the component (ESP32) side, away from the display, and solder them on the display side. Upside down, its pin rows are mirrored compared with the standard top-side footprint: the **1×16** row runs along the top (next to the circuit) and the **1×12** row runs along the bottom edge. Cut both female strips from the headers you bought.

**Pinout checked against PCBCupid's official Glyph S3 Lucid (GD008) pinout** ([docs](https://learn.pcbcupid.com/documentation/modules/glyph/glyph-s3-lucid/pinouts)). Viewed from the component side with USB at the bottom:

- 12-pin side, antenna end → USB end: GPIO5/SCL, GPIO4/SDA, GPIO1, GPIO2, GPIO6, GPIO7, GPIO8, GPIO9, GPIO10, USB (5V), EN, BAT
- 16-pin side, antenna end → USB end: GND, GPIO43/TX, GPIO44/RX, GPIO37, GPIO36, GPIO35, GPIO18 … GPIO13, GND, 3V3, 3V3, RST

Both rows match the footprint pad for pad, including the 12-pin row ending flush with the antenna end of the 16-pin row.

Every signal goes to the 12-pin row (GPIO1–10, all ADC1). None of them clash with the Lucid's onboard hardware: the LCD (GPIO12, 21, 35, 36, 41, 42), the NeoPixel (GPIO33), the battery sense (GPIO11), the 3 buttons (internal) or the strapping pins (GPIO0, 3, 45, 46). GPIO4/5 are also the Glink (Qwiic) I2C pins, so don't plug anything into Glink.

| Glyph pin | Signal | Notes |
|---|---|---|
| USB/5V (pad 19) | +5V | Powers the Glyph from the adapter. This pin is wired straight to the Lucid's USB-C 5V, so **don't have the USB cable and the adapter connected at the same time** (the adapter would back-feed your laptop's USB port). Flash with the adapter unplugged, or over Wi-Fi (OTA) once the first firmware is on |
| 3V3 (pads 2, 3) | +3V3 | Reference for the WS2812 level shifter |
| GND (pads 4, 16) | GND | |
| GPIO10 (pad 20) | ISNS | ACS712 × 0.68, ADC |
| GPIO8 (pad 22) | EN | High = servo/tool powered |
| GPIO6 (pad 24) | BUZ | High = beep |
| GPIO2 (pad 25) | LED | WS2812 data (3.3 V side) |
| GPIO1 (pad 26) | PWM | Servo PWM, 50 Hz (470 Ω series on board) |
| GPIO4 (pad 27) | FB | Servo pot ÷2, ADC |
| GPIO5 (pad 28) | BTN | `INPUT_PULLUP`, low = pressed |

GPIO7, GPIO9 and every pin on the 16-pin row except power are unused, which leaves room for expansion.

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
- Before plugging in the Glyph: power up with the socket empty and check 5 V on the socket's 5V pin (pad 19). Check that J4.1 reads 0 V, and reads 5 V only when the socket's EN pin (GPIO8, pad 22) is pulled to 3V3.
- **Footprint assumptions.** Check your parts against these before ordering:
  - C1/C2: 10 mm diameter, 5.0 mm lead pitch
  - BZ1: 12 mm active buzzer, 7.6 mm pin pitch
  - 1 µF: 0805

## Files

| Path | Contents |
|---|---|
| `gripper-wrist-pcb.kicad_{pro,sch,pcb}` | KiCad 10 project |
| `lib/` | Project library: Glyph S3 symbol, socket footprint, illustrative 3D model of the display-up Lucid in its sockets (`scripts/make_glyph_wrl.py`) |
| `gerbers/`, `gripper-wrist-pcb_gerbers.zip` | Gerbers (F/B Cu, Mask, Silk, F Paste, Edge.Cuts) and Excellon drills (PTH / NPTH) |
| `docs/` | Schematic PDF/SVG, BOM CSV, pick-and-place CSV, renders, layer SVGs, DRC/ERC reports |
| `scripts/build_board.py` | Placement, outline, silkscreen, 2-layer grid router, GND vias/pours (runs in KiCad's Python) |
| `scripts/make.sh` | Rebuild, then run DRC/ERC and all exports. `--export` skips the rebuild |

To rebuild after editing the schematic: in pcbnew run *Update PCB from Schematic* (F8) and save, then run `scripts/make.sh`.

![iso](docs/render_iso.png)
