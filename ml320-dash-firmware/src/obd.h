#pragma once
// OBD-II over CAN (ISO 15765-4, 11-bit IDs, 500 kbit/s) using the
// ESP32-S3's built-in TWAI controller and an SN65HVD230 transceiver.
#include "data.h"

void obdBegin();                 // power the CAN module, start the driver
void obdEnd();                   // stop the driver, power the module off
void obdTask();                  // call every loop(): sends requests, reads replies
void obdSetFocus(GaugeId g);     // poll the gauge on screen more often
void obdReadCodesSoon();         // re-read trouble codes on the next cycle
void obdClearCodes();
int8_t obdClearResult();         // after a clear: 1 cleared, -1 refused, -2 no reply, 0 nothing new            // mode 04: clears codes and the light
bool obdProbe(uint32_t listenMs);// one-shot "is the car awake?" check after a wake-up
bool canActive();                // a reply arrived within NO_CAN_MS
bool obdGaugeSupported(GaugeId g); // false if the ECU said it lacks that PID
