// Gripper wrist board firmware (Glyph S3 Lucid).
//
// - Servo power (GPIO8) is switched by the button or the serial commands.
// - Motion is locked: the servo PWM pin (GPIO1) is held low, so the MG995
//   never gets a position command. Gripping is simulated on the screen and
//   the LED ring until safe grip and release targets are commissioned.
// - The LCD and the 16-LED ring animate the state; the buzzer marks a grab,
//   a release and a fault.

#include <Adafruit_GFX.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_ST7735.h>
#include <Arduino.h>
#include <SPI.h>

#include "buzzer.h"
#include "config.h"
#include "lcd_ui.h"
#include "model.h"
#include "ring_fx.h"

#if LCD_HARDWARE_SPI
Adafruit_ST7735 tft(&SPI, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST);
#else
Adafruit_ST7735 tft(PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_MOSI, PIN_LCD_SCK, PIN_LCD_RST);
#endif
GFXcanvas16 canvas(UI_W, UI_H);
Adafruit_NeoPixel leds(LED_COUNT, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);
UiModel ui;

constexpr uint8_t BACKLIGHT_CHANNEL = 4;  // LEDC timer 2

uint32_t gripStartMs = 0;
float isenseZeroMv = 1700;  // ACS712 output at 0 A, measured at boot
uint32_t overCurrentSinceMs = 0;
uint32_t frameUs = 0;  // time to draw and send the last frame

// Demo: cycles every screen with servo power left off.
const Mode DEMO_STEPS[] = {Mode::Off, Mode::Ready, Mode::Gripping, Mode::Grabbed, Mode::Fault};
const uint32_t DEMO_MS[] = {3000, 3000, GRIP_SIM_MS, 3500, 3000};
int demoStep = 0;
uint32_t demoStepMs = 0;

// ---- state ------------------------------------------------------------------

void enterMode(Mode m) {
  Mode prev = ui.mode;
  if (prev == m) return;
  ui.mode = m;
  ui.modeSinceMs = millis();
  if (m == Mode::Gripping) {
    gripStartMs = ui.modeSinceMs;
    ui.gripProgress = 0;
  } else {
    ui.gripProgress = m == Mode::Grabbed ? 1.0f : 0.0f;
  }
  if (ui.demo) return;  // demo is silent
  if (m == Mode::Fault) buzzer::play(buzzer::FAULT);
  else if (m == Mode::Grabbed) buzzer::play(buzzer::GRABBED);
  else if (prev == Mode::Grabbed) buzzer::play(buzzer::RELEASED);
}

void setServoPower(bool on) {
  digitalWrite(PIN_SERVO_EN, on ? HIGH : LOW);
  ui.servoPowered = on;
  overCurrentSinceMs = 0;
}

float readCurrentA() { return (analogReadMilliVolts(PIN_I_SENSE) - isenseZeroMv) / ISENSE_MV_PER_A; }
int readPotMv() { return analogReadMilliVolts(PIN_POT_FB) * 2; }  // undo the 10k/10k divider

void stopDemo() {
  if (!ui.demo) return;
  ui.demo = false;
  ui.mode = Mode::Boot;  // forces enterMode to restart the Off screen
  enterMode(Mode::Off);
  Serial.println("demo off");
}

// ---- actions (from the button or serial) ---------------------------------------

void doEnable() {
  stopDemo();
  switch (ui.mode) {
    case Mode::Off:
      setServoPower(true);
      enterMode(Mode::Ready);
      Serial.println("servo power ON (motion locked)");
      break;
    case Mode::Fault:
      Serial.printf("fault: %s. Send 'disable' to clear it first.\n", ui.faultReason);
      break;
    default: Serial.println("already enabled"); break;
  }
}

void doDisable() {
  stopDemo();
  bool was = ui.servoPowered || ui.mode == Mode::Fault;
  setServoPower(false);
  enterMode(Mode::Off);
  Serial.println(was ? "servo power OFF" : "already off");
}

void doGrip() {
  stopDemo();
  switch (ui.mode) {
    case Mode::Ready:
      enterMode(Mode::Gripping);
      Serial.println("gripping (simulated)");
      break;
    case Mode::Gripping: Serial.println("already gripping"); break;
    case Mode::Grabbed: Serial.println("already grabbed"); break;
    case Mode::Fault: Serial.println("fault: send 'disable' to clear it first"); break;
    default: Serial.println("servo power is off: send 'enable' first"); break;
  }
}

