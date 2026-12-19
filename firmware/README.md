# Firmware

Two firmware versions for the Glyph S3 Lucid (ESP32-S3) on the wrist board.

| Folder | What it is |
|---|---|
| [`platformio/`](platformio) | PlatformIO (Arduino) firmware: drives the MG995 between open and closed, cuts power on over-current, animates the LCD and LED ring, and runs an open Wi-Fi control page with a live current graph. See its [README](platformio/README.md) |
| [`firmgen/`](firmgen) | ESP-IDF firmware made with FirmGen ([`espidf_starter/`](firmgen/espidf_starter)), plus the chat that produced it ([`chat-….html`](firmgen/chat-a348ff68-8fca-4422-be7f-e4eb1cc99cdc.html)). Servo motion is locked in this version: grip and release are only simulated |

Both put up the same open Wi-Fi network, "Gripper-Wrist", with the page at http://192.168.4.1.

To build the FirmGen version, run `idf.py build` (ESP-IDF 6.1) inside `firmgen/espidf_starter`. Its build output and downloaded components are left out of the repo, and the build fetches the components again.
