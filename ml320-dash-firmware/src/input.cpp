#include "input.h"
#include "config.h"
#include "display.hpp"
#include "driver/gpio.h"

static LGFX* L = nullptr;

// ---- Event queue ------------------------------------------------------
static Event q[16];
static uint8_t qHead = 0, qTail = 0;
void inputInject(EvType t, int8_t dir) {
  uint8_t n = (qHead + 1) % 16;
  if (n == qTail) return;              // full: drop
  q[qHead] = {t, dir};
  qHead = n;
}
bool inputNext(Event& e) {
  if (qTail == qHead) return false;
  e = q[qTail];
  qTail = (qTail + 1) % 16;
  return true;
}

// ---- Rotary encoder (interrupt-driven quadrature) -------------------------
static volatile int32_t encCount = 0;
static volatile uint8_t encState = 0;
static const int8_t QEM[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

static void IRAM_ATTR encIsr() {
  uint8_t s = (gpio_get_level((gpio_num_t)ENC_A) << 1) | gpio_get_level((gpio_num_t)ENC_B);
  encCount += QEM[(encState << 2) | s];
  encState = s;
}

// ---- Touch and knob click -------------------------------------------------
// Pressing hard enough to click the switch also touches the glass, so a press
// counts as a click if the switch closed at any time during it.
static bool down = false, holdFired = false, clicked = false;
static uint32_t downAt = 0, lastClickAt = 0;

void inputBegin(LGFX* lcd) {
  L = lcd;
#if ENC_A >= 0 && ENC_B >= 0
  pinMode(ENC_A, INPUT_PULLUP);
  pinMode(ENC_B, INPUT_PULLUP);
  encState = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  attachInterrupt(digitalPinToInterrupt(ENC_A), encIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_B), encIsr, CHANGE);
#endif
#if KNOB_BTN >= 0
  pinMode(KNOB_BTN, INPUT_PULLUP);
#endif
}

void inputTask() {
  // Knob: emit one event per detent.
  static int32_t used = 0;
  noInterrupts(); int32_t c = encCount; interrupts();
  while (c - used >= ENC_STEPS_PER_DETENT) { used += ENC_STEPS_PER_DETENT; inputInject(EV_ROT, ENC_REVERSE ? -1 : 1); }
  while (used - c >= ENC_STEPS_PER_DETENT) { used -= ENC_STEPS_PER_DETENT; inputInject(EV_ROT, ENC_REVERSE ? 1 : -1); }

  // Touch: tap on release, hold after HOLD_MS. Knob click: the same as click events.
  bool touch = false, btn = false;
  if (L) { int32_t x, y; touch = L->getTouch(&x, &y) > 0; }
#if KNOB_BTN >= 0
  btn = digitalRead(KNOB_BTN) == LOW;
#endif
  bool now = touch || btn;
  uint32_t t = millis();
  if (now && !down) { down = true; holdFired = false; clicked = false; downAt = t; }
  if (btn) clicked = true;
  if (now && down && !holdFired && t - downAt >= HOLD_MS) {
    holdFired = true;
    inputInject(clicked ? EV_CLICK_HOLD : EV_HOLD);
  }
  if (!now && down) {
    down = false;
    if (!holdFired && t - downAt > 20) {           // ignore glitches
      if (clicked) {
        bool dbl = lastClickAt && t - lastClickAt <= DCLICK_MS;
        inputInject(dbl ? EV_DCLICK : EV_CLICK);
        lastClickAt = dbl ? 0 : t;
      } else inputInject(EV_TAP);
    }
  }
}

bool inputPressing(uint32_t& since) {
  if (down && !holdFired) { since = downAt; return true; }
  return false;
}
