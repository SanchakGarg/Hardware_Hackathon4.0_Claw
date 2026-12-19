// Gripper wrist board firmware (Glyph S3 Lucid).
//
// - The button, the serial commands and the web page switch servo power
//   (GPIO8) and move the MG995 (GPIO1, 50 Hz) between its open (min) and
//   closed (max) pulse widths, which are set on the web page and kept in flash.
// - The ACS712 servo current is read every millisecond and averaged over each
//   20 ms servo frame. It is graphed on the web page and cuts servo power if it
//   stays above the trip level.
// - The board makes an open Wi-Fi network with the control page at 192.168.4.1.
// - The LCD and the 16-LED ring animate the state; the buzzer marks a grab,
//   a release and a fault.

#include <Adafruit_GFX.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_ST7735.h>
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <stdarg.h>

#include "app.h"
#include "buzzer.h"
#include "config.h"
#include "lcd_ui.h"
#include "model.h"
#include "ring_fx.h"
#include "web.h"

#if LCD_HARDWARE_SPI
Adafruit_ST7735 tft(&SPI, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST);
#else
Adafruit_ST7735 tft(PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_MOSI, PIN_LCD_SCK, PIN_LCD_RST);
#endif
GFXcanvas16 canvas(UI_W, UI_H);
Adafruit_NeoPixel leds(LED_COUNT, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);
UiModel ui;
Preferences prefs;

constexpr uint8_t SERVO_CHANNEL = 0;      // LEDC timer 0, 50 Hz
constexpr uint8_t BACKLIGHT_CHANNEL = 4;  // LEDC timer 2 (the buzzer has timer 1)
constexpr uint32_t SERVO_PERIOD_US = 20000;
constexpr uint8_t SERVO_BITS = 14;

// Settings kept in flash.
int minUs = SERVO_MIN_US, maxUs = SERVO_MAX_US;
float tripA = CURRENT_TRIP_A;

// Servo position: 0 open (min), 1 closed (max). After a reset the firmware
// can't know where the servo is, so it assumes open.
float pos = 0, target = 0;

uint32_t overCurrentSinceMs = 0;
uint32_t frameUs = 0;  // time to draw and send the last frame

// Current samples, written by sampleTask on the other core.
float isenseZeroMv = 1700;  // ACS712 output at 0 A, measured at boot
volatile float samples[SAMPLE_COUNT];
volatile uint32_t sampleSeq = 0;  // samples taken so far
volatile float latestA = 0, latestPotMv = 0;

// Demo: cycles every screen with servo power left off.
const Mode DEMO_STEPS[] = {Mode::Off, Mode::Ready, Mode::Gripping, Mode::Grabbed, Mode::Opening, Mode::Fault};
const uint32_t DEMO_MS[] = {3000, 3000, 3000, 3500, 2500, 3000};
int demoStep = 0;
uint32_t demoStepMs = 0;

char replyBuf[112];
const char* reply(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(replyBuf, sizeof replyBuf, fmt, args);
  va_end(args);
  return replyBuf;
}

// ---- servo ----------------------------------------------------------------------

int servoUs() { return (int)lroundf(minUs + (maxUs - minUs) * pos); }

// Pulses only while the servo is powered; otherwise the pin idles low.
void writeServo() {
  uint32_t duty = ui.servoPowered ? (uint32_t)servoUs() * (1u << SERVO_BITS) / SERVO_PERIOD_US : 0;
  ledcWrite(SERVO_CHANNEL, duty);
}

void setServoPower(bool on) {
  overCurrentSinceMs = 0;
  if (on) {
    digitalWrite(PIN_SERVO_EN, HIGH);
    ui.servoPowered = true;
    writeServo();
  } else {
    ui.servoPowered = false;
    writeServo();
    digitalWrite(PIN_SERVO_EN, LOW);
    target = pos;  // stop where it is
  }
}

// ---- state ------------------------------------------------------------------------

void enterMode(Mode m) {
  Mode prev = ui.mode;
  if (prev == m) return;
  ui.mode = m;
  ui.modeSinceMs = millis();
  if (ui.demo) return;  // demo is silent
  if (m == Mode::Fault) buzzer::play(buzzer::FAULT);
  else if (m == Mode::Grabbed && prev == Mode::Gripping) buzzer::play(buzzer::GRABBED);
  else if (m == Mode::Ready && prev == Mode::Opening) buzzer::play(buzzer::RELEASED);
}

