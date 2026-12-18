# Firmware: Glyph S3 Lucid on the wrist board

PlatformIO (Arduino) firmware for the gripper wrist board. It switches servo power, animates the Lucid's 160 × 80 LCD and the 16-LED ring, and simulates a grip.

**Motion is locked.** The servo PWM pin (GPIO1) is held low, so the MG995 never gets a position command. "Grip" runs on the screen and ring only, until safe grip and release positions are commissioned.

![screens](docs/screens.png)

*Screen frames rendered off the board from the firmware's own drawing code, with the LED ring beside each one.*

## Build and flash

Install PlatformIO (the VS Code extension, or `pip install platformio`), then from this folder:

```
pio run                 # build
pio run -t upload       # flash over the Lucid's USB-C
pio device monitor      # serial, 115200 baud
```

**Unplug the 5 V adapter while the USB cable is connected.** The board feeds +5V straight into the Glyph's USB 5V pin, so the adapter would push power back into your computer.

If the upload can't connect, hold the Lucid's **BOOT** button while plugging in USB, then upload again.

## Using it

| Input | Does |
|---|---|
| Button, short press | Servo power on / off |
| Button, hold (0.8 s) | Grip / release (simulated, needs power on) |
| `enable` | Servo power on, no movement |
| `disable` | Servo power off, cancel the grip, clear a fault |
| `grip` | Simulated grip: closes over 5 s, then GRABBED |
| `ungrip` | Release the simulated grip; power stays on |
| `status` | State, power, current and pot readings, frame time |
| `demo` | Show every animation in turn, with servo power left off |
| `help` | The list |

Commands run when you press Enter and ignore upper/lower case. In the Arduino serial monitor, set the line ending to "Newline".

## What you'll see

| State | Screen | LED ring | Buzzer |
|---|---|---|---|
| Start-up | "GRIPPER" types in, fingers wave | Rainbow fills clockwise, then fades | |
| OFF | Dim red, fingers open, "press button" | Dim red ember drifting round | |
| READY | Green, fingers sway | Green comet circling | |
| GRIPPING | Fingers close over a ball, progress bar and ring arc, cyan to violet | Three comets speeding up while the ring fills | |
| GRABBED | Gold, sparks burst from the ball | White flash, then gold shimmer with sparkles | Two quick beeps (one beep on release) |
| FAULT | Warning sign, hazard stripes, flashing title | Fast red siren | Three long beeps |

The chips at the bottom show servo power (PWR), the motion lock (padlock) and SIM, or DEMO while the demo runs. The dots round the gripper icon mirror the LED ring.

## Settings

All in [`include/config.h`](include/config.h):

| Setting | Default | Change it if |
|---|---|---|
| `LCD_ROTATION` | 3 | The screen is upside down: use 1 |
| `LCD_INVERT`, `LCD_SWAP_RED_BLUE` | false | Black shows as white, or red and blue are swapped |
| `LCD_HARDWARE_SPI` | 1 | The screen stays blank: 0 uses the slower bit-banged SPI from PCBCupid's example |
| `LED_BRIGHTNESS` | 0.10 | Brighter or dimmer ring (16 LEDs at full white draw about 1 A) |
| `LED_RING_OFFSET`, `LED_RING_REVERSE` | 0, false | The ring's top LED or direction doesn't match the screen |
| `GRIP_SIM_MS` | 5000 | Longer or shorter simulated grip |
| `CURRENT_TRIP_ENABLED` | false | You've calibrated the ACS712 and want an over-current cut-off (`CURRENT_TRIP_A`) |

## Pins

| GPIO | Use |
|---|---|
| 1 | Servo PWM, held low |
| 2 | LED ring data |
| 4 | Servo pot feedback (÷2), read by `status` |
| 5 | Button (to GND, internal pull-up) |
| 6 | Buzzer (2 kHz) |
| 8 | Servo power enable |
| 10 | ACS712 current (×0.68), read by `status` |
| 12, 21, 35, 36, 41, 42 | Onboard LCD: DC, CS, SCK, MOSI, backlight, reset |

## Status

The firmware compiles, and its screen drawing was checked off the board (the image above). **It has not been run on the hardware yet.** Check these on first flash:
- the screen's orientation and colours (see Settings);
- the frame time in `status`, which should be well under 30 ms.

Not done yet:
- real servo motion;
- contact or slip detection from the current and pot readings;
- a calibrated current trip.
