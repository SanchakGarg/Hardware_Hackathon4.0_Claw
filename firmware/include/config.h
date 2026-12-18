// Pins and settings for the gripper wrist board (gripper-wrist-pcb) with a
// Glyph S3 Lucid. Pin numbers are ESP32-S3 GPIOs.
#pragma once

#include <stdint.h>

// ---- Board signals (see the board README's pin table) ---------------------
constexpr int PIN_SERVO_PWM = 1;   // R6 470R -> J4.3. Held LOW: motion locked.
constexpr int PIN_LED_DATA = 2;    // WS2812 ring DIN (JP1 bypass + R11 470R)
constexpr int PIN_POT_FB = 4;      // servo pot wiper / 2 (ADC), read for status
constexpr int PIN_BUTTON = 5;      // J6 to GND, internal pull-up, low = pressed
constexpr int PIN_BUZZER = 6;      // Q4 base via R12, high = sound
constexpr int PIN_SERVO_EN = 8;    // Q2 base via R2, high = servo 5 V on
constexpr int PIN_I_SENSE = 10;    // ACS712 x 0.68 (ADC), read for status

// ---- Onboard LCD (ST7735, 160 x 80) ----------------------------------------
constexpr int PIN_LCD_SCK = 35;
constexpr int PIN_LCD_MOSI = 36;
constexpr int PIN_LCD_CS = 21;
constexpr int PIN_LCD_DC = 12;
constexpr int PIN_LCD_RST = 42;
constexpr int PIN_LCD_BL = 41;      // backlight, high = on

#define LCD_HARDWARE_SPI 1          // 0: bit-banged SPI, as PCBCupid's example
constexpr uint32_t LCD_SPI_HZ = 27000000;
constexpr uint8_t LCD_ROTATION = 3; // 1 is PCBCupid's landscape; 3 is it turned 180 degrees
constexpr bool LCD_INVERT = false;  // true if black shows as white
constexpr bool LCD_SWAP_RED_BLUE = false;  // true if red and blue come out swapped
constexpr uint8_t LCD_BACKLIGHT = 255;     // 0..255

// ---- LED ring (16 x WS2812B) -----------------------------------------------
constexpr int LED_COUNT = 16;
constexpr float LED_BRIGHTNESS = 0.10f;  // fraction of full; 16 LEDs at full white draw ~1 A
constexpr int LED_RING_OFFSET = 0;       // which LED is "12 o'clock"
constexpr bool LED_RING_REVERSE = false; // true if animations run anticlockwise

// ---- Buzzer ----------------------------------------------------------------
// A 2 kHz square wave sounds on both active and passive buzzers.
constexpr uint32_t BUZZER_TONE_HZ = 2000;

// ---- Behaviour -------------------------------------------------------------
constexpr uint32_t GRIP_SIM_MS = 5000;     // simulated closing time
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t LONG_PRESS_MS = 800;    // hold: grip / ungrip (simulated)
constexpr unsigned SERIAL_MAX_LEN = 32;  // longer input is cut off
constexpr uint32_t FRAME_MS = 30;          // screen and ring refresh (~33 fps)

// Over-current trip on the ACS712 reading. Off until the sensor is
// calibrated against real servo current.
constexpr bool CURRENT_TRIP_ENABLED = false;
constexpr float CURRENT_TRIP_A = 1.5f;
constexpr uint32_t CURRENT_TRIP_MS = 300;
// ACS712-05B: 185 mV/A, through the 4.7k/10k divider (x 0.68).
constexpr float ISENSE_MV_PER_A = 185.0f * 0.68f;
