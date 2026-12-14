# ML320 knob dash

A round 1.28" ESP32-S3 rotary-knob display used as an OBD-II dash for a 2006 Mercedes-Benz ML320 CDI (W164).

**[▶ Try the simulator in your browser](https://claude.ai/artifact/6YBTS6xBW5o26ULyGJQ57k)**: turn the
knob, tap, click and change settings on a working copy of the dash interface. No install needed.

> [!WARNING]
> **Still in development.** The firmware compiles and the interface runs in the simulator, but the
> hardware has **not yet been built or tested in a car**. Wiring, parts and enclosure are tentative,
> pending testing. Read [DISCLAIMER.md](DISCLAIMER.md) before building anything.

**Project status:** see [STATUS.md](STATUS.md) for where development is and what's left.

- `ml320-dash-firmware/`: PlatformIO firmware. See its README for setup, the demo mode and in-car steps.
- `knob-dash-sim/`: a browser simulator of the same interface. [Try it online](https://claude.ai/artifact/6YBTS6xBW5o26ULyGJQ57k), or open `index.html`.
- `rearcam-firmware/`: the optional Wi-Fi backup camera (phase 2).
- `case/`: the 3D-printed enclosure.
- `docs/`: wiring diagrams and the build guide.
- [ROADMAP.md](ROADMAP.md): technical notes for planned features.

## Documentation

- **[Build and user guide (PDF)](docs/ML320-Knob-Dash-Guide.pdf)**: parts list with specs, assembly,
  wiring, and how to use every screen and setting. Preliminary: sections still under development are
  marked as such.
- **[Wiring](docs/WIRING.md)**: diagrams and connection tables. Tentative, pending testing.

## Build

```
py -m platformio run -d ml320-dash-firmware
```

On Windows, a deep folder path can break the build ("filename or extension is too long").
If that happens, point PlatformIO at a short folder first:

```
$env:PLATFORMIO_WORKSPACE_DIR = "$HOME\.pio-ml320"
```

The rear camera firmware (`rearcam-firmware`) stops the build on purpose until its camera pins are
confirmed. To compile-check it anyway, add `$env:PLATFORMIO_BUILD_FLAGS = '-DCOMPILE_CHECK'`.

## License

The code, documentation, diagrams and enclosure files are released under the [MIT License](LICENSE):
you can use, change and share them freely, as long as you keep the copyright notice. The license
does **not** cover the trademarks below, which are not the author's to license.

## Trademarks and disclaimer

Mercedes-Benz, the three-pointed star, ML320, M-Class, W164 and CDI are trademarks of Mercedes-Benz
Group AG and do not belong to the author. This is an independent hobby project, **not affiliated
with, endorsed or sponsored by Mercedes-Benz Group AG**. The star on the boot screen only identifies
the car the project was built for. All other trademarks belong to their respective owners.

Provided **without warranty**: build and use it at your own risk. Full notice, including vehicle
safety: [DISCLAIMER.md](DISCLAIMER.md).
