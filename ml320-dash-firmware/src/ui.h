#pragma once
// Screens and behaviour, ported from the browser simulator.
#include "display.hpp"
#include "input.h"

void uiBegin(LGFX* lcd, LGFX_Sprite* spr);
void uiEvent(const Event& e);
// Runs timers (boot, idle-off, four-tap off, no-CAN sleep).
// Returns true when it is time to go into deep sleep.
bool uiUpdate();
void uiDraw();
void uiDemoSleep();   // demo mode stands in for deep sleep with a dark screen
void uiStartScan(bool tool);   // car scan (false) or scan-tool recording (true)