// The mode for a powered servo that isn't moving.
Mode restingMode() { return pos >= 1.0f ? Mode::Grabbed : Mode::Ready; }

void stopDemo() {
  if (!ui.demo) return;
  ui.demo = false;
  ui.faultReason = "";
  ui.mode = Mode::Boot;  // forces enterMode to restart the Off screen
  enterMode(Mode::Off);
}

// ---- actions (from the button, serial or the web page) -----------------------------

const char* doEnable() {
  stopDemo();
  if (ui.servoPowered) return "Servo is already on";
  setServoPower(true);
  ui.faultReason = "";
  enterMode(restingMode());
  return reply("Servo on, holding %d us", servoUs());
}

const char* doDisable() {
  stopDemo();
  bool was = ui.servoPowered || ui.mode == Mode::Fault;
  setServoPower(false);
  ui.faultReason = "";
  enterMode(Mode::Off);
  return was ? "Servo off" : "Servo is already off";
}

const char* doGrip() {
  stopDemo();
  if (!ui.servoPowered) return "Servo is off: turn it on first";
  if (pos >= 1.0f) return "Already closed";
  target = 1;
  enterMode(Mode::Gripping);
  return reply("Gripping: moving to %d us", maxUs);
}

// Works from any state: it turns the servo on if needed, so a stalled grip
// can be opened after a fault.
const char* doUngrip() {
  stopDemo();
  if (pos <= 0.0f) return "Already open";
  if (!ui.servoPowered) {
    setServoPower(true);
    ui.faultReason = "";
  }
  target = 0;
  enterMode(Mode::Opening);
  return reply("Opening: moving to %d us", minUs);
}

const char* doDemo() {
  if (ui.demo) {
    stopDemo();
    return "Demo off";
  }
  if (ui.servoPowered || ui.mode == Mode::Fault) return "Turn the servo off first: the demo runs with it off";
  ui.demo = true;
  demoStep = 0;
  demoStepMs = millis();
  ui.faultReason = "demo";
  return "Demo on: servo power stays off. Send demo again to stop";
}

void doStatus() {
  Serial.printf("state: %s%s\n", modeName(ui.mode), ui.demo ? " (demo)" : "");
  Serial.printf("servo: %s, %d us (%d%% closed)\n", ui.servoPowered ? "ON" : "OFF", servoUs(),
                (int)lroundf(pos * 100));
  Serial.printf("range: open %d us, closed %d us\n", minUs, maxUs);
  if (ui.mode == Mode::Fault) Serial.printf("fault: %s\n", ui.faultReason);
  if (tripA > 0) Serial.printf("current: %.2f A (trip %.2f A)\n", (float)latestA, tripA);
  else Serial.printf("current: %.2f A (trip off)\n", (float)latestA);
  Serial.printf("servo pot: %d mV\n", (int)latestPotMv);
  Serial.printf("wifi: %s, %d connected, http://192.168.4.1\n", WIFI_SSID, webClients());
  Serial.printf("frame: %.1f ms (screen + ring)\n", frameUs / 1000.0f);
}

void printHelp() {
  Serial.printf(
      "commands:\n"
      "  enable   servo power on; it holds its position\n"
      "  disable  servo power off, stop moving, clear a fault\n"
      "  grip     close to the max position (needs power on)\n"
      "  ungrip   open to the min position (turns power on if needed)\n"
      "  status   state, position, current, Wi-Fi\n"
      "  demo     show every animation in turn (power stays off)\n"
      "  help     this list\n"
      "button: short press = power on/off, hold = grip/release\n"
      "web page: join Wi-Fi '%s', open http://192.168.4.1\n",
      WIFI_SSID);
}

const char* appCommand(const char* cmd) {
  if (!strcmp(cmd, "enable")) return doEnable();
  if (!strcmp(cmd, "disable")) return doDisable();
  if (!strcmp(cmd, "grip")) return doGrip();
  if (!strcmp(cmd, "ungrip")) return doUngrip();
  if (!strcmp(cmd, "demo")) return doDemo();
  if (!strcmp(cmd, "status")) {
    doStatus();
    return "";
  }
  if (!strcmp(cmd, "help")) {
    printHelp();
    return "";
  }
  return reply("Unknown command '%s' (type help)", cmd);
}

