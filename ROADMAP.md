# Roadmap

Ideas for after the prototype works in the car.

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
