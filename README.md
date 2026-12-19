# Claw

A 3-finger robot gripper with tools that swap on magnets, built for Hardware Hackathon 4.0.

One MG995 servo drives all three fingers. The finger tool attaches to the wrist with 4 neodymium magnets that also carry the servo's power and signals, so tools swap in seconds. A wrist board with a Glyph S3 Lucid (ESP32-S3) on it controls the servo, measures its current to sense grip force, and shows the state on an LCD and a 16-LED ring. The gripper can be controlled from a phone over its own Wi-Fi network.

![The wrist board](pcb/docs/render_iso.png)

## What's in this repo

| Folder | What it holds |
|---|---|
| [`pcb/`](pcb) | The wrist board: KiCad schematic and layout, gerbers ready for fabrication, BOM, renders and wiring. See its [README](pcb/README.md) |
| [`firmware/`](firmware) | Firmware for the Glyph S3 Lucid. `platformio/` does grip and release, over-current cut-off, LCD and LED ring animations, and a Wi-Fi control page with a live current graph. `firmgen/` is an ESP-IDF version made with FirmGen, with its chat. See its [README](firmware/README.md) |
| [`cad-simulation/`](cad-simulation) | The gripper's CAD: Onshape link, a STEP of the whole assembly and an STL of every part. See its [README](cad-simulation/README.md) |

## Status

- **PCB:** rev A, with ERC and DRC clean.
- **Firmware:** the PlatformIO version compiles, and its screens and control page have been checked off the board, but it hasn't run on the hardware yet. The FirmGen version builds, with servo motion locked.
