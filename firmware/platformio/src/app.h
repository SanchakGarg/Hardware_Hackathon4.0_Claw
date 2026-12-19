// What the web page can ask of the firmware (implemented in main.cpp).
#pragma once

#include <Arduino.h>

// Servo current is averaged over each 20 ms servo frame and kept for 10 s.
constexpr uint32_t SAMPLE_MS = 20;
constexpr uint32_t SAMPLE_COUNT = 512;
constexpr uint32_t SAMPLES_SHOWN = 500;  // 10 s

// Runs enable, disable, grip, ungrip or demo and returns the reply text.
const char* appCommand(const char* cmd);

// Sets the open (min) and closed (max) pulse widths and the trip current,
// saves them in flash and returns the reply text.
const char* appSetServo(int minUs, int maxUs, float tripA);

// The state as JSON, with the current samples taken after sample number
// `since` (at most the last SAMPLES_SHOWN).
void appStateJson(String& out, uint32_t since);
