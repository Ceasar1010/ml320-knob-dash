# Trademarks, disclaimer and safety

Please read this before building or using anything in this repository.

## Trademarks

- **Mercedes-Benz**, **Mercedes**, the **three-pointed star** logo, and the model names **ML320**,
  **M-Class**, **W164** and **CDI** are trademarks of **Mercedes-Benz Group AG**. They do not
  belong to the author of this project.
- The star drawn on this project's boot screen is shown only to identify the car the project was
  built for. It is **not** an official Mercedes-Benz logo file, and its use here does not mean
  that Mercedes-Benz Group AG has made, approved, endorsed or sponsored this project.
- Other names used here, such as **Elecrow** and **CrowPanel**, **Seeed Studio**, **Espressif**
  and **ESP32**, belong to their respective owners and are used only to identify the parts.
- **This project is independent and not affiliated with Mercedes-Benz Group AG or any of its
  subsidiaries or dealers.**
- If you build or share your own copy, you can swap the star for a neutral logo. If a trademark
  owner asks for the logo to be removed from this repository, it will be removed.

## License

This project's own work (code, documentation, diagrams and enclosure files) is released under the
[MIT License](LICENSE). The license does not grant any right to use the trademarks above; anyone
using them is responsible for doing so lawfully.

The dash's text uses the **Montserrat** font (Copyright 2011 The Montserrat Project Authors), drawn
into `ml320-dash-firmware/src/fonts.h` by `tools/make-fonts.mjs`. Montserrat is under the
[SIL Open Font License 1.1](https://openfontlicense.org), not the MIT License.

## No warranty

This is a hobby project, shared as it is, **without any warranty**: it may not be fit for any
purpose, complete, or free of errors. To the extent allowed by law, the author is not liable for
any damage to vehicles, equipment or property, injury, data loss, fines, or any other loss that
comes from building, installing or using it. **You build and use it at your own risk.**

## Development status

Parts of this project are **still being developed and have not been tested** in a car. Wiring
diagrams, parts lists, enclosure sizes and firmware behaviour may be wrong or incomplete and may
change. See [STATUS.md](STATUS.md) for what has and hasn't been tested. Check every connection with
a multimeter before powering anything.

## Vehicle safety

- **Don't operate the dash while driving.** Set it up while parked. Your attention belongs on
  the road.
- Mount it where it **doesn't block your view, any airbag, or any control**, and where it can't
  come loose in a sudden stop or a crash.
- Displays, cameras and devices plugged into the OBD-II port may be regulated where you live.
  **Check your local laws** before installing.
- The dash is a **secondary display only**. It does not replace the car's own instruments,
  warning lights or mirrors, and the optional backup camera does not replace looking behind you.
- Clearing trouble codes turns off the check-engine light and resets emissions readiness. It
  doesn't fix the cause, and it may matter for emissions inspections.
- Devices left plugged into the OBD-II port use a little battery power while the car is off.
  Check the sleep current (see the build guide) before leaving it plugged in for long periods.
- Work on the car's wiring at your own risk. Use the fuse shown in the wiring diagram.

## What the dash does to the car

The dash is designed to be **read-only**: it reads data with standard OBD-II requests and can clear
trouble codes after an on-screen confirmation. It does not write coding or settings to any of the
car's modules. Even so, connecting anything to a car's diagnostic port carries some risk.
