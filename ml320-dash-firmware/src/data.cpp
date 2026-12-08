#include "data.h"
#include <Preferences.h>
#include <math.h>

VehicleData car;
Settings set;

const GaugeDef GAUGES[G_COUNT] = {
  {G_QUAD, "Overview",      "Overview", K_NONE,  0,    0,    false, true,  0},
  {G_DTC,  "Trouble codes", "Codes",    K_NONE,  0,    0,    false, true,  0},
  {G_GLOW, "Glow plugs",    "Glow",     K_NONE,  0,    0,    false, true,  0},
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

// Descriptions are the generic SAE meanings. Hints are the usual causes on the
// OM642 (ML320 CDI); they point where to look first, not a diagnosis.
struct DtcText { const char* code; const char* text; const char* hint; };
static const DtcText DTC_TEXT[] = {
  {"P0016", "Crank and cam position correlation", "Cam or crank sensor, then timing chain"},
  {"P0045", "Turbo boost control circuit", "Turbo vane actuator or its plug"},
  {"P0046", "Turbo boost control range or performance", "Sticking turbo vanes or actuator"},
  {"P0069", "Manifold and barometric pressure correlation", "Boost pressure sensor or its hose"},
  {"P0087", "Fuel rail pressure too low", "Fuel filter, low-pressure supply or HP pump"},
  {"P0088", "Fuel rail pressure too high", "Rail pressure regulator or sensor"},
  {"P0093", "Fuel system large leak", "Injector leak-off or a fuel line leak"},
  {"P0100", "Air flow sensor circuit", "Air mass sensor plug or wiring"},
  {"P0101", "Air flow sensor range or performance", "Dirty air mass sensor or an intake leak"},
  {"P0128", "Thermostat below regulating temperature", "Thermostat stuck open, common on the OM642"},
  {"P0191", "Rail pressure sensor range or performance", "Rail pressure sensor or wiring"},
  {"P0217", "Engine coolant over temperature", "Coolant level, fan or water pump"},
  {"P0234", "Turbo overboost condition", "Turbo vanes sticking closed"},
  {"P0299", "Turbo underboost condition", "Boost leak at intercooler hoses, or turbo actuator"},
  {"P0335", "Crankshaft position sensor circuit", "Crank sensor or its plug"},
  {"P0340", "Camshaft position sensor circuit", "Cam sensor or its plug"},
  {"P0380", "Glow plug circuit A", "Glow plug module or its wiring"},
  {"P0381", "Glow plug indicator circuit", "Cluster lamp circuit or module"},
  {"P0401", "EGR flow insufficient", "Carbon-clogged EGR valve or cooler"},
  {"P0402", "EGR flow excessive", "EGR valve sticking open"},
  {"P0403", "EGR control circuit", "EGR valve motor or plug"},
  {"P0405", "EGR position sensor low", "EGR valve position sensor"},
  {"P0406", "EGR position sensor high", "EGR valve position sensor"},
  {"P0470", "Exhaust pressure sensor", "Sensor or a blocked sensor pipe"},
  {"P0471", "Exhaust pressure sensor range", "Sensor or a blocked sensor pipe"},
  {"P0480", "Cooling fan 1 control circuit", "Fan motor, fan control or fuse"},
  {"P0562", "System voltage low", "Battery or alternator"},
  {"P0563", "System voltage high", "Alternator regulator"},
  {"P0670", "Glow plug module control circuit", "Glow plug module or its wiring"},
  {"P0671", "Cylinder 1 glow plug circuit", "Glow plug 1 or its connector"},
  {"P0672", "Cylinder 2 glow plug circuit", "Glow plug 2 or its connector"},
  {"P0673", "Cylinder 3 glow plug circuit", "Glow plug 3 or its connector"},
  {"P0674", "Cylinder 4 glow plug circuit", "Glow plug 4 or its connector"},
  {"P0675", "Cylinder 5 glow plug circuit", "Glow plug 5 or its connector"},
  {"P0676", "Cylinder 6 glow plug circuit", "Glow plug 6 or its connector"},
  {"P0683", "Glow plug module communication", "Glow plug module or its wiring"},
  {"P0684", "Glow plug module communication range", "Glow plug module or its wiring"},
  {"P0700", "Transmission control system", "Read the transmission module codes"},
  {"P2002", "Particulate filter efficiency below threshold", "DPF damaged or its pressure sensor"},
  {"P2004", "Intake runner control stuck open, bank 1", "Swirl flap linkage, common on the OM642"},
  {"P2005", "Intake runner control stuck open, bank 2", "Swirl flap linkage, common on the OM642"},
  {"P2006", "Intake runner control stuck closed, bank 1", "Swirl flap linkage, common on the OM642"},
  {"P2007", "Intake runner control stuck closed, bank 2", "Swirl flap linkage, common on the OM642"},
  {"P2008", "Intake runner control circuit, bank 1", "Swirl flap motor or its plug"},
  {"P2015", "Intake runner position sensor, bank 1", "Swirl flap linkage or position sensor"},
  {"P2263", "Turbo boost system performance", "Boost leak or turbo actuator"},
  {"P2452", "DPF pressure sensor A circuit", "Sensor or its hoses"},
  {"P2453", "DPF pressure sensor A range", "Cracked or blocked sensor hoses"},
  {"P2459", "DPF regeneration too frequent", "Short trips, sensor hoses or EGR"},
};

static const DtcText* findDtc(const char* code) {
  for (auto& d : DTC_TEXT) if (strcmp(d.code, code) == 0) return &d;
  return nullptr;
}
const char* dtcDescription(const char* code) {
  if (auto d = findDtc(code)) return d->text;
  return code[1] == '1' ? "Manufacturer-specific code, no description stored"
                        : "No description stored";
}
const char* dtcHint(const char* code) { auto d = findDtc(code); return d ? d->hint : nullptr; }

static uint8_t codeState(const char* code) {
  for (uint8_t i = 0; i < car.dtcN; i++)
    if (strcmp(car.dtc[i].code, code) == 0) return car.dtc[i].stored ? 2 : 1;
  return 0;
}
uint8_t glowPlugState(uint8_t cyl) {
  char c[8]; snprintf(c, sizeof c, "P067%u", cyl);
  return codeState(c);
}
uint8_t glowModuleState() {
  static const char* const M[] = {"P0380", "P0381", "P0670", "P0683", "P0684"};
  uint8_t s = 0;
  for (auto m : M) s = max(s, codeState(m));
  return s;
}
