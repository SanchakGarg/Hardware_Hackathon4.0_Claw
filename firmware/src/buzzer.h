// Non-blocking buzzer patterns on GPIO6 (through Q4).
#pragma once

#include <stdint.h>

namespace buzzer {

struct Beep {
  uint16_t onMs, offMs;  // a pattern ends with {0, 0}
};

extern const Beep GRABBED[];   // two quick rising beeps
extern const Beep RELEASED[];  // one short beep
extern const Beep FAULT[];     // three long beeps

void begin();
void play(const Beep* pattern);  // replaces whatever is playing
void update(uint32_t nowMs);     // call often

}  // namespace buzzer
