# ML320 CDI knob dash firmware

Firmware for a round ESP32-S3 knob display that reads OBD-II data from a 2006 ML320 CDI (W164)
through an SN65HVD230 CAN module. It is a port of the browser simulator: same gauges, settings,
trouble codes, four-tap power-off, idle-off and sleep behaviour.

## Status

- **Compiles**, but **not yet run on the real board**. Expect a round of small fixes on the first hardware test.
- Board: **Elecrow CrowPanel 1.28" HMI ESP32 Rotary Display** (silkscreen "ESP32 Display 1.28 V1.1",
  ESP32-S3R8, GC9A01 240x240, CST816D touch). Pins in `include/config.h` come from Elecrow's example code.
- Touch the screen lightly to tap or hold. Pressing firmly until the knob **clicks** has its own jobs on
  the gauges: click = back to the Overview, click and hold = night mode on/off, double click = show the
  rear camera. Elsewhere a click works like a tap.

## CAN module wiring (UART plug)

The 4-pin UART plug on the back carries GND, 5V, TX (GPIO43) and RX (GPIO44). Its 5V is switched by
GPIO2, so the firmware can power the CAN module off when parked.

| UART plug | Goes to |
|---|---|
| GND | module GND and regulator GND |
| 5V | 3.3V regulator input (e.g. AMS1117-3.3 mini board) |
| TX | module CTX |
| RX | module CRX |
| (regulator 3.3V out) | module 3V3 |

The SN65HVD230 is a 3.3V chip: don't feed it the 5V directly.
CANH and CANL from the module go to OBD pins 6 and 14.

## Setup

1. Install VS Code and the **PlatformIO IDE** extension.
2. Open this folder in VS Code (File > Open Folder).
3. The pins in `include/config.h` are already set for the CrowPanel 1.28".
4. Leave `DEMO_MODE 1` for the first flash.
5. Plug the board in with the USB-A cable that came with it (its small 4-pin plug goes into the
   **USB IN** socket on the back; the board has no USB-C) and click **Upload** (the right-arrow in the
   blue status bar). The first build downloads the ESP32 tools, which takes a few minutes.
6. Click **Serial Monitor** (the plug icon) to see log messages.

If the upload fails to connect, hold the board's BOOT button, tap RESET, release BOOT, then upload again.

## Step 1: bench test in demo mode

With `DEMO_MODE 1` nothing needs to be wired. You should see the boot screen, then live-looking
gauges from a simulated 2-minute drive loop.

Check:
- Turning the knob changes pages one per click. If it jumps two, set `ENC_STEPS_PER_DETENT 2`.
  If it goes the wrong way, set `ENC_REVERSE 1`.
- Tapping resets the peak marker, holding opens settings.
- If touches register in the wrong place, change `offset_rotation` in `src/display.hpp`.

Serial monitor keys (type and press Enter):

| Key | Does |
|---|---|
| `a` / `d` | turn left / right |
| `t` / `h` | tap / hold |
| `i` | ignition off/on (tests the no-CAN sleep) |
| `s` / `g` | stop and idle / drive again (tests idle-off) |
| `o` | overheat (tests the coolant warning and P0217) |
| `e` | add sample EGR codes |
| `p` | add glow plug codes (cylinder 3 stored, 6 pending) |
| `r` | DPF regen on/off (shows the "Keep driving" notice) |
| `n` / `N` / `v` | knob click / click and hold / double click |
| `k` | stuck thermostat (shows "Thermostat?" after 2 min running, 1 min above 60 km/h in demo mode) |

The demo starts with a cold engine, so "Warming up" shows for the first half minute or so.

## Step 2: in the car

1. Wire the CAN module to the UART plug (see "CAN module wiring" above).
2. Set `DEMO_MODE 0` and upload.
3. Plug into the OBD port with the ignition on. The serial monitor should show `CAN started`,
   and the gauges should show real speed, RPM and coolant.
4. Turn the car off. After `NO_CAN_MS` with no replies, the screen counts down `sleepS` seconds
   (30 by default) and the ESP32 goes into deep sleep.
5. Measure the sleep current on the +12V wire.

## Step 3: car scan (first hookup)

A read-only survey of what your car says, so new gauges can be added from real data. It never
changes anything in the car.

1. Ignition on (engine running is better, so more values move). Open Settings and choose
   **Car scan**. Or press `S` in the serial monitor.
