# ML320 rear camera firmware

A small Wi-Fi backup camera for the knob dash. It is powered from the reverse light circuit, so it
starts when you select reverse. It makes its own Wi-Fi network (`ML320-REARCAM`, no internet), the
dash joins it, and the dash shows the picture until you leave reverse and the camera loses power.

Board: NULLLAB ESP32-S3 CAM Dev Kit (OV3660, 8 MB flash, 8 MB PSRAM, USB-C).

## Status

- Compiles. Not yet run on the board.
- **The camera pins in `include/config.h` are a placeholder** (the common Freenove ESP32-S3 CAM
  layout). Check them against your board's pin map, then set `PINS_CONFIRMED 1`.

## Bench test (before it goes in the car)

1. Make sure `cam_secrets.h` exists at the top of the repository (see below). Check the pins, set
   `PINS_CONFIRMED 1`, plug the board into USB-C and upload.
2. Open the serial monitor. You should see `sensor id 0x3660` and `ready, Wi-Fi "ML320-REARCAM"`.
   `camera start failed` means a pin is wrong.
3. On the dash: Settings > **Rear camera** On. Within a few seconds the dash switches to the
   camera view, and the camera prints `dash connected` and its frame rate every 5 s.
4. Unplug the camera: the dash goes back to the gauges within a second.

## Wiring in the car

Reverse light wire (+12V only in reverse) -> 1A or 2A inline fuse -> 1N5819 (stripe toward the
converter) -> converter IN+. P6KE18A from IN+ to ground, stripe toward IN+. Converter GND to a
body ground. Converter 5V and GND to the board's 5V and GND pins. Set the converter to 5.0V
before connecting the board.

## Picture settings (`include/config.h`)

- `MIRROR 1` flips the picture left-right so it matches the mirrors, as car backup cameras do.
- `FLIP 1` if the camera ends up mounted upside down.
- `JPEG_QUALITY`: 10 sharper, 20 smaller and faster.

The Wi-Fi name, channel and port are in `include/link.h` (the dash has an identical copy, so change
both together). The **password** is not in Git: it lives in `cam_secrets.h` at the top of the
repository, which both firmwares read. On a new computer, copy `cam_secrets.example.h` to
`cam_secrets.h` and put the same password in it. The camera won't build without it.
