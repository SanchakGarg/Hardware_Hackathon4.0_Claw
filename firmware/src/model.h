// What the screen and the LED ring show: the gripper's state, shared by the
// animations and the state machine in main.cpp.
#pragma once

#include <stdint.h>

#include "anim.h"

constexpr uint32_t BOOT_MS = 2400;  // length of the start-up animation

enum class Mode : uint8_t {
  Boot,      // start-up animation
  Off,       // servo power off
  Ready,     // servo power on, idle
  Gripping,  // simulated closing (no servo motion)
  Grabbed,   // simulated hold
  Fault,     // power cut by a fault
};

struct UiModel {
  Mode mode = Mode::Boot;
  uint32_t modeSinceMs = 0;  // millis() when this mode began
  float gripProgress = 0;    // 0..1 while Gripping
  bool servoPowered = false; // the real state of GPIO8
  bool demo = false;         // animations cycling, servo power untouched
  const char* faultReason = "";
};

inline const char* modeName(Mode m) {
  switch (m) {
    case Mode::Boot: return "BOOT";
    case Mode::Off: return "OFF";
    case Mode::Ready: return "READY";
    case Mode::Gripping: return "GRIPPING";
    case Mode::Grabbed: return "GRABBED";
    case Mode::Fault: return "FAULT";
  }
  return "?";
}

// The main colour of a mode (the grip colour shifts as it closes).
inline RGBf modeAccent(const UiModel& m) {
  switch (m.mode) {
    case Mode::Off: return palette::OFF;
    case Mode::Ready: return palette::READY;
    case Mode::Gripping: return mix(palette::GRIP_A, palette::GRIP_B, m.gripProgress);
    case Mode::Grabbed: return palette::GRABBED;
    case Mode::Fault: return palette::FAULT;
    case Mode::Boot: default: return {0.55f, 0.75f, 1.0f};
  }
}
