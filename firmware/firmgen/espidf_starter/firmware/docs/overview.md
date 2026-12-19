# LCD mapping diagnostic

This ESP32-S3-USB-OTG application displays `LCD TEST`, `MAP A` and the board name using Espressif's official board support package. The panel is ST7789, 240 x 240 pixels. No SD card or USB power-switch operations are started.

## Wiring evidence

Installed `espressif/esp32_s3_usb_otg`, `bsp/esp32_s3_usb_otg.h`, specifies LCD CS GPIO5, SCLK GPIO6, DC GPIO4, MOSI GPIO7, reset GPIO8, backlight GPIO9 (Map A). It assigns GPIO35-37 to the SD interface, resolving the contradictory supplied board record in favor of Map A for the standard board. Map B is not driven by this image.

The vendor BSP owns raw pins and backlight polarity. This intentionally reuses its hardware definitions rather than duplicating configurable APP pin macros that would not change the BSP's compiled wiring. Timing configuration remains in app_config.h.

## Modules and ownership

- app/app.c: start the diagnostic, report startup failure.
- platforms/esp32/lcd_test.c: SDK/BSP calls and LVGL rendering under the BSP mutex.
- configs/app_config.h: 1000 ms bounded graphics lock timeout.
- Official BSP: SPI, panel initialization, backlight and LVGL task lifetime. Its SDK-managed allocations persist until reset; initialization failure is reported without retry. No application heap allocation calls are introduced.

## Build and run

Use the IDE Build or Build, flash & monitor action for the espidf_starter project and selected ESP32-S3 board. Keep the verified 4 MB flash configuration. Remove microSD and external accessories with power off before a wiring diagnostic.

Expected serial output identifies MAP A and drawing submission. Expected physical output is white identification text on black. A successful submission is not proof of visible output; user observation is required. Initialization or lock failure logs an error and does not retry. This is a visual diagnostic, not an automatic panel self-test.

## Evidence

Previous minimal firmware booted with the corrected 4 MB flash setting. This new display diagnostic has not yet been built or observed. Host tests have not run. Map B has not been tested.
