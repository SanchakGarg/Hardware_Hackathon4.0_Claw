<div align="center">

# Claw: PlatformIO firmware

**Arduino firmware for the Glyph S3 Lucid on the wrist board: servo control, over-current cut-off, a Wi-Fi control page and LCD and LED ring animations.**

![PlatformIO](https://img.shields.io/badge/PlatformIO-Arduino-F5822A)
![ESP32-S3](https://img.shields.io/badge/ESP32--S3-Glyph%20S3%20Lucid-E7352C)

[**Control page**](#control-page) &nbsp;|&nbsp; [Servo range](#setting-the-servo-range) &nbsp;|&nbsp; [Commands](#using-it) &nbsp;|&nbsp; [Back to firmware](../README.md)

</div>

---

PlatformIO (Arduino) firmware for the gripper wrist board. It does four things:
- drives the MG995 servo between an open and a closed position;
- measures the servo current and cuts power if it stays too high;
- runs its own Wi-Fi control page;
- animates the Lucid's 160 × 80 LCD and the 16-LED ring.

![screens](docs/screens.png)

*LCD frames rendered off the board from the firmware's own drawing code, with the LED ring beside each one.*

## Build and flash

Install PlatformIO (the VS Code extension, or `pip install platformio`), then from this folder:

```
pio run                 # build
pio run -t upload       # flash over the Lucid's USB-C
pio device monitor      # serial, 115200 baud
```

**Unplug the 5 V adapter while the USB cable is connected.** The board feeds +5V straight into the Glyph's USB 5V pin, so the adapter would push power back into your computer.

If the upload can't connect, hold the Lucid's **BOOT** button while plugging in USB, then upload again.

## Control page

The board makes an open Wi-Fi network called **Gripper-Wrist**, with no password. Join it from a phone or laptop and open **http://192.168.4.1**.

If your phone says the network has no internet, choose to stay connected.

<img src="docs/web.png" width="300" alt="Control page on a phone">

*The page in a browser against a mock of the board, with example data.*

What's on the page:
- **State:** shown live, with servo power, pulse width and current. The ring copies the LED ring and fills as the gripper closes.
- **Buttons:** Power on, Power off, Grip and Release.
- **Servo current graph:** the last 10 s, with the trip level as a dashed line.
- **Servo range:** open position (min), closed position (max) and trip current. Each change is saved in flash when you let go of the slider.
- **Demo:** cycles through every animation with servo power off.

## Setting the servo range

The first time, set the range before you grip anything:
1. **Power on.** The servo goes to the open position (1000 µs at first).
2. **Set the open position.** If the gripper isn't fully open, move **Open position** until it is. While the gripper rests open, it follows the slider each time you let go.
3. **Set the closed position.** **Grip**, then move **Closed position** until the fingers just close. Watch the current graph: if it climbs and stays up at the end of the travel, the servo is pushing against something, so back the slider off.
4. **Set the trip current.** Grip and release a few times with nothing in the fingers, then set **Trip current** a few tenths of an amp above the highest current you see. When the fingers close on an object and stall, the current rises past it: servo power is cut, the worm holds the grip, and the gripper shows GRABBED. If it stalls while opening, it shows FAULT instead.

If the gripper closes on Release and opens on Grip, swap the two values.

## Using it

| Input | Does |
|---|---|
| Button, short press | Servo power on / off |
| Button, hold (0.8 s) | Grip, or release if it's closed or closing |
| `enable` | Servo power on. It holds its last position: open after a restart |
| `disable` | Servo power off; it stops where it is. Also clears a fault |
| `grip` | Close to the max position over 2 s (needs power on) |
| `ungrip` | Open to the min position. Turns power on if needed, so it also gets a stalled grip open after a fault |
| `status` | State, position, range, current, pot reading, Wi-Fi, frame time |
| `demo` | Show every animation in turn, with servo power left off |
| `help` | The list |

Commands run when you press Enter and ignore upper/lower case. In the Arduino serial monitor, set the line ending to "Newline". The web page's buttons run the same commands.

The worm drive holds its position without power, so turning the servo off doesn't drop what it's holding.

## What you'll see

| State | Screen | LED ring | Buzzer |
|---|---|---|---|
| Start-up | "GRIPPER" types in, fingers wave | Rainbow fills clockwise, then fades | |
| OFF | Dim red, "press button" | Dim red ember drifting round | |
| READY | Green, fingers sway, "hold to grip" | Green comet circling | |
| GRIPPING | Fingers close over a ball, % closed, cyan to violet | Three comets clockwise, ring fills as it closes | |
| GRABBED | Gold, sparks, the holding current ("worm holding" once a stall has cut servo power) | White flash, then gold shimmer with sparkles | Two quick beeps |
| OPENING | Fingers open, the ball drops away | Comets anticlockwise, ring empties | One beep when open |
| FAULT (stuck while opening, or over-current while open) | Warning sign, hazard stripes, flashing title | Fast red siren | Three long beeps |

The chips at the bottom show servo power (PWR), Wi-Fi (solid while a phone or laptop is connected) and DEMO while the demo runs.

## Settings

The servo range and the trip current are set on the web page. Everything else is in [`include/config.h`](include/config.h):

| Setting | Default | Change it if |
|---|---|---|
| `SERVO_MIN_US`, `SERVO_MAX_US` | 1000, 2000 | You want different first-boot values (the page's values override them) |
| `MOVE_MS` | 2000 | Faster or slower grip and release |
| `CURRENT_TRIP_A`, `CURRENT_TRIP_MS` | 1.5 A, 300 ms | First-boot trip level, and how long the current must stay above it |
| `ISENSE_MV_PER_A` | 185 × 0.68 | Your ACS712 isn't the 5 A part (05B). Use 100 for the 20 A part, 66 for the 30 A part. The part number is printed on the chip |
| `WIFI_SSID`, `WIFI_CHANNEL` | Gripper-Wrist, 6 | Another board nearby uses the same name |
| `LCD_ROTATION` | 3 | The screen is upside down: use 1 |
| `LCD_INVERT`, `LCD_SWAP_RED_BLUE` | false | Black shows as white, or red and blue are swapped |
| `LCD_HARDWARE_SPI` | 1 | The screen stays blank: 0 uses the slower bit-banged SPI from PCBCupid's example |
| `LED_BRIGHTNESS` | 0.10 | Brighter or dimmer ring (16 LEDs at full white draw about 1 A) |
| `LED_RING_OFFSET`, `LED_RING_REVERSE` | 0, false | The ring's top LED or direction doesn't match the screen |

## Pins

| GPIO | Use |
|---|---|
| 1 | Servo signal, 50 Hz (low while servo power is off) |
| 2 | LED ring data |
| 4 | Servo pot feedback (÷2), shown on the page and in `status` |
| 5 | Button (to GND, internal pull-up) |
| 6 | Buzzer (2 kHz) |
| 8 | Servo power enable |
| 10 | ACS712 current (×0.68), read every millisecond and averaged over each 20 ms servo frame |
| 12, 21, 35, 36, 41, 42 | Onboard LCD: DC, CS, SCK, MOSI, backlight, reset |

## First-time checks

After flashing, before gripping anything, check:
- the screen's orientation and colours (see Settings);
- the current reading: about 0 A with the servo off, and a few tenths of an amp while it moves. If it's far off while moving, check which ACS712 part you have (`ISENSE_MV_PER_A`);
- the servo's direction and range (see Setting the servo range);
- the frame time in `status`, which should be well under 30 ms.
