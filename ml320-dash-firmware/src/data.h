#pragma once
// Shared data: gauge definitions, live vehicle values, user settings.
#include <Arduino.h>

enum GaugeId : uint8_t {
  G_QUAD, G_DTC, G_GLOW, G_SPD, G_RPM, G_BST, G_CLT, G_RAIL, G_IAT,
  G_MAF, G_LOAD, G_VOLT, G_FUEL, G_EGT, G_TRN, G_DPF, G_COUNT
};
enum Kind : uint8_t { K_NONE, K_SPEED, K_RPM, K_PRES, K_RAIL, K_TEMP, K_MAF, K_PCT, K_VOLT };

struct GaugeDef {
  GaugeId id;
  const char* label;      // full name on the gauge page
  const char* shortLabel; // name on the overview page
  Kind kind;
  float min, max;         // arc range in base units
  bool mercedes;          // needs a manufacturer-specific request
  bool defaultOn;
  uint8_t pid;            // OBD-II mode 01 PID, 0 if none
};
extern const GaugeDef GAUGES[G_COUNT];

// Base units: km/h, rpm, kPa (boost, above atmosphere), deg C, bar (rail),
// g/s, %, volts.
struct Dtc { char code[6]; bool stored; };
constexpr uint8_t MAX_DTC = 16;

struct VehicleData {
  float    v[G_COUNT]     = {};
  bool     have[G_COUNT]  = {};   // fresh value received
  bool     supported[G_COUNT] = {};
  bool     ecuAlive = false;      // replies arriving
  uint32_t lastRx = 0;            // millis() of last reply
  bool     mil = false;           // check-engine light
  Dtc      dtc[MAX_DTC];
  uint8_t  dtcN = 0;
  bool     dtcRead = false;       // have read codes at least once
  bool     dpfRegen = false;
  float    baro = 101.0f;         // kPa, for boost = MAP - baro
  bool running() const { return have[G_RPM] && v[G_RPM] > 300; }
  uint8_t storedCount() const { uint8_t n = 0; for (uint8_t i = 0; i < dtcN; i++) n += dtc[i].stored; return n; }
};
extern VehicleData car;

struct Settings {
  uint8_t  version  = 5;
  uint8_t  speedU   = 0;    // 0 mph, 1 km/h
  uint8_t  tempU    = 0;    // 0 F, 1 C
  uint8_t  presU    = 0;    // 0 psi, 1 bar, 2 kPa
  uint8_t  bright   = 80;   // 10..100 %
  uint8_t  coolWarn = 105;  // deg C
  uint16_t shift    = 3800; // rpm, 0 = off
  uint8_t  accent   = 0;    // index into ACCENTS
  uint8_t  sleepS   = 30;   // no-CAN seconds before deep sleep
  uint8_t  idleMin  = 10;   // 0 = off
  uint8_t  idleWhen = 0;    // 0 stopped or engine off, 1 engine off only
  uint8_t  night    = 0;    // 1 = night mode (dim screen)
  uint8_t  nightBr  = 20;   // night brightness, 5..50 %
  uint8_t  cam      = 0;    // 1 = rear camera fitted: watch for it over Wi-Fi
  uint8_t  guides   = 1;    // 1 = parking guide lines on the camera view
  bool     gauges[G_COUNT];
};
extern Settings set;
void settingsLoad();
void settingsSave();
void settingsDefaults();

extern const uint32_t ACCENTS[5];
extern const char* const ACCENT_NAMES[5];

// Formats a base-unit value in the user's units. Returns the unit string.
const char* formatValue(Kind k, float base, char* out, size_t len);
float warnLevel(GaugeId id);       // NAN if the gauge has no warning
const char* dtcDescription(const char* code);
const char* dtcHint(const char* code);   // likely causes on the OM642, or nullptr

// Glow plugs, read from trouble codes P0671-P0676 (cylinders 1-6) and the
// module codes. 0 ok, 1 pending code, 2 stored code.
uint8_t glowPlugState(uint8_t cyl);      // cyl 1..6
uint8_t glowModuleState();

constexpr float WARM_C = 60;             // below this the engine counts as cold
constexpr float THERMO_C = 75;           // coolant should pass this when cruising
