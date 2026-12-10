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

## Rear camera (software written, waiting for the board)

- Separate ESP32-S3 camera board (NULLLAB ESP32-S3 CAM, OV3660) on the reverse lights, Wi-Fi to
  the dash, automatic switch to the camera view. Firmware in `rearcam-firmware/`; dash side in
  `src/cam.cpp`. To do: confirm the camera pin map, bench test, housing, fit in the car.
- Later: a wider 160 degree lens if the stock view is too narrow; reverse from CAN (if the car
  scan finds the gear) so the dash can show "Camera starting" the moment you select reverse.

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
