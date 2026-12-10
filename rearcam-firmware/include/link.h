#pragma once
// Wi-Fi link between the rear camera and the dash. This file is identical in
// rearcam-firmware/include and ml320-dash-firmware/include: change both together.
//
// The camera makes its own small Wi-Fi network (it is the access point) and the
// dash joins it. Nothing else needs to be on it, and it has no internet.
#define CAM_SSID     "ML320-REARCAM"
// The password is not in this file: it lives in cam_secrets.h at the top of the
// repository, which Git ignores. Copy cam_secrets.example.h to cam_secrets.h to make it.
#if __has_include("cam_secrets.h")
#include "cam_secrets.h"
#endif
#ifndef CAM_PASS
#define CAM_PASS ""                           // no secrets file: camera link disabled
#endif
#define CAM_CHANNEL  6                        // fixed, so the dash can join fast
#define CAM_IP       "192.168.4.1"            // the camera's address on its network
#define CAM_PORT     5005

// Each frame is sent as an 8-byte header then the JPEG bytes:
//   'M' 'L' 'C' '1'  then the JPEG length, 4 bytes little-endian.
#define CAM_MAGIC    "MLC1"
#define CAM_MAX_JPEG (64 * 1024)              // larger frames are skipped
