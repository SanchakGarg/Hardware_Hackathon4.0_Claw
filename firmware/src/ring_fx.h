// LED ring animations. Pure functions: no hardware access, so the screen can
// mirror the ring and the frames can be previewed off the board.
#pragma once

#include "config.h"
#include "model.h"

// Fills out[] with one frame (0..1 per channel, before the brightness limit).
// Index 0 is the top of the ring; indices increase clockwise.
void ringRender(const UiModel& m, uint32_t nowMs, RGBf out[LED_COUNT]);