const char* appSetServo(int newMin, int newMax, float newTrip) {
  minUs = constrain(newMin, SERVO_LIMIT_LO_US, SERVO_LIMIT_HI_US);
  maxUs = constrain(newMax, SERVO_LIMIT_LO_US, SERVO_LIMIT_HI_US);
  tripA = constrain(newTrip, 0.0f, 5.0f);
  prefs.putInt("min", minUs);
  prefs.putInt("max", maxUs);
  prefs.putFloat("trip", tripA);
  overCurrentSinceMs = 0;
  writeServo();  // a servo resting at either end moves to the new value
  return reply("Saved: open %d us, closed %d us, trip %.2f A", minUs, maxUs, tripA);
}

void appStateJson(String& out, uint32_t since) {
  uint32_t seq = sampleSeq;
  uint32_t n = since <= seq ? seq - since : seq;  // the board restarted: send all
  if (n > SAMPLES_SHOWN) n = SAMPLES_SHOWN;

  char buf[400];
  snprintf(buf, sizeof buf,
           "{\"mode\":\"%s\",\"demo\":%s,\"power\":%s,\"pos\":%.3f,\"anim\":%.3f,\"us\":%d,"
           "\"min\":%d,\"max\":%d,\"lo\":%d,\"hi\":%d,\"trip\":%.2f,\"a\":%.3f,\"pot\":%d,"
           "\"fault\":\"%s\",\"clients\":%d,\"up\":%lu,\"seq\":%lu,\"dt\":%lu,\"s\":[",
           modeName(ui.mode), ui.demo ? "true" : "false", ui.servoPowered ? "true" : "false", pos,
           ui.gripProgress, servoUs(), minUs, maxUs, SERVO_LIMIT_LO_US, SERVO_LIMIT_HI_US, tripA,
           (float)latestA, (int)latestPotMv, ui.faultReason, webClients(),
           (unsigned long)(millis() / 1000), (unsigned long)seq, (unsigned long)SAMPLE_MS);
  out.reserve(strlen(buf) + n * 7 + 4);
  out = buf;
  for (uint32_t i = seq - n; i < seq; i++) {
    snprintf(buf, 16, i == seq - n ? "%.3f" : ",%.3f", (float)samples[i % SAMPLE_COUNT]);
    out += buf;
  }
  out += "]}";
}

// ---- inputs -----------------------------------------------------------------------

struct Button {
  bool raw = false, pressed = false, longDone = false;
  uint32_t rawChangedMs = 0, pressedMs = 0;
} button;

void say(const char* text) {
  if (*text) Serial.println(text);
}

void onShortPress() {
  if (ui.demo) say(doDemo());  // stops it
  else if (ui.servoPowered || ui.mode == Mode::Fault) say(doDisable());
  else say(doEnable());
}

void onLongPress() {
  if (ui.mode == Mode::Ready || ui.mode == Mode::Opening) say(doGrip());
  else say(doUngrip());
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
      if (line.length() > 0) say(appCommand(line.c_str()));
      line = "";
    } else if (line.length() < SERIAL_MAX_LEN) {
      line += c;
    }
  }
}

// Reads the ACS712 every millisecond and stores the average of each 20 ms
// servo frame (an analog servo draws its current in bursts after each pulse).
void sampleTask(void*) {
  TickType_t wake = xTaskGetTickCount();
  uint32_t sumMv = 0, n = 0;
  for (;;) {
    sumMv += analogReadMilliVolts(PIN_I_SENSE);
    if (++n == SAMPLE_MS) {
      float a = (sumMv / (float)n - isenseZeroMv) / ISENSE_MV_PER_A;
      samples[sampleSeq % SAMPLE_COUNT] = a;
      latestA = a;
      latestPotMv = analogReadMilliVolts(PIN_POT_FB) * 2.0f;  // undo the 10k/10k divider
      sampleSeq = sampleSeq + 1;
      sumMv = 0;
      n = 0;
    }
    vTaskDelayUntil(&wake, 1);  // 1 tick = 1 ms
  }
}

// ---- timed behaviour --------------------------------------------------------------

void updateMotion(uint32_t now) {
  static uint32_t lastMs = now;
  uint32_t dt = now - lastMs;
  lastMs = now;
  if (ui.demo) return;
  ui.gripProgress = pos;
  if (!ui.servoPowered || pos == target) return;
  float step = dt / (float)MOVE_MS;
  pos = target > pos ? fminf(target, pos + step) : fmaxf(target, pos - step);
  ui.gripProgress = pos;
  writeServo();
  if (pos == target) enterMode(restingMode());
}

