# Wiring

> [!WARNING]
> **Tentative, pending testing.** This wiring has not yet been built or tested in a car. It may
> contain mistakes and may change. Check every connection with a multimeter before powering the
> display, and read [DISCLAIMER.md](../DISCLAIMER.md) first. Current progress is in
> [STATUS.md](../STATUS.md).

## Knob dash

![Knob dash wiring diagram](wiring-dash.svg)

### Connections

| From | To | Wire |
|---|---|---|
| OBD pin 16 (+12 V) | inline fuse holder, 2 A fuse | red, 20 AWG |
| fuse | 1N5819 diode, end **without** the stripe | red |
| 1N5819, striped end | buck IN+ | red |
| buck IN+ | P6KE18A, striped end | short lead |
| P6KE18A, other end | buck IN− (ground) | short lead |
| OBD pins 4 and 5 (ground) | buck IN− | black, 20 AWG (join both pins) |
| buck OUT+ (5.0 V) | USB-C power plug, 5 V | red, in the 4-wire cable |
| buck OUT− | USB-C power plug, GND | black, in the 4-wire cable |
| USB-C power plug | display's USB-C port | |
| OBD pin 6 (CAN-H) | CAN module H | orange, twisted with CAN-L |
| OBD pin 14 (CAN-L) | CAN module L | green, twisted with CAN-H |
| display UART plug, GND | CAN module GND and AMS1117 GND | black |
| display UART plug, 5V | AMS1117 IN | red |
| AMS1117 OUT (3.3 V) | CAN module 3V3 | |
| display UART plug, TX (GPIO43) | CAN module CTX | |
| display UART plug, RX (GPIO44) | CAN module CRX | |

- The **OBD box** holds the diode, the TVS diode and the buck converter. The **pod** behind the
  display holds the CAN module and the regulator. A 4-wire cable joins them: 5 V, GND, CAN-H,
  CAN-L.
- **Set the buck converter to 5.0 V** with a multimeter before connecting the display.
- **Remove the 120 Ω resistor** on the CAN module. The car's bus already has its terminations.
- **Never feed the CAN module 5 V.** It is a 3.3 V part, fed through the AMS1117.
- The UART plug's 5 V is switched by GPIO2, so the CAN module is only powered while the dash is
  awake. This also keeps the ESP32's start-up messages on GPIO43 off the car's bus.
- Not yet confirmed: how 5 V best reaches the display. The diagram uses a USB-C power plug.

## Rear camera (under development)

> [!CAUTION]
> **Under development.** The camera board hasn't been received or tested. This wiring may not be
> accurate or reflect the final design.

![Rear camera wiring diagram](wiring-rearcam.svg)

| From | To |
|---|---|
| reverse light wire (+12 V only in reverse), via a Posi-Tap | inline fuse, 1–2 A |
| fuse | 1N5819, end without the stripe |
| 1N5819, striped end | converter IN+ |
| converter IN+ | P6KE18A, striped end; other end to ground |
| body ground | converter IN− |
| converter OUT+ (5.0 V) / OUT− | camera board 5V / GND |

The camera and the dash talk over Wi-Fi. No wire runs between them.
