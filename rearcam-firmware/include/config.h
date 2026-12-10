#pragma once
// =====================================================================
//  config.h - rear camera board pins and picture settings.
//  Board: NULLLAB ESP32-S3 CAM Dev Kit (OV3660).
//
//  The camera pins below are a PLACEHOLDER: they are the common
//  "Freenove ESP32-S3 WROOM CAM" layout that many ESP32-S3 camera boards
//  copy. Check them against your board's pin map, then set PINS_CONFIRMED.
// =====================================================================

#define PINS_CONFIRMED 0

// ---- Camera (DVP) ------------------------------------------------------
#define CAM_PIN_PWDN   -1
#define CAM_PIN_RESET  -1
#define CAM_PIN_XCLK   15
#define CAM_PIN_SIOD   4     // SCCB (I2C) data
#define CAM_PIN_SIOC   5     // SCCB (I2C) clock
#define CAM_PIN_D7     16    // Y9
#define CAM_PIN_D6     17    // Y8
#define CAM_PIN_D5     18    // Y7
#define CAM_PIN_D4     12    // Y6
#define CAM_PIN_D3     10    // Y5
#define CAM_PIN_D2     8     // Y4
#define CAM_PIN_D1     9     // Y3
#define CAM_PIN_D0     11    // Y2
#define CAM_PIN_VSYNC  6
#define CAM_PIN_HREF   7
#define CAM_PIN_PCLK   13

// White flash LED on the board, kept off. -1 if there is none.
#define FLASH_LED      -1

// ---- Picture -----------------------------------------------------------
// The dash is 240x240, so the camera sends exactly that.
#define JPEG_QUALITY   12    // 10 = better picture, bigger frames; 20 = smaller
#define MIRROR         1     // 1 = mirror image, like a rear-view mirror (normal for backup cameras)
#define FLIP           0     // 1 = upside down (if the camera is mounted that way)

#if !PINS_CONFIRMED && !defined(COMPILE_CHECK)
#error "Check the camera pins in include/config.h against your board, then set PINS_CONFIRMED to 1."
#endif

#include "link.h"
#if !defined(COMPILE_CHECK)
static_assert(sizeof(CAM_PASS) > 8, "No camera Wi-Fi password: copy cam_secrets.example.h to cam_secrets.h at the top of the repository and set CAM_PASS (8+ characters).");
#endif
