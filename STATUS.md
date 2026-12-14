# Project status

> Anything not yet tested in the car may change. See [DISCLAIMER.md](DISCLAIMER.md) for the trademark notice, safety and no-warranty terms.

Where the ML320 knob dash is in development, and what's left. Updated December 2026.

> **Where we are now:** the dash firmware runs on the real display and passed its bench test in
> demo mode (screen, knob, touch, knob click, settings, smooth fonts). **Next:** wire it to the car.

The project is built in three phases, one at a time. Each phase has to work in the car before the
next one starts:

| Phase | What | Status |
|---|---|---|
| 1 | **Main dash**: gauges, warnings and trouble codes from the OBD-II port | 🔄 In progress: hardware testing next |
| 1B | **Firmware updates**: install new firmware from a website (USB) and over Wi-Fi from GitHub | ⬜ Not started: after phase 1 works in the car |
| 2 | **Backup camera**: a Wi-Fi camera on the reverse lights, shown on the dash | ⏸️ Software written, waits for phase 1B |
| 3 | **Android companion app**: trouble code details and history over Bluetooth | ⬜ Not started |

Legend: ✅ done · 🔄 in progress · ⏸️ written but waiting · ⬜ not started

---

## Phase 1: Main dash 🔄

### 1.1 Design and simulator ✅
- [x] Pick the hardware: Elecrow CrowPanel 1.28" round rotary display (ESP32-S3) and an
      SN65HVD230 CAN module
- [x] Browser simulator of the whole interface (`knob-dash-sim/`), with a simulated car,
      scenarios and a reboot button
- [x] Screen layout: an overview laid out like a car cluster (tach sweep, large speed, RPM, boost and
      coolant bars), single-gauge pages, a trouble codes page, a glow plugs page and settings
- [x] Boot screen

### 1.2 Firmware ✅
- [x] OBD-II over CAN (500 kbit/s, standard read requests only)
- [x] Gauges: speed, RPM, boost, coolant, rail pressure, intake air, air flow, load, battery, fuel
      level, with peak values
- [x] Warnings: coolant, battery, overcharge, low fuel; shift light (earlier and in blue while cold)
- [x] Trouble codes: read stored and pending codes, OM642-specific hints, clear with an on-screen
      confirmation
- [x] Glow plug status from trouble codes (cylinders 1–6 and the glow module)
- [x] Notices: warming up, thermostat check, DPF regeneration
- [x] Night mode, accent colours, units (mph/km/h, °F/°C, psi/bar/kPa)
- [x] Power: deep sleep when the car is off, wake on the next drive, idle screen-off, four-tap off
- [x] Demo mode for bench testing without a car
- [x] **Car scan**: a read-only survey of what the car reports, saved to the dash's flash
- [x] Board pins filled in for the CrowPanel, and the firmware compiles

### 1.3 Enclosure 🔄
- [x] Designed: display pod, adapter ring with M3 heat-set inserts, OBD box and lid (`case/`)
- [x] Adapter screw positions and plate thickness measured on the real display
- [x] Sleeve: the pod wall carries forward over the display body to just behind the knob (sized from
      measurements; `use_sleeve = 0` gives the plain pod)
- [x] First sleeved print: 2.46 mm short, so the sleeve is now 16.24 mm (was 13.78 mm)
- [x] OBD box lid was loose: now a snap fit (ridges on the lip, grooves in the box, 0.1 mm clearance, pry notch)
- [x] Test fit of the sleeved pod and the heat-set inserts: good
- [x] Side screw heads stuck out: now recessed 6.2 x 1.9 mm for button-head M3 x 6 screws
- [ ] Reprint the pod and check the button heads sit flush
- [x] OBD box: open wire slots at both ends instead of round holes, so the soldered board drops in from the top
- [ ] Print the OBD box and lid again and check the lid clicks in and stays put
- [ ] Print and test-fit the longer sleeve: reaches the knob, knob turns freely, sleeve doesn't bind
- [ ] Test-fit in the car, then adjust

### 1.4 Wiring 🔄
- [x] Wiring diagram: OBD pin 16 → 2 A fuse → 1N5819 diode → P6KE18A TVS diode → 5 V buck
      converter; CAN module powered from the display's UART plug through an AMS1117-3.3 regulator
- [ ] Build the power and CAN harness
- [ ] Check 5.0 V and 3.3 V with a multimeter before connecting the display

