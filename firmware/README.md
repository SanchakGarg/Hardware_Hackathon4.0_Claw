<div align="center">

# Claw: firmware

**Two firmware versions for the Glyph S3 Lucid (ESP32-S3) on the wrist board.**

[**PlatformIO version**](platformio) &nbsp;|&nbsp; [**FirmGen (ESP-IDF) version**](firmgen) &nbsp;|&nbsp; [Back to the project](../README.md)

</div>

---

## Which one to use

Both drive the same board and put up the same open Wi-Fi network, **Gripper-Wrist**, with the control page at **http://192.168.4.1**.

| | [PlatformIO](platformio) | [FirmGen](firmgen) |
|---|---|---|
| Framework | Arduino on PlatformIO | ESP-IDF, made with FirmGen |
| Servo grip and release | ✅ | ✅ |
| Grab detection by stall, over-current cut-off | ✅ | ✅ |
| Button: power on and off | ✅ | ✅ |
| Button: hold to grip or release | ✅ | — |
| Serial commands | ✅ | ✅ |
| Settings saved in flash | ✅ | ✅ |
| LCD | Animated screens | Text |
| LED ring | Animations per state | Colours per state |
| Web page | Live current graph, sliders | Status, buttons, settings |
| Demo mode | ✅ | — |

The PlatformIO version has more features. The FirmGen version comes with the FirmGen chat and task lists that show how it was built.

## Flashing either one

**Unplug the 5 V adapter while the USB cable is connected.** The board feeds its 5 V straight into the Glyph's USB 5 V pin, so the adapter would push power back into your computer.

```sh
# PlatformIO version
cd platformio
pio run -t upload

# FirmGen version (ESP-IDF)
cd firmgen/espidf_starter
idf.py build flash monitor
```

If an upload can't connect, hold the Lucid's **BOOT** button while plugging in USB, then try again.

## Pins

| GPIO | Signal |
|---|---|
| 1 | Servo signal, 50 Hz |
| 2 | LED ring data |
| 4 | Servo pot (÷2) |
| 5 | Button, low when pressed |
| 6 | Buzzer |
| 8 | Servo power, high = on |
| 10 | Servo current (ACS712 × 0.68) |
| 12, 21, 35, 36, 41, 42 | LCD (on the Glyph) |