void updateDemo(uint32_t now) {
  if (!ui.demo) return;
  if (now - demoStepMs >= DEMO_MS[demoStep]) {
    demoStep = (demoStep + 1) % (int)(sizeof DEMO_STEPS / sizeof DEMO_STEPS[0]);
    demoStepMs = now;
    enterMode(DEMO_STEPS[demoStep]);
  }
  float k = clamp01((now - demoStepMs) / (float)DEMO_MS[demoStep]);
  switch (DEMO_STEPS[demoStep]) {
    case Mode::Gripping: ui.gripProgress = k; break;
    case Mode::Grabbed: ui.gripProgress = 1; break;
    case Mode::Opening: ui.gripProgress = 1 - k; break;
    default: ui.gripProgress = 0; break;
  }
}

void updateCurrentTrip(uint32_t now) {
  if (tripA <= 0 || !ui.servoPowered || fabsf(latestA) < tripA) {
    overCurrentSinceMs = 0;
  } else if (overCurrentSinceMs == 0) {
    overCurrentSinceMs = now ? now : 1;
  } else if (now - overCurrentSinceMs >= CURRENT_TRIP_MS) {
    float a = latestA;
    bool closing = ui.mode == Mode::Gripping || ui.mode == Mode::Grabbed;
    bool opening = ui.mode == Mode::Opening;
    setServoPower(false);
    if (closing) {
      // The fingers have closed on the object and can't go further: that stall
      // is the grab. Power off; the worm holds the grip.
      ui.faultReason = "";
      enterMode(Mode::Grabbed);
      Serial.printf("GRABBED: fingers stalled at %.2f A, %d%% closed; servo off, the worm holds the grip\n", a,
                    (int)lroundf(pos * 100));
    } else {
      ui.faultReason = opening ? "stuck while opening" : "over-current";
      enterMode(Mode::Fault);
      Serial.printf("FAULT: %s, %.2f A for %lu ms, servo power cut\n", ui.faultReason, a,
                    (unsigned long)CURRENT_TRIP_MS);
    }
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
  digitalWrite(PIN_SERVO_PWM, LOW);
  ledcSetup(SERVO_CHANNEL, 1000000 / SERVO_PERIOD_US, SERVO_BITS);
  ledcAttachPin(PIN_SERVO_PWM, SERVO_CHANNEL);
  ledcWrite(SERVO_CHANNEL, 0);  // no pulses until power is on
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  Serial.begin(115200);
  buzzer::begin();

  prefs.begin("gripper", false);
  minUs = constrain(prefs.getInt("min", SERVO_MIN_US), SERVO_LIMIT_LO_US, SERVO_LIMIT_HI_US);
  maxUs = constrain(prefs.getInt("max", SERVO_MAX_US), SERVO_LIMIT_LO_US, SERVO_LIMIT_HI_US);
  tripA = constrain(prefs.getFloat("trip", CURRENT_TRIP_A), 0.0f, 5.0f);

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
  for (int i = 0; i < 64; i++) sum += analogReadMilliVolts(PIN_I_SENSE);
  isenseZeroMv = sum / 64;  // servo is off, so this is 0 A
  xTaskCreatePinnedToCore(sampleTask, "isense", 3072, nullptr, 1, nullptr, 0);

  webBegin();

  ui.mode = Mode::Boot;
  ui.modeSinceMs = millis();
  Serial.printf("\ngripper wrist firmware: servo off, range %d-%d us, trip %.2f A\n", minUs, maxUs, tripA);
  printHelp();
}

void loop() {
  static uint32_t lastFrameMs = 0, lastWifiMs = 0;
  uint32_t now = millis();

  pollButton(now);
  pollSerial();
  webPoll();
  if (ui.mode == Mode::Boot && now - ui.modeSinceMs >= BOOT_MS) enterMode(Mode::Off);
  ui.currentA = latestA;
  updateMotion(now);
  updateDemo(now);
  updateCurrentTrip(now);
  buzzer::update(now);

  if (now - lastWifiMs >= 500) {
    lastWifiMs = now;
    ui.wifiClient = webClients() > 0;
  }
  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    showFrame(now);
  }
}