void doUngrip() {
  stopDemo();
  if (ui.mode == Mode::Gripping || ui.mode == Mode::Grabbed) {
    enterMode(Mode::Ready);
    Serial.println("released (simulated), power still on");
  } else {
    Serial.println("not gripping");
  }
}

void doStatus() {
  Serial.printf("state: %s%s\n", modeName(ui.mode), ui.demo ? " (demo)" : "");
  Serial.printf("servo power: %s\n", ui.servoPowered ? "ON" : "OFF");
  Serial.println("motion: LOCKED (PWM held low, grip is simulated)");
  if (ui.mode == Mode::Gripping) Serial.printf("grip: %d%%\n", (int)(ui.gripProgress * 100));
  if (ui.mode == Mode::Fault) Serial.printf("fault: %s\n", ui.faultReason);
  Serial.printf("current: %.2f A (uncalibrated, trip %s)\n", readCurrentA(),
                CURRENT_TRIP_ENABLED ? "on" : "off");
  Serial.printf("servo pot: %d mV\n", readPotMv());
  Serial.printf("frame: %.1f ms (screen + ring)\n", frameUs / 1000.0f);
}

void doDemo() {
  if (ui.demo) {
    stopDemo();
    return;
  }
  if (ui.servoPowered || ui.mode == Mode::Fault) {
    Serial.println("send 'disable' first: demo runs with servo power off");
    return;
  }
  ui.demo = true;
  demoStep = 0;
  demoStepMs = millis();
  ui.faultReason = "demo";
  Serial.println("demo on: every screen in turn, servo power stays off. Send 'demo' to stop.");
}

void printHelp() {
  Serial.println(
      "commands:\n"
      "  enable   servo power on (no movement)\n"
      "  disable  servo power off, cancel the grip, clear a fault\n"
      "  grip     simulated grip (needs power on)\n"
      "  ungrip   release the simulated grip, power stays on\n"
      "  status   state, power, current and pot readings\n"
      "  demo     show every animation in turn (power stays off)\n"
      "  help     this list\n"
      "button: short press = power on/off, hold = grip/ungrip");
}

void runCommand(const char* cmd) {
  if (!strcmp(cmd, "enable")) doEnable();
  else if (!strcmp(cmd, "disable")) doDisable();
  else if (!strcmp(cmd, "grip")) doGrip();
  else if (!strcmp(cmd, "ungrip")) doUngrip();
  else if (!strcmp(cmd, "status")) doStatus();
  else if (!strcmp(cmd, "demo")) doDemo();
  else if (!strcmp(cmd, "help")) printHelp();
  else Serial.printf("unknown command '%s' (type help)\n", cmd);
}

// ---- inputs -----------------------------------------------------------------------

struct Button {
  bool raw = false, pressed = false, longDone = false;
  uint32_t rawChangedMs = 0, pressedMs = 0;
} button;

void onShortPress() {
  if (ui.demo) stopDemo();
  else if (ui.servoPowered || ui.mode == Mode::Fault) doDisable();
  else doEnable();
}

void onLongPress() {
  if (ui.mode == Mode::Ready) doGrip();
  else if (ui.mode == Mode::Gripping || ui.mode == Mode::Grabbed) doUngrip();
}

void pollButton(uint32_t now) {
  bool raw = digitalRead(PIN_BUTTON) == LOW;
  if (raw != button.raw) {
    button.raw = raw;
    button.rawChangedMs = now;
  }
  if (raw != button.pressed && now - button.rawChangedMs >= DEBOUNCE_MS) {
    button.pressed = raw;
    if (raw) {
      button.pressedMs = now;
      button.longDone = false;
    } else if (!button.longDone) {
      onShortPress();  // acts on release, so a hold is not also a press
    }
  }
  if (button.pressed && !button.longDone && now - button.pressedMs >= LONG_PRESS_MS) {
    button.longDone = true;
    onLongPress();
  }
}

// A command runs when Enter is pressed.
void pollSerial() {
  static String line;
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n') {
      line.trim();
      line.toLowerCase();
      if (line.length() > 0) runCommand(line.c_str());
      line = "";
    } else if (line.length() < SERIAL_MAX_LEN) {
      line += c;
    }
  }
}

// ---- timed behaviour --------------------------------------------------------------

