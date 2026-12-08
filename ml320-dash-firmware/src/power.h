#pragma once
// Deep sleep and wake-up checks.
//
// While asleep the ESP32 wakes every PROBE_INTERVAL_S seconds, powers the
// CAN module, asks the engine computer one question (mode 01 PID 00) and
// goes straight back to sleep if nothing answers. Many cars, likely
// including the W164, keep the OBD port's CAN quiet unless asked, so a
// short "are you awake?" check is more reliable than waiting for traffic.
// If the CAN module is on the 3.3V rail (CAN_PWR = -1) and CAN_RX is an
// RTC pin (GPIO 0-21), any bus traffic also wakes it immediately.
#include "display.hpp"

void powerWakeCheck();          // call first thing in setup()
void powerSleep(LGFX* lcd);     // never returns
