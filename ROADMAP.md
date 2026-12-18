# Roadmap

Ideas for after the prototype works in the car.

**Design rule:** the dash stays read-only on the car. It reads data and may clear trouble codes
(after the on-screen confirm), but never writes coding or settings to any module.

## Trip meter (next firmware step)

- Distance from road speed (OBD PID 0x0D) added up over time; miles or km following the speed
  setting. Hold to reset. Saved through power-off. Trip A and Trip B (confirmed by owner).

## Fuel economy (next firmware step, resets with the trip)

- Diesel: the usual airflow (MAF) estimate is wrong on a diesel, so don't use it.
- Layer 1: engine fuel rate (PID 0x5E) if the ECU supports it (checked at connect) -> live and
  trip average.
- Layer 2: fill-up entry with the knob (gallons or litres added) -> true per-tank economy from
  trip distance. Works on any car.
- Layer 3: the factory cluster already shows MPG and trip miles, so the engine computer sends
  exact fuel use to the cluster. Try, in order: (a) see if that traffic is visible on OBD pins
  6/14 (the W164 port is probably behind the gateway, so maybe not); (b) Mercedes-specific
  requests to the cluster (KOMBI) or engine computer (CDI) for trip/injection data.
- Car scan (built): Settings > Car scan listens for a minute sending nothing, then asks the
  standard OBD-II questions and saves the results to flash. Answers (a) and shows which PIDs
  (fuel rate 5E, oil temp 5C, EGT 78, DPF 7A/7B, gear A4, odometer A6) the car supports.
  Settings > Record tool logs a scan tool's Mercedes requests for (b).
- Units: MPG with mph; metric unit to confirm with the owner (km per US gallon, L/100 km or km/L).

## Firmware updates (phase 1B: after the dash works in the car, before the camera)

Copy the GPS speedometer's update design (`ruckushub-speedometer-device`, NOTES.md "Wireless (OTA)
updates"), adapted for PlatformIO:

- Partition table with two OTA app slots (16 MB flash); ESP-IDF app rollback: the new app marks
  itself valid only after it has started and reached the gauges.
- GitHub Actions: `pio run` builds the `.bin`; pushes to `develop` replace a rolling "Dev build"
  pre-release; published releases get the `.bin` + SHA-256. Pages site from `gh-pages`.
- USB website: ESP Web Tools manifest (app-only update keeps settings; full install erases them,
  and the page says so). The board has no USB-C: it plugs in through the USB IN socket with the
  supplied cable, so this is for the bench.
- Dash Update page: Wi-Fi station mode on home Wi-Fi or the phone's hotspot (the computer never
  has to leave its own internet). Checks the GitHub releases API for the chosen channel
  (Stable/Beta/Dev), shows "New: x.y.z", hold to install; going to an older version asks first.
  File checked (size + SHA-256) before switching. Parked only.
- Wi-Fi credentials: entered over USB serial on the bench, kept in NVS, never in Git.
- Wi-Fi sharing with the camera: the camera only runs in reverse (it is powered by the reverse
  lights); the Update page only runs parked, so they never need the radio at the same time.
- Bluetooth stays for the phone app (phase 3). Bluetooth updates are possible later as a backup
  but slow (about 1-3 minutes for 1.5-2 MB, about 10 m range).

## Rear camera (software written, waiting for the board)

- Separate ESP32-S3 camera board (NULLLAB ESP32-S3 CAM, OV3660) on the reverse lights, Wi-Fi to
  the dash, automatic switch to the camera view. Firmware in `rearcam-firmware/`; dash side in
  `src/cam.cpp`. To do: confirm the camera pin map, bench test, housing, fit in the car.
- Later: a wider 160 degree lens if the stock view is too narrow; reverse from CAN (if the car
  scan finds the gear) so the dash can show "Camera starting" the moment you select reverse.

## Bluetooth OBD adapter mode (idea, after phase 1 works wired)

Wired CAN stays the main design. Add a second connection mode in Settings so the same firmware can
read the car through a plug-in BLE OBD adapter instead, for a no-wiring install or a second car.

- The ESP32-S3 has Bluetooth LE only (no Classic), so the adapter must be BLE, e.g. Veepeak
  OBDCheck BLE+ (STN2120 chip, faster than ELM327 clones). ELM327 commands over the usual BLE
  serial service (0xFFF0).
- Saves: pigtail, fuse, diode, TVS, buck, OBD box, CAN module, AMS1117. The display then just needs
  5 V (USB port or 12 V socket charger).
- Costs: slower updates (one request at a time through the adapter and Bluetooth), weak bus
  listening, no recording of a Mercedes scan tool, the adapter draws standby power when parked,
  and Bluetooth is shared with the phone app.
- Firmware: a second transport behind the same OBD request layer, plus BLE scan/pair in Settings.

## Android companion app (Bluetooth)

- The dash sends its trouble codes over Bluetooth LE (the ESP32-S3 has it built in): each code,
  stored or pending, plus the car: 2006 Mercedes ML320 CDI, W164, OM642 engine.
- The app looks each code up online, narrowed to that make, model, year and engine, and shows
  likely causes and fixes (OM642 specifics such as swirl flaps, glow plugs, EGR).
- Keeps a history of when codes appeared and cleared.
- The dash keeps working on its own; the app only adds detail when the phone is in range.

## After the prototype is confirmed working

- Write the full PDF build guide: parts list, wiring diagram, 3D-printed parts, and the UI with
  every page and setting. (Reminder: do this once the prototype is confirmed working in the car.)
