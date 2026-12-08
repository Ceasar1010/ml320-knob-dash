#include "data.h"
#include <Preferences.h>
#include <math.h>

VehicleData car;
Settings set;

const GaugeDef GAUGES[G_COUNT] = {
  {G_QUAD, "Overview",      "Overview", K_NONE,  0,    0,    false, true,  0},
  {G_DTC,  "Trouble codes", "Codes",    K_NONE,  0,    0,    false, true,  0},
  {G_SPD,  "Speed",         "Speed",    K_SPEED, 0,    200,  false, true,  0x0D},
  {G_RPM,  "Engine speed",  "RPM",      K_RPM,   0,    5000, false, true,  0x0C},
  {G_BST,  "Boost",         "Boost",    K_PRES,  0,    150,  false, true,  0x0B},
  {G_CLT,  "Coolant",       "Coolant",  K_TEMP,  40,   120,  false, true,  0x05},
  {G_RAIL, "Rail pressure", "Rail",     K_RAIL,  0,    1800, false, true,  0x23},
  {G_IAT,  "Intake air",    "Intake",   K_TEMP,  -20,  80,   false, true,  0x0F},
  {G_MAF,  "Air flow",      "MAF",      K_MAF,   0,    300,  false, false, 0x10},
  {G_LOAD, "Engine load",   "Load",     K_PCT,   0,    100,  false, false, 0x04},
  {G_VOLT, "Battery",       "Battery",  K_VOLT,  10,   16,   false, true,  0x42},
  {G_FUEL, "Fuel level",    "Fuel",     K_PCT,   0,    100,  false, true,  0x2F},
  {G_EGT,  "Exhaust temp",  "EGT",      K_TEMP,  0,    900,  true,  false, 0},
  {G_TRN,  "Trans temp",    "Trans",    K_TEMP,  20,   140,  true,  false, 0},
  {G_DPF,  "DPF soot",      "DPF",      K_PCT,   0,    100,  true,  false, 0},
};

const uint32_t ACCENTS[5] = {0x62d0ff, 0xffb11f, 0x5be38a, 0xff6a5c, 0xf1f3f5};
const char* const ACCENT_NAMES[5] = {"Ice", "Amber", "Green", "Red", "White"};

void settingsDefaults() {
  set = Settings();
  for (int i = 0; i < G_COUNT; i++) set.gauges[i] = GAUGES[i].defaultOn;
}

void settingsLoad() {
  settingsDefaults();
  Preferences p;
  if (!p.begin("knobdash", true)) return;
  Settings s;
  if (p.getBytesLength("set") == sizeof(Settings) &&
      p.getBytes("set", &s, sizeof(s)) == sizeof(s) && s.version == set.version) {
    set = s;
  }
  p.end();
}

void settingsSave() {
  Preferences p;
  if (!p.begin("knobdash", false)) return;
  p.putBytes("set", &set, sizeof(set));
  p.end();
}

static void fmtNum(float x, int dec, char* out, size_t len) {
  snprintf(out, len, "%.*f", dec, x);
  if (strcmp(out, "-0") == 0 || strcmp(out, "-0.0") == 0 || strcmp(out, "-0.00") == 0) memmove(out, out + 1, strlen(out));
}

const char* formatValue(Kind k, float b, char* out, size_t len) {
  switch (k) {
    case K_SPEED: if (set.speedU == 0) { fmtNum(b * 0.621371f, 0, out, len); return "mph"; }
                  fmtNum(b, 0, out, len); return "km/h";
    case K_RPM:   fmtNum(roundf(b / 10) * 10, 0, out, len); return "rpm";
    case K_PRES:  if (set.presU == 0) { fmtNum(b * 0.145038f, 1, out, len); return "psi"; }
                  if (set.presU == 1) { fmtNum(b / 100, 2, out, len); return "bar"; }
                  fmtNum(b, 0, out, len); return "kPa";
    case K_RAIL:  if (set.presU == 0) { fmtNum(b * 14.5038f, 0, out, len); return "psi"; }
                  if (set.presU == 1) { fmtNum(b, 0, out, len); return "bar"; }
                  fmtNum(b / 10, 1, out, len); return "MPa";
    // The built-in fonts have no degree sign; the UI draws a small ring before F/C.
    case K_TEMP:  if (set.tempU == 0) { fmtNum(b * 1.8f + 32, 0, out, len); return "F"; }
                  fmtNum(b, 0, out, len); return "C";
    case K_MAF:   fmtNum(b, 0, out, len); return "g/s";
    case K_PCT:   fmtNum(b, 0, out, len); return "%";
    case K_VOLT:  fmtNum(b, 1, out, len); return "V";
    default:      snprintf(out, len, "--"); return "";
  }
}

float warnLevel(GaugeId id) {
  switch (id) {
    case G_CLT: return set.coolWarn;
    case G_RPM: return set.shift ? (float)set.shift : NAN;
    case G_EGT: return 750;
    case G_TRN: return 120;
    default:    return NAN;
  }
}

struct DtcText { const char* code; const char* text; };
static const DtcText DTC_TEXT[] = {
  {"P0087", "Fuel rail pressure too low"},
  {"P0088", "Fuel rail pressure too high"},
  {"P0101", "Air flow sensor range or performance"},
  {"P0128", "Thermostat below regulating temperature"},
  {"P0217", "Engine coolant over temperature"},
  {"P0234", "Turbo overboost condition"},
  {"P0299", "Turbo underboost condition"},
  {"P0380", "Glow plug circuit A"},
  {"P0401", "EGR flow insufficient"},
  {"P0402", "EGR flow excessive"},
  {"P0470", "Exhaust pressure sensor"},
  {"P0480", "Cooling fan 1 control circuit"},
  {"P0562", "System voltage low"},
  {"P0563", "System voltage high"},
  {"P0670", "Glow plug module control circuit"},
  {"P2002", "Particulate filter efficiency below threshold"},
  {"P2263", "Turbo boost system performance"},
  {"P2452", "DPF pressure sensor A circuit"},
};

const char* dtcDescription(const char* code) {
  for (auto& d : DTC_TEXT) if (strcmp(d.code, code) == 0) return d.text;
  return code[1] == '1' ? "Manufacturer-specific code, no description stored"
                        : "No description stored";
}