2. It **listens for 60 s** and sends nothing at all (the CAN controller is in listen-only mode).
   This shows whether the car's own module traffic reaches the OBD pins.
3. It then **asks the standard OBD-II questions**: which computers answer, every supported
   mode 01 PID and its value, mode 09 vehicle info (VIN, calibration IDs) and stored/pending
   codes from every computer. Read requests only.
4. It saves `/scan.txt` (summary) and `/scan_frames.csv` (frames) to flash. Tap to stop early;
   what was seen so far is still saved.

**Record tool**: with a scan tool on the same port (Y-splitter), Settings > **Record tool** (or
`R`) listens only, up to 10 minutes, and saves `/tool.txt` and `/tool_frames.csv`. Use the scan
tool's live data pages while it records. Tap or `X` to stop.

**Getting the files off**: connect USB, open the serial monitor, and press `F` to print every
saved file (`L` lists them with sizes). Save the monitor output to a file and send it over.

```powershell
py -m platformio device monitor -b 115200 | Tee-Object -FilePath scan-dump.txt
```

The scan replaces normal polling while it runs; the gauges come back when you tap to exit (or a
minute after it finishes).

## How it talks to the car

- Standard OBD-II mode 01 requests to `0x7DF`, replies on `0x7E8`-`0x7EF`, 500 kbit/s, 11-bit IDs.
- At connect it asks which PIDs the engine computer supports and shows `n/a` on gauges it lacks.
- The gauge on screen is polled about 10 times a second; other shown gauges round-robin.
- Trouble codes: mode 03 (stored) and 07 (pending) every 60 s and at connect; mode 04 clears them,
  only after the on-screen confirm.
- Exhaust temp, transmission temp and DPF soot need Mercedes-specific requests that are not known
  yet, so those gauges show `n/a` in the car.

## ML320 CDI extras

- **Glow plugs page:** the six plugs as two banks (1-3 right, 4-6 left), coloured from trouble
  codes P0671-P0676 (one per cylinder) and the module codes P0380, P0381, P0670, P0683 and P0684.
  Live per-plug readings need a Mercedes request, so this shows faults the engine computer has
  logged, not a live test.
- **Code hints:** about 50 codes common on the OM642 show the usual cause under the description
  (for example swirl flaps for P2006). They say where to look first, not a diagnosis.
- **Warming up:** below 60 C coolant with the engine running, a blue notice shows and the shift
  light trips at 2500 rpm (or your shift setting, if lower).
- **Thermostat check:** after 15 minutes running, with 10 of them above 60 km/h, coolant still
  under 75 C shows "Thermostat?". Stuck-open thermostats are common on this engine.
- **DPF regen notice:** "DPF regen, keep driving" while a regen runs. On the car this needs the
  Mercedes DPF request, so it only appears in demo mode for now.
- **Night mode:** a settings toggle that caps brightness at "Night bright" (20% by default).
  OBD-II has no headlight signal, so it is manual.

Upgrading from an older build resets settings once (the settings layout changed).

## Rear camera

An optional Wi-Fi backup camera (see `../rearcam-firmware`). The camera runs off the reverse
lights; when it starts sending pictures the dash switches to the camera view by itself, and back
to the gauges when it stops.

- Turn it on in Settings > **Rear camera** (off by default, so the dash's Wi-Fi stays off if you
  have no camera). **Guide lines** shows fixed parking lines: red very close, amber close, green
  room to go.
- Tap or click to hide the camera until the next time you reverse; double click to bring it back.
- Bench test without a camera: press `c` in the serial monitor for a test picture.
- The Wi-Fi details are in `include/link.h`, identical to the camera's copy. The password is in
  `cam_secrets.h` at the top of the repository, which Git ignores: copy `cam_secrets.example.h`
  to make it. Without it the dash builds fine and the rear camera stays off.

Settings moved to version 5 with this change, so the first start after updating resets them to
the defaults.

## Power

| State | Screen | ESP32 | Wakes when |
|---|---|---|---|
| Driving | on | running | |
| Idle-off (10 min stopped or engine off) | off | running, still polling | you drive or start the engine, or touch the knob |
| Four-tap off | off | running until the bus is quiet for 60 s | then deep sleep |
| No CAN replies for `sleepS` | off | deep sleep, checks the car every 10 s | the engine computer answers |

## Not in this version

- Automatic night dimming: generic OBD-II has no headlight signal (night mode is manual).
- Gear display: not available from generic OBD-II.
- Mercedes-specific gauges (EGT, trans temp, DPF).
