// ML320 CDI knob dash
// Round ESP32-S3 knob display + SN65HVD230 CAN module on the OBD-II port.
#include <Arduino.h>
#include "driver/gpio.h"
#include "config.h"
#include "display.hpp"
#include "data.h"
#include "obd.h"
#include "input.h"
#include "ui.h"
#include "power.h"
#include "scan.h"
#include "cam.h"
#if DEMO_MODE
#include "demo.h"
#endif

static LGFX lcd;
static LGFX_Sprite spr(&lcd);

void setup() {
  Serial.begin(115200);
#if POWER_LED >= 0
  pinMode(POWER_LED, OUTPUT);
  digitalWrite(POWER_LED, HIGH);      // LED off
#endif
  settingsLoad();

#if DEMO_MODE
  demoBegin();
#else
  powerWakeCheck();   // after a sleep check-in: back to sleep if the car is off
  obdBegin();
#endif

  // Screen power on only once we're staying awake, so the 10 s sleep
  // check-ins don't power the panel.
#if BOARD_PWR_EN >= 0
  gpio_hold_dis((gpio_num_t)BOARD_PWR_EN);
  pinMode(BOARD_PWR_EN, OUTPUT);
  digitalWrite(BOARD_PWR_EN, HIGH);
  delay(20);
#endif

#if LCD_BL >= 0
  gpio_hold_dis((gpio_num_t)LCD_BL);
#endif
  lcd.init();
  lcd.setBrightness(0);
  lcd.fillScreen(0);
  spr.setColorDepth(16);
  if (!spr.createSprite(240, 240)) {    // 112 KB; fall back to PSRAM if needed
    spr.setPsram(true);
    spr.createSprite(240, 240);
  }
  inputBegin(&lcd);
  uiBegin(&lcd, &spr);
  camBegin();
  Serial.println("Knob dash ready. Serial keys: a/d turn, t tap, h hold; S scan, R record tool, X stop, L list, F dump files; c camera test.");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'a': inputInject(EV_ROT, -1); break;
      case 'd': inputInject(EV_ROT, 1); break;
      case 't': inputInject(EV_TAP); break;
      case 'h': inputInject(EV_HOLD); break;
      case 'n': inputInject(EV_CLICK); break;         // knob click
      case 'N': inputInject(EV_CLICK_HOLD); break;    // knob click held
      case 'v': inputInject(EV_CLICK); inputInject(EV_DCLICK); break;  // double click
      // Car scan (see scan.h). Upper case so they never clash with demo keys.
      case 'S': uiStartScan(false); break;   // listen 60 s, then ask the standard questions
      case 'R': uiStartScan(true); break;    // record a scan tool, until X
      case 'X': scanStop(); break;
      case 'L': scanListFiles(); break;
      case 'F': scanDumpSerial(); break;     // print the saved files
      case 'c': camDemoToggle(); break;      // rear camera test picture, as if reversing
      default:
#if DEMO_MODE
        demoKey(c);
#endif
        break;
    }
  }

#if DEMO_MODE
  demoTask();
#else
  obdTask();
#endif

  inputTask();
  Event e;
  while (inputNext(e)) uiEvent(e);

  if (uiUpdate()) {
#if DEMO_MODE
    uiDemoSleep();
#else
    powerSleep(&lcd);
#endif
  }
  uiDraw();
}
