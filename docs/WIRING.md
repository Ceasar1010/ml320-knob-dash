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
| buck OUT+ (5.0 V) | display **USB IN** plug, 5V pin (MX1.25 4-pin pigtail, red) | red, in the 4-wire cable |
| buck OUT− | display **USB IN** plug, GND pin (pigtail, black) | black, in the 4-wire cable |
| pigtail D− and D+ (white, green) | not connected: tape or heat-shrink the ends | |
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
- **The display has no USB-C port.** Power and programming both go through its 4-pin **USB IN**
  plug (1.25 mm pitch, MX1.25 style; pins 5V, D−, D+, GND). In the car, a spare MX1.25 4-pin
  pigtail carries 5 V and GND into it. Keep the USB-A cable that came with the display uncut for
  uploading firmware and reading the car scan: unplug the car pigtail and plug that cable in.

### OBD-II pigtail colours (CERRXIAN 16-pin, 1.5 m)

From the seller's chart. **Checked with a continuity beep by the owner (Dec 13): all five correct.**
Anyone else building one should still beep-test before soldering:
green sits next to green/white and brown next to brown/white, and pin 16 on pin 6 would put 12 V
on the CAN bus. Trim the other eleven wires back and insulate each one on its own.

| OBD pin | Job | Pigtail wire |
|---|---|---|
| 16 | +12 V, always on (to the 2 A fuse) | green/white |
| 4 | chassis ground | orange |
| 5 | signal ground | yellow |
| 6 | CAN-H | green (solid, the **darker** green; the light green wire is pin 12) |
| 14 | CAN-L | brown/white |

The colours in the table above this one (red, black, orange, green) are the harness wires you add,
not the pigtail's own colours.

### Owner's build: 4-wire cable colours (OBD box to pod)

| Signal | From (OBD pigtail) | Cable wire | At the pod |
|---|---|---|---|
| CAN-H | pin 6, darker green | **yellow** | CAN module **CANH** |
| CAN-L | pin 14, brown/white | **blue** | CAN module **CANL** |
| 5 V | buck OUT+ | red | USB IN pigtail **white** (5V slot) |
| GND | buck OUT− (pins 4 + 5 joined) | black | USB IN pigtail **red** (GND slot) |

**Watch out: on the owner's MX1.25 pigtail the colours run opposite to the usual convention.** In the
USB IN socket the order is 5V = white, D− = tan, D+ = black, GND = **red**. Tan and black are not
connected. Always match pigtail wires to the labels printed beside the socket, never by colour, and
check for +4.94 V (white positive, red negative) at the plug before connecting the display.

Keep yellow and blue twisted together for the whole run.

### Cable lengths

Starting lengths, tentative: cut a little long, test-fit everything in the case, then trim.

![Cable lengths](wiring-lengths.svg)

| Run | Length | Why |
|---|---|---|
| Inside the pod: display plugs to CAN module and regulator | 8–10 cm | The pod can come off and sit beside the display without unplugging |
| Main cable past the pod's zip tie | 3–4 cm | The tie takes any pull before the wires split off |
| OBD box to the display pod (4-wire cable) | your route + 20–30 cm (usually 1–1.5 m) | Measure the real route with a string |
| OBD plug to OBD box | 10–20 cm | The box tucks up and zip-ties to the harness |
| Leads inside the OBD box | 2–3 cm | Short, neat joints |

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