void updateGrip(uint32_t now) {
  if (ui.mode != Mode::Gripping) return;
  ui.gripProgress = fminf(1.0f, (now - gripStartMs) / (float)GRIP_SIM_MS);
  if (ui.gripProgress >= 1.0f) enterMode(Mode::Grabbed);
}

void updateDemo(uint32_t now) {
  if (!ui.demo || now - demoStepMs < DEMO_MS[demoStep]) return;
  demoStep = (demoStep + 1) % (int)(sizeof DEMO_STEPS / sizeof DEMO_STEPS[0]);
  demoStepMs = now;
  enterMode(DEMO_STEPS[demoStep]);
}

void updateCurrentTrip(uint32_t now) {
  if (!CURRENT_TRIP_ENABLED || !ui.servoPowered) return;
  if (fabsf(readCurrentA()) < CURRENT_TRIP_A) {
    overCurrentSinceMs = 0;
  } else if (overCurrentSinceMs == 0) {
    overCurrentSinceMs = now;
  } else if (now - overCurrentSinceMs >= CURRENT_TRIP_MS) {
    setServoPower(false);
    ui.faultReason = "over-current";
    enterMode(Mode::Fault);
    Serial.println("FAULT: over-current, servo power cut");
  }
}

// ---- output -------------------------------------------------------------------------

void showFrame(uint32_t now) {
  uint32_t startUs = micros();
  RGBf ring[LED_COUNT];
  ringRender(ui, now, ring);

  for (int i = 0; i < LED_COUNT; i++) {
    auto level = [](float v) { return (uint8_t)(powf(clamp01(v), 1.6f) * 255.0f * LED_BRIGHTNESS + 0.5f); };
    int phys = ((LED_RING_REVERSE ? LED_COUNT - i : i) + LED_RING_OFFSET) % LED_COUNT;
    leds.setPixelColor(phys, level(ring[i].r), level(ring[i].g), level(ring[i].b));
  }
  leds.show();

  uiRender(canvas, ui, now, ring);
  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), UI_W, UI_H);
  frameUs = micros() - startUs;

  if (ui.mode == Mode::Boot) {  // fade the backlight in
    float k = clamp01((now - ui.modeSinceMs) / 500.0f);
    ledcWrite(BACKLIGHT_CHANNEL, (uint32_t)(LCD_BACKLIGHT * k * k));
  }
}

// ---- setup and loop -------------------------------------------------------------------

void setup() {
  pinMode(PIN_SERVO_EN, OUTPUT);
  digitalWrite(PIN_SERVO_EN, LOW);  // servo power off at boot
  pinMode(PIN_SERVO_PWM, OUTPUT);
  digitalWrite(PIN_SERVO_PWM, LOW);  // motion locked
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  Serial.begin(115200);
  buzzer::begin();

  ledcSetup(BACKLIGHT_CHANNEL, 5000, 8);
  ledcAttachPin(PIN_LCD_BL, BACKLIGHT_CHANNEL);
  ledcWrite(BACKLIGHT_CHANNEL, 0);

#if LCD_HARDWARE_SPI
  SPI.begin(PIN_LCD_SCK, -1, PIN_LCD_MOSI, PIN_LCD_CS);  // before initR, so it keeps these pins
#endif
  tft.initR(INITR_MINI160x80);
#if LCD_HARDWARE_SPI
  tft.setSPISpeed(LCD_SPI_HZ);
#endif
  tft.setRotation(LCD_ROTATION);
  tft.invertDisplay(LCD_INVERT);
  tft.fillScreen(ST77XX_BLACK);

  leds.begin();
  leds.clear();
  leds.show();

  analogReadResolution(12);
  float sum = 0;
  for (int i = 0; i < 32; i++) sum += analogReadMilliVolts(PIN_I_SENSE);
  isenseZeroMv = sum / 32;  // servo is off, so this is 0 A

  ui.mode = Mode::Boot;
  ui.modeSinceMs = millis();
  Serial.println("\ngripper wrist firmware: servo power OFF, motion locked");
  printHelp();
}

void loop() {
  static uint32_t lastFrameMs = 0;
  uint32_t now = millis();

  pollButton(now);
  pollSerial();
  if (ui.mode == Mode::Boot && now - ui.modeSinceMs >= BOOT_MS) enterMode(Mode::Off);
  updateGrip(now);
  updateDemo(now);
  updateCurrentTrip(now);
  buzzer::update(now);

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    showFrame(now);
  }
}
