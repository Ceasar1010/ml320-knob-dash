#pragma once
// =====================================================================
//  config.h - everything specific to YOUR board and wiring lives here.
//  Fill in the pins from your display board's schematic or the
//  maker's example code, then set PINS_CONFIRMED to 1.
// =====================================================================

// ---- Mode ------------------------------------------------------------
// 1 = no car needed: shows simulated data so you can test the screen,
//     knob and touch on the bench. 0 = real OBD-II over CAN.
#define DEMO_MODE 1

// Set to 1 once every pin below matches your board.
#define PINS_CONFIRMED 0

// ---- Round display (GC9A01, 240x240, SPI) -----------------------------
#define LCD_SCLK   -1
#define LCD_MOSI   -1
#define LCD_DC     -1
#define LCD_CS     -1
#define LCD_RST    -1
#define LCD_BL     -1     // backlight (PWM)
#define LCD_INVERT true   // GC9A01 panels are usually inverted

// ---- Touch (CST816S / CST816D, I2C) ------------------------------------
#define TP_SDA     -1
#define TP_SCL     -1
#define TP_INT     -1
#define TP_RST     -1
#define TP_ADDR    0x15

// ---- Rotary knob (quadrature encoder) ----------------------------------
#define ENC_A      -1
#define ENC_B      -1
#define ENC_STEPS_PER_DETENT 4   // try 2 if one click moves two pages
#define ENC_REVERSE 0            // 1 if turning right goes backwards

// ---- Board power latch -------------------------------------------------
// Some knob boards need a GPIO held high to keep the screen powered.
// Leave -1 if yours does not.
#define BOARD_PWR_EN -1

// ---- CAN module (SN65HVD230) -------------------------------------------
// Use two free GPIOs from the side header (the UART TX/RX pins work).
#define CAN_TX     -1     // to module CTX
#define CAN_RX     -1     // to module CRX
// If the module's 3V3 pin is wired to a GPIO (saves ~10 mA when parked),
// put that GPIO here. Leave -1 if the module is on the 3.3V rail.
#define CAN_PWR    -1

// ---- Power behaviour ---------------------------------------------------
#define NO_CAN_MS        3000    // no ECU reply this long = car is off
#define MANUAL_OFF_QUIET_MS 60000 // four-tap off: bus quiet this long, then deep sleep
#define PROBE_INTERVAL_S 10      // deep sleep: wake this often to check the car
#define PROBE_LISTEN_MS  400     // how long each check listens for a reply
#define HOLD_MS          700     // press this long = hold
#define MULTITAP_MS      1500    // four taps within this window = power off

#if !PINS_CONFIRMED && !defined(COMPILE_CHECK)
#error "Fill in your board's pins in include/config.h, then set PINS_CONFIRMED to 1."
#endif
