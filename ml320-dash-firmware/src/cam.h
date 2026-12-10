#pragma once
// Rear camera receiver. The camera (rearcam-firmware) powers up with the
// reverse lights and makes its own Wi-Fi network; the dash joins it, reads
// JPEG frames, and the UI switches to the camera view while they arrive.
#include "display.hpp"

void camBegin();                  // starts the receiver task (Wi-Fi only if the setting is on)
void camSetEnabled(bool on);      // follows Settings > Rear camera
bool camLive();                   // a frame arrived recently (camera is on)
void camDraw(LGFX_Sprite* s);     // draws the newest frame full screen
void camDemoToggle();             // bench test: shows a test picture as if reversing
