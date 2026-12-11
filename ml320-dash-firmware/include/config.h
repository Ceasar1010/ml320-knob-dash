#pragma once
// =====================================================================
//  config.h - everything specific to YOUR board and wiring lives here.
//  Board: Elecrow CrowPanel 1.28" HMI ESP32 Rotary Display
//  (silkscreen "ESP32 Display 1.28 V1.1"; ESP32-S3R8, 16 MB flash,
//  8 MB OPI PSRAM). Pins below are from Elecrow's own example code.
// =====================================================================

// ---- Mode ------------------------------------------------------------
// 1 = no car needed: shows simulated data so you can test the screen,
//     knob and touch on the bench. 0 = real OBD-II over CAN.
#define DEMO_MODE 1

// Set to 1 once every pin below matches your board.
#define PINS_CONFIRMED 1

// ---- Round display (GC9A01, 240x240, SPI) -----------------------------
#define LCD_SCLK   10
#define LCD_MOSI   11
#define LCD_DC     3
#define LCD_CS     9
#define LCD_RST    14
#define LCD_BL     46     // backlight (PWM)
#define LCD_INVERT true   // GC9A01 panels are usually inverted

// ---- Touch (CST816S / CST816D, I2C) ------------------------------------
#define TP_SDA     6
#define TP_SCL     7
#define TP_INT     5
#define TP_RST     13
#define TP_ADDR    0x15

// ---- Rotary knob (quadrature encoder) ----------------------------------
#define ENC_A      45
#define ENC_B      42
// Pressing the knob: tap and hold, same as touching the screen. -1 = none.
#define KNOB_BTN   41
#define ENC_STEPS_PER_DETENT 4   // try 2 if one click moves two pages
#define ENC_REVERSE 0            // 1 if turning right goes backwards

// ---- Board power latch -------------------------------------------------
// GPIO1 switches power to the screen and touch chip (high = on).
#define BOARD_PWR_EN 1
// Red power LED on the board, lit when LOW. Kept off so it doesn't glow
// in the cabin at night. -1 = leave it alone.
#define POWER_LED  40

// ---- CAN module (SN65HVD230) -------------------------------------------
// Wired to the 4-pin UART plug (GND, 5V, TX, RX).
#define CAN_TX     43     // UART plug "TX" -> module CTX
#define CAN_RX     44     // UART plug "RX" -> module CRX
// GPIO2 switches the 5V pin on the UART and I2C plugs (high = on).
// The SN65HVD230 is a 3.3V chip, so feed that 5V through a small
// 3.3V regulator (e.g. AMS1117-3.3) to the module's 3V3 pin.
// Switching it also keeps the module off while the chip boots, so the
// boot messages the ESP32 prints on GPIO43 never reach the car's bus.
#define CAN_PWR    2

// ---- Power behaviour ---------------------------------------------------
#define NO_CAN_MS        3000    // no ECU reply this long = car is off
#define MANUAL_OFF_QUIET_MS 60000 // four-tap off: bus quiet this long, then deep sleep
#define PROBE_INTERVAL_S 10      // deep sleep: wake this often to check the car
#define PROBE_LISTEN_MS  400     // how long each check listens for a reply
#define HOLD_MS          700     // press this long = hold
#define MULTITAP_MS      1500    // four taps within this window = power off
#define DCLICK_MS        400     // two knob clicks within this = double click

#if !PINS_CONFIRMED && !defined(COMPILE_CHECK)
#error "Fill in your board's pins in include/config.h, then set PINS_CONFIRMED to 1."
#endif
