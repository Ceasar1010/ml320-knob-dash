# ML320 knob dash

A round 1.28" ESP32-S3 rotary-knob display used as an OBD-II dash for a 2006 Mercedes ML320 CDI (W164).

**Project status:** see [STATUS.md](STATUS.md) for where development is and what's left.

- `ml320-dash-firmware/`: PlatformIO firmware. See its README for setup, the demo mode and in-car steps.
- `knob-dash-sim/`: a browser simulator of the same interface. Open `index.html`.
- `rearcam-firmware/`: the optional Wi-Fi backup camera (phase 2).
- `case/`: the 3D-printed enclosure.
- [ROADMAP.md](ROADMAP.md): technical notes for planned features.

## Build

```
py -m platformio run -d ml320-dash-firmware
```

On Windows, a deep folder path can break the build ("filename or extension is too long").
If that happens, point PlatformIO at a short folder first:

```
$env:PLATFORMIO_WORKSPACE_DIR = "$HOME\.pio-ml320"
```

Until the board's pins are filled in, `include/config.h` stops the build on purpose.
To compile-check without them, add `$env:PLATFORMIO_BUILD_FLAGS = '-DCOMPILE_CHECK'`.
