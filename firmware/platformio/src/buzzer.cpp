#include "buzzer.h"

#include <Arduino.h>

#include "config.h"

namespace buzzer {

const Beep GRABBED[] = {{45, 45}, {90, 0}, {0, 0}};
const Beep RELEASED[] = {{60, 0}, {0, 0}};
const Beep FAULT[] = {{150, 100}, {150, 100}, {150, 0}, {0, 0}};

namespace {
constexpr uint8_t CHANNEL = 2;  // LEDC timer 1; the backlight uses channel 4 (timer 2)
const Beep* seq = nullptr;
bool sounding = false;
uint32_t stepEndMs = 0;

void sound(bool on) {
  ledcWrite(CHANNEL, on ? 128 : 0);  // 50 % duty square wave
  sounding = on;
}
}  // namespace

void begin() {
  ledcSetup(CHANNEL, BUZZER_TONE_HZ, 8);
  ledcAttachPin(PIN_BUZZER, CHANNEL);
  sound(false);
}

void play(const Beep* pattern) {
  seq = pattern;
  sound(true);
  stepEndMs = millis() + seq->onMs;
}

void update(uint32_t nowMs) {
  if (!seq || (int32_t)(nowMs - stepEndMs) < 0) return;
  if (sounding) {
    sound(false);
    stepEndMs = nowMs + seq->offMs;
    if (seq->offMs == 0) seq = nullptr;  // last beep
  } else {
    seq++;
    if (seq->onMs == 0) {
      seq = nullptr;
      return;
    }
    sound(true);
    stepEndMs = nowMs + seq->onMs;
  }
}

}  // namespace buzzer
