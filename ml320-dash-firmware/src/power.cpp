#include "power.h"
#include "config.h"
#include "obd.h"
#include <esp_sleep.h>
#include "driver/rtc_io.h"
#include "driver/gpio.h"

static void armAndSleep() {
#if LCD_BL >= 0
  pinMode(LCD_BL, OUTPUT);              // keep the backlight dark while asleep
  digitalWrite(LCD_BL, LOW);
  gpio_hold_en((gpio_num_t)LCD_BL);
#endif
#if BOARD_PWR_EN >= 0
  pinMode(BOARD_PWR_EN, OUTPUT);        // screen and touch power off while asleep
  digitalWrite(BOARD_PWR_EN, LOW);
  gpio_hold_en((gpio_num_t)BOARD_PWR_EN);
#endif
  gpio_deep_sleep_hold_en();            // keeps held pins (backlight, CAN power) as set
  esp_sleep_enable_timer_wakeup((uint64_t)PROBE_INTERVAL_S * 1000000ULL);
#if CAN_PWR < 0 && CAN_RX >= 0
  if (rtc_gpio_is_valid_gpio((gpio_num_t)CAN_RX)) esp_sleep_enable_ext0_wakeup((gpio_num_t)CAN_RX, 0);
#endif
  Serial.flush();
  esp_deep_sleep_start();
}

void powerWakeCheck() {
#if !DEMO_MODE
  esp_sleep_wakeup_cause_t c = esp_sleep_get_wakeup_cause();
  if (c != ESP_SLEEP_WAKEUP_TIMER && c != ESP_SLEEP_WAKEUP_EXT0) return;  // normal power-up
  if (obdProbe(PROBE_LISTEN_MS)) { Serial.println("[power] car answered, starting up"); return; }
  obdEnd();
  armAndSleep();
#endif
}

void powerSleep(LGFX* lcd) {
  Serial.println("[power] going to deep sleep");
  if (lcd) { lcd->setBrightness(0); lcd->sleep(); }
  obdEnd();
  armAndSleep();
}
