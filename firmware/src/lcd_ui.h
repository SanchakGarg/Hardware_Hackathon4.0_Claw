// Screen animations for the 160 x 80 LCD. Draws one frame into a canvas;
// main.cpp sends the canvas to the display.
#pragma once

#include <Adafruit_GFX.h>

#include "config.h"
#include "model.h"

constexpr int UI_W = 160;
constexpr int UI_H = 80;

// ring[] is the LED ring's current frame, mirrored by the dots on screen.
void uiRender(GFXcanvas16& canvas, const UiModel& m, uint32_t nowMs, const RGBf ring[LED_COUNT]);
