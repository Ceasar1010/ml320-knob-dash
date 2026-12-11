#pragma once
// Knob and touch input, turned into simple events.
#include <Arduino.h>
class LGFX;

// Touch gives TAP / HOLD. A firm press that clicks the knob switch gives CLICK /
// CLICK_HOLD instead, and a second click soon after gives DCLICK.
enum EvType : uint8_t { EV_ROT, EV_TAP, EV_HOLD, EV_CLICK, EV_CLICK_HOLD, EV_DCLICK };
struct Event { EvType type; int8_t dir; };

void inputBegin(LGFX* lcd);
void inputTask();                    // call every loop()
bool inputNext(Event& e);            // pops the next event, false if none
void inputInject(EvType t, int8_t dir = 0);  // from the serial monitor
bool inputPressing(uint32_t& sinceMs);       // finger down (for the hold ring)