### 1.5 Hardware tests 🔄 (bench test passed)
- [x] **Bench test in demo mode** (December 11, 2026): boot screen, gauges, knob (one page per
      click, right = forward), light tap, knob click, touch position, settings, brightness, four-tap
      power-off and wake. First flash found and fixed a boot loop (bootloader flash size).
- [x] Smooth fonts: anti-aliased Montserrat at the simulator's sizes; every label fits on the board
- [x] Knob click on the board: click = Overview, double click = camera, click and hold = night mode
- [ ] Check whether the board has PSRAM (esptool reports none; it runs the `knobdash-nopsram` build)
- [ ] First car connection (`DEMO_MODE 0`): live speed, RPM and coolant
- [ ] Run the car scan and review the dump: which values and modules the car exposes
- [ ] Sleep test: the dash sleeps when the car is off, and its sleep current is acceptable

### 1.6 Features that depend on the car scan ⬜
- [ ] Trip meters A and B
- [ ] Fuel economy: engine fuel rate if the car supports it, otherwise per-tank from fill-ups
- [ ] Extra gauges the car scan reveals (for example oil temperature, exhaust temperature, DPF,
      gear)

---

## Phase 1B: Firmware updates ⬜

Starts once phase 1 is confirmed working in the car, and is finished before phase 2. Same approach
as the GPS speedometer project. The repository is public, so the dash needs no GitHub password.

- [ ] GitHub Actions builds the firmware on every push and attaches the `.bin` (with SHA-256) to
      releases: Stable (releases), Beta (pre-releases), Dev (rolling build)
- [ ] Two firmware slots (A/B) with automatic rollback if a new version fails to start; first
      OTA-ready install by USB
- [ ] **USB update website** on GitHub Pages (ESP Web Tools, Chrome/Edge): for the first install
      and recovery on the bench. Owner turns on Pages once (Settings → Pages → gh-pages)
- [ ] **Update page on the dash** (Settings → Update, parked only): joins home Wi-Fi in the
      driveway, or the phone's hotspot anywhere, checks GitHub, shows the new version, hold to
      install. Wi-Fi is on only while this page is open
- [ ] Save home Wi-Fi and phone hotspot details on the dash (entered over USB on the bench, never
      stored in Git)
- [ ] Fallback with no internet: the dash makes its own network and a phone uploads a `.bin`

---

## Phase 2: Backup camera ⏸️

A separate ESP32-S3 camera board at the rear, powered by the reverse lights. Selecting reverse
turns it on, it makes its own Wi-Fi network, and the dash switches to the camera view by itself.
Leaving reverse turns it off and the gauges come back.

- [x] Camera firmware (`rearcam-firmware/`): 240×240 JPEG stream over its own Wi-Fi network
- [x] Dash side: receiver, automatic switch to the camera view, parking guide lines, settings
- [x] Simulator: Drive / Reverse selector with a camera view
- [x] Camera board chosen: ESP32-S3 CAM with an OV3660 camera
- [ ] Confirm the board's camera pin map
- [ ] Bench test: camera and dash together
- [ ] Housing for the camera (3D-printed, weatherproof)
- [ ] Wiring to the reverse light circuit (fuse, diode, TVS diode, 5 V converter)
- [ ] Fit to the car and check the viewing angle; a 160° lens if the standard one is too narrow

---

## Phase 3: Android companion app ⬜

- [ ] Dash: send trouble codes and car details over Bluetooth LE
- [ ] App: look each code up for this exact car (2006 ML320 CDI, OM642) and show likely causes
      and fixes
- [ ] App: history of when codes appeared and were cleared
- [ ] Later: trip and fuel economy history, car scan data

---

## After all three phases

- [ ] Full build guide (PDF): parts list, wiring diagrams, 3D-printed parts, and every screen and
      setting

## Design rules

- **Read-only on the car.** The dash reads data and may clear trouble codes after an on-screen
  confirmation. It never changes coding or settings in any of the car's modules.
- **The dash works on its own.** The camera and the app add to it, but the dash never depends on
  them.
- **Updates never happen while driving.** Wi-Fi for updates is on only while the Update page is
  open with the car parked. The camera uses Wi-Fi only in reverse, so the two never overlap.

See [ROADMAP.md](ROADMAP.md) for the technical notes behind each item.
