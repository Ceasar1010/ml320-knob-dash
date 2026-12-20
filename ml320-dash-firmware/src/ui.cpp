#include "ui.h"
#include "data.h"
#include "obd.h"
#include "scan.h"
#include "cam.h"
#include "config.h"
#include "fonts.h"
#include <math.h>
#if DEMO_MODE
#include "demo.h"
#endif

// ---------------------------------------------------------------------
//  State
// ---------------------------------------------------------------------
static LGFX* L = nullptr;
static LGFX_Sprite* S = nullptr;

enum Mode : uint8_t { M_BOOT, M_GAUGE, M_SETTINGS, M_CONFIRM, M_POWEROFF, M_IDLEOFF, M_MANUALOFF, M_DEMOSLEEP, M_SCAN, M_CAMERA };
static Mode mode = M_BOOT;
static uint32_t modeAt = 0;

static uint8_t page = 0;
static int8_t dtcIdx = -1;
static uint8_t cSel = 0;
static bool poIdle = false;
static bool gaugeMenu = false, editing = false;
static int8_t sel = 0;
static float sy = 0;
static uint32_t tapTimes[4];
static uint8_t tapN = 0;
static uint32_t lastInput = 0, noCanSince = 0, quietSince = 0, idleMs = 0, lastUpd = 0;
static int sleepLeftS = 0;
static float peak[G_COUNT];
static bool hasPeak[G_COUNT];
static char toastMsg[24];
static uint32_t toastUntil = 0;
static int appliedBright = -1;

static void setMode(Mode m) { mode = m; modeAt = millis(); }
static void toast(const char* m) { snprintf(toastMsg, sizeof toastMsg, "%s", m); toastUntil = millis() + 1300; }

// ---------------------------------------------------------------------
//  Colours and drawing helpers
// ---------------------------------------------------------------------
static constexpr uint32_t TRACK = 0x1b222a, TICK = 0x3a4652, LABEL = 0x8b98a7, UNIT = 0x9aa6b2,
                          FAINT = 0x6f7c89, INK = 0xf4f6f8, WARN = 0xff4d42, AMB = 0xffb11f,
                          OKG = 0x5be38a, PILL = 0x1a2129, PILLB = 0x2e3843, WARNZONE = 0x4a1f1d;
static constexpr float ARC0 = 135, SW = 270;
static constexpr uint32_t BOOT_MS = 5000, BOOT_SWEEP_MS = 4200;   // start-up screen time, ring sweep time   // gauge arc: 7:30 round to 4:30, clockwise

static uint16_t c565(uint32_t h) { return ((h >> 8) & 0xF800) | ((h >> 5) & 0x07E0) | ((h >> 3) & 0x001F); }
static uint32_t dim(uint32_t h, float a) {
  uint8_t r = ((h >> 16) & 255) * a, g = ((h >> 8) & 255) * a, b = (h & 255) * a;
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}
static uint32_t accent() { return ACCENTS[set.accent % 5]; }

static void arcSeg(int r, int w, float ARC0, float a1, uint32_t col) {
  if (a1 <= ARC0) return;
  while (ARC0 < 0) { ARC0 += 360; a1 += 360; }
  while (ARC0 >= 360) { ARC0 -= 360; a1 -= 360; }
  int r0 = r - w / 2, r1 = r + (w + 1) / 2 - 1;
  uint16_t c = c565(col);
  if (a1 > 360) { S->fillArc(120, 120, r0, r1, ARC0, 360, c); S->fillArc(120, 120, r0, r1, 0, a1 - 360, c); }
  else S->fillArc(120, 120, r0, r1, ARC0, a1, c);
}
static void arcCap(int r, int w, float a, uint32_t col) {
  float t = a * DEG_TO_RAD;
  S->fillCircle(120 + cosf(t) * r, 120 + sinf(t) * r, w / 2, c565(col));
}
static void arcRound(int r, int w, float ARC0, float a1, uint32_t col) {
  arcSeg(r, w, ARC0, a1, col); arcCap(r, w, ARC0, col); arcCap(r, w, a1, col);
}

// Smooth (anti-aliased) Montserrat, the simulator's font, made by tools/make-fonts.mjs.
// Each font has a base size in pixels; text(..., size) picks the generated size nearest
// base x size, so text is never scaled (scaling a bitmap font is what made it look rough).
enum Font : uint8_t { F_S, F_SB, F_M, F_L, F_XL };
static const float FONT_PX[] = {14, 13, 16, 22, 43};   // F_S is regular, the rest bold
static lgfx::PointerWrapper fontData[FONT_COUNT];
static lgfx::VLWfont fontObj[FONT_COUNT];
static bool fontReady[FONT_COUNT];
static void useFont(Font f, float size = 1) {
  int px = lroundf(FONT_PX[f] * size), best = 0, bestD = 1000;
  uint8_t bold = f != F_S;
  for (int i = 0; i < FONT_COUNT; i++) {
    if (FONT_TABLE[i].bold != bold) continue;
    int d = abs(FONT_TABLE[i].px - px);
    if (d < bestD) { bestD = d; best = i; }     // ties go to the smaller size (table is ascending)
  }
  if (!fontReady[best]) {
    fontData[best].set(FONT_TABLE[best].data);
    fontReady[best] = fontObj[best].loadFont(&fontData[best]);
  }
  S->setFont(&fontObj[best]);
  S->setTextSize(1);
}
static void text(const char* s, int x, int y, Font f, uint32_t col,
                 textdatum_t d = textdatum_t::middle_center, float size = 1) {
  useFont(f, size);
  S->setTextDatum(d);
  S->setTextColor(c565(col));
  S->drawString(s, x, y);
  S->setTextSize(1);
}
static int textW(const char* s, Font f, float size = 1) { useFont(f, size); int w = S->textWidth(s); S->setTextSize(1); return w; }
static void pill(int cx, int y, int w, int h, uint32_t fill, bool outline = false) {
  if (outline) S->drawRoundRect(cx - w / 2, y, w, h, h / 2, c565(fill));
  else S->fillRoundRect(cx - w / 2, y, w, h, h / 2, c565(fill));
}
// Unit text, with a drawn degree ring for temperatures (fonts have no degree sign).
static void unitText(const char* u, Kind k, int x, int y, Font f, uint32_t col) {
  text(u, x, y, f, col);
  if (k == K_TEMP) { int w = textW(u, f); S->drawCircle(x - w / 2 - 5, y - 5, 2, c565(col)); }
}
static void milIcon(int x, int y, uint32_t col) {
  uint16_t c = c565(col);
  S->fillRect(x - 7, y - 4, 13, 8, c); S->fillRect(x - 4, y - 7, 6, 3, c);
  S->fillRect(x - 11, y - 2, 4, 4, c); S->fillRect(x + 6, y - 3, 3, 6, c); S->fillRect(x + 9, y - 1, 2, 2, c);
}
static uint8_t wrapText(const char* s, int maxW, char out[][40], uint8_t maxLines) {
  uint8_t n = 0; char cur[40] = "";
  const char* p = s;
  while (*p && n < maxLines) {
    while (*p == ' ') p++;
    char word[24]; int wl = 0;
    while (*p && *p != ' ' && wl < 23) word[wl++] = *p++;
    word[wl] = 0;
    if (!wl) break;
    char trial[64];
    snprintf(trial, sizeof trial, "%s%s%s", cur, cur[0] ? " " : "", word);
    if (textW(trial, F_S) > maxW && cur[0]) { snprintf(out[n++], 40, "%s", cur); snprintf(cur, sizeof cur, "%s", word); }
    else snprintf(cur, sizeof cur, "%s", trial);
  }
  if (cur[0] && n < maxLines) snprintf(out[n++], 40, "%s", cur);
  return n;
}

// ---------------------------------------------------------------------
//  Data helpers
// ---------------------------------------------------------------------
static uint8_t pages(GaugeId* out) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < G_COUNT; i++) if (set.gauges[i]) out[n++] = (GaugeId)i;
  if (!n) out[n++] = G_QUAD;
  return n;
}
static GaugeId currentGauge() { GaugeId P[G_COUNT]; uint8_t n = pages(P); if (page >= n) page = 0; return P[page]; }
static bool valOk(GaugeId g) { return canActive() && car.have[g] && obdGaugeSupported(g); }
static bool idleCond() {
  if (!canActive() || !car.have[G_RPM]) return false;
  return car.v[G_RPM] < 50 || (set.idleWhen == 0 && car.have[G_SPD] && car.v[G_SPD] < 1);
}
static void clearCodes() {
#if DEMO_MODE
  demoClearCodes();
#else
  obdClearCodes();                // the answer arrives in uiUpdate()
#endif
}
static uint8_t warnings(const char** out) {
  uint8_t n = 0;
  if (!canActive()) return 0;
  if (valOk(G_CLT) && car.v[G_CLT] >= set.coolWarn) out[n++] = "Coolant hot";
  if (car.running() && valOk(G_VOLT) && car.v[G_VOLT] < 12.2f) out[n++] = "Battery low";
  if (valOk(G_VOLT) && car.v[G_VOLT] > 15.2f) out[n++] = "Overcharge";
  if (set.gauges[G_EGT] && valOk(G_EGT) && car.v[G_EGT] > 750) out[n++] = "Exhaust hot";
  if (set.gauges[G_TRN] && valOk(G_TRN) && car.v[G_TRN] > 120) out[n++] = "Trans hot";
  if (valOk(G_FUEL) && car.v[G_FUEL] < 10) out[n++] = "Fuel low";
  return n;
}

// Cold engine: below WARM_C with the engine running.
static constexpr uint32_t COLD = 0x62d0ff;
static constexpr int COLD_SHIFT_RPM = 2500;
static bool isCold() { return car.running() && valOk(G_CLT) && car.v[G_CLT] < WARM_C; }

// Thermostat check: after a while of steady driving the coolant should be
// warm. If it is not, the thermostat is probably stuck open (common on the OM642).
#if DEMO_MODE
static constexpr uint32_t THERMO_RUN_MS = 2 * 60000UL, THERMO_CRUISE_MS = 60000UL;
#else
static constexpr uint32_t THERMO_RUN_MS = 15 * 60000UL, THERMO_CRUISE_MS = 10 * 60000UL;
#endif
static uint32_t runMs = 0, cruiseMs = 0;
static bool thermoWarn = false;
static void thermoTrack(uint32_t dt) {
  if (!canActive() || !car.running()) { runMs = cruiseMs = 0; thermoWarn = false; return; }
  runMs += dt;
  if (valOk(G_SPD) && car.v[G_SPD] > 60) cruiseMs += dt;
  if (!valOk(G_CLT)) return;
  if (car.v[G_CLT] >= THERMO_C) thermoWarn = false;
  else if (runMs > THERMO_RUN_MS && cruiseMs > THERMO_CRUISE_MS) thermoWarn = true;
}

// ---------------------------------------------------------------------
//  Settings menu definition
// ---------------------------------------------------------------------
enum Field : uint8_t { SF_SPEED, SF_TEMP, SF_PRES, SF_BRIGHT, SF_NIGHT, SF_NIGHTBR, SF_COOL, SF_SHIFT, SF_ACCENT,
                       SF_SLEEP, SF_IDLE, SF_IDLEWHEN, SF_CAM, SF_GUIDES, SF_N };
static const char* const FIELD_LABEL[SF_N] = {"Speed", "Temperature", "Pressure", "Brightness", "Night mode",
                                               "Night bright", "Coolant warn", "Shift light", "Accent",
                                               "Sleep after", "Idle off", "Idle means", "Rear camera", "Guide lines"};
static const int16_t V_2[] = {0, 1}, V_3[] = {0, 1, 2}, V_BR[] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100},
                     V_SHIFT[] = {0, 2800, 3000, 3200, 3400, 3600, 3800, 4000, 4200, 4400}, V_ACC[] = {0, 1, 2, 3, 4},
                     V_SLEEP[] = {15, 30, 60, 120}, V_IDLE[] = {0, 5, 10, 15, 20, 30},
                     V_NBR[] = {5, 10, 15, 20, 30, 40, 50};
static int16_t V_COOL[21];
static const int16_t* fieldVals(Field f, uint8_t& n) {
  switch (f) {
    case SF_SPEED: case SF_TEMP: case SF_IDLEWHEN: case SF_NIGHT: case SF_CAM: case SF_GUIDES: n = 2; return V_2;
    case SF_NIGHTBR: n = 7; return V_NBR;
    case SF_PRES: n = 3; return V_3;
    case SF_BRIGHT: n = 10; return V_BR;
    case SF_COOL: n = 21; return V_COOL;
    case SF_SHIFT: n = 10; return V_SHIFT;
    case SF_ACCENT: n = 5; return V_ACC;
    case SF_SLEEP: n = 4; return V_SLEEP;
    default: n = 6; return V_IDLE;
  }
}
static int getField(Field f) {
  switch (f) {
    case SF_SPEED: return set.speedU; case SF_TEMP: return set.tempU; case SF_PRES: return set.presU;
    case SF_BRIGHT: return set.bright; case SF_NIGHT: return set.night; case SF_NIGHTBR: return set.nightBr;
    case SF_COOL: return set.coolWarn; case SF_SHIFT: return set.shift;
    case SF_ACCENT: return set.accent; case SF_SLEEP: return set.sleepS; case SF_IDLE: return set.idleMin;
    case SF_CAM: return set.cam; case SF_GUIDES: return set.guides;
    default: return set.idleWhen;
  }
}
static void setField(Field f, int v) {
  switch (f) {
    case SF_SPEED: set.speedU = v; break; case SF_TEMP: set.tempU = v; break; case SF_PRES: set.presU = v; break;
    case SF_BRIGHT: set.bright = v; break; case SF_NIGHT: set.night = v; break; case SF_NIGHTBR: set.nightBr = v; break;
    case SF_COOL: set.coolWarn = v; break; case SF_SHIFT: set.shift = v; break;
    case SF_ACCENT: set.accent = v; break; case SF_SLEEP: set.sleepS = v; break; case SF_IDLE: set.idleMin = v; break;
    case SF_CAM: set.cam = v; break; case SF_GUIDES: set.guides = v; break;
    default: set.idleWhen = v; break;
  }
}
static void fieldText(Field f, int v, char* o, size_t n) {
  static const char* const PRES[] = {"psi", "bar", "kPa"};
  switch (f) {
    case SF_SPEED: snprintf(o, n, "%s", v ? "km/h" : "mph"); break;
    case SF_TEMP: snprintf(o, n, "%s", v ? "C" : "F"); break;
    case SF_PRES: snprintf(o, n, "%s", PRES[v % 3]); break;
    case SF_BRIGHT: case SF_NIGHTBR: snprintf(o, n, "%d%%", v); break;
    case SF_NIGHT: case SF_CAM: case SF_GUIDES: snprintf(o, n, "%s", v ? "On" : "Off"); break;
    case SF_COOL: if (set.tempU) snprintf(o, n, "%d C", v); else snprintf(o, n, "%d F", (int)lroundf(v * 1.8f + 32)); break;
    case SF_SHIFT: if (v) snprintf(o, n, "%d rpm", v); else snprintf(o, n, "Off"); break;
    case SF_ACCENT: snprintf(o, n, "%s", ACCENT_NAMES[v % 5]); break;
    case SF_SLEEP: if (v < 60) snprintf(o, n, "%d s", v); else snprintf(o, n, "%d min", v / 60); break;
    case SF_IDLE: if (v) snprintf(o, n, "%d min", v); else snprintf(o, n, "Off"); break;
    default: snprintf(o, n, "%s", v ? "Engine off" : "Stop or off"); break;
  }
}
// Main menu = the fields, then three actions.
static constexpr uint8_t MAIN_N = SF_N + 5;
static const char* const ACTIONS[5] = {"Gauges", "Reset peaks", "Car scan", "Record tool", "Save and exit"};

// ---------------------------------------------------------------------
//  Screens
// ---------------------------------------------------------------------
static void drawArcGauge(GaugeId g) {
  const GaugeDef& d = GAUGES[g];
  uint32_t ac = accent();
  bool can = canActive(), sup = obdGaugeSupported(g), have = can && sup && car.have[g];
  float v = car.v[g], fr = constrain((v - d.min) / (d.max - d.min), 0.0f, 1.0f);
  float w = warnLevel(g);
  bool hot = have && !isnan(w) && v >= w;

  arcSeg(98, 12, ARC0, ARC0 + SW, TRACK);
  if (!isnan(w)) arcSeg(98, 12, ARC0 + SW * constrain((w - d.min) / (d.max - d.min), 0.0f, 1.0f), ARC0 + SW, WARNZONE);
  for (int i = 0; i <= 20; i++) {
    float a = ARC0 + SW * i / 20;
    if (i % 5 == 0) arcSeg(81, 10, a - 0.7f, a + 0.7f, TICK); else arcSeg(83, 6, a - 0.4f, a + 0.4f, TICK);
  }
  if (have && fr > 0.004f) arcRound(98, 12, ARC0, ARC0 + SW * fr, hot ? WARN : ac);
  if (have && hasPeak[g]) {
    float a = (ARC0 + SW * constrain((peak[g] - d.min) / (d.max - d.min), 0.0f, 1.0f));
    arcSeg(98, 18, a - 0.8f, a + 0.8f, INK);
  }

  text(d.label, 120, 70, F_SB, LABEL);
  char num[16];
  const char* unit = formatValue(d.kind, v, num, sizeof num);
  if (!have) snprintf(num, sizeof num, "%s", (can && !sup) ? "n/a" : "--");
  size_t len = strlen(num);
  text(num, 120, 116, F_XL, hot ? WARN : INK, textdatum_t::middle_center, len <= 3 ? 1.2f : len == 4 ? 1.0f : 0.85f);
  unitText(unit, d.kind, 120, 154, F_S, UNIT);

  char l3[40] = "";
  uint32_t col = FAINT;
  if (!can) snprintf(l3, sizeof l3, "No CAN data - sleep %d s", sleepLeftS);
  else if (!sup) snprintf(l3, sizeof l3, "%s", d.mercedes ? "Needs Mercedes request" : "Not reported by ECU");
  else if (g == G_DPF && car.dpfRegen) { snprintf(l3, sizeof l3, "Regen active"); col = ac; }
  else if (have && hasPeak[g]) { char p[16]; const char* u = formatValue(d.kind, peak[g], p, sizeof p); snprintf(l3, sizeof l3, "Peak %s %s", p, u); }
  if (l3[0]) text(l3, 120, 180, F_S, col, textdatum_t::middle_center, 0.85f);
}

// Overview, laid out like a cluster: tach sweep round the edge, speed big in the middle,
// RPM read-out under it, boost and coolant as small bar gauges along the bottom.
// Same layout as drawQuad() in the simulator.
static void drawQuad() {
  bool can = canActive();
  constexpr int R = 104;
  constexpr float RMAX = 5000, RED = 4200;
  auto ang = [](float r) { return ARC0 + SW * constrain(r / RMAX, 0.0f, 1.0f); };

  // Tach: track, red zone, ticks with 1-4 (x1000), then the sweep.
  arcSeg(R, 8, ARC0, ARC0 + SW, TRACK);
  arcSeg(R, 8, ang(RED), ARC0 + SW, WARNZONE);
  for (int k = 0; k <= RMAX; k += 500) {
    float a = ang(k) * DEG_TO_RAD, cs = cosf(a), sn = sinf(a);
    bool big = k % 1000 == 0;
    int r0 = big ? 91 : 94;
    uint16_t col = c565(k >= RED ? 0x8a3a35 : TICK);
    if (big) S->drawWideLine(120 + cs * r0, 120 + sn * r0, 120 + cs * 97, 120 + sn * 97, 1.0f, col);
    else S->drawLine(120 + cs * r0, 120 + sn * r0, 120 + cs * 97, 120 + sn * 97, col);
    if (big && k && k < RMAX) {
      char n[2] = {(char)('0' + k / 1000), 0};
      text(n, 120 + cs * 82, 120 + sn * 82, F_S, FAINT, textdatum_t::middle_center, 0.7f);
    }
  }
  float rpm = valOk(G_RPM) ? car.v[G_RPM] : 0;
  bool shift = set.shift && rpm >= set.shift;
  if (rpm > 20) arcSeg(R, 8, ARC0, ang(rpm), shift || rpm >= RED ? WARN : accent());

  // Speed: the biggest number on the screen.
  char num[16], unit[12];
  snprintf(unit, sizeof unit, "%s", formatValue(K_SPEED, car.v[G_SPD], num, sizeof num));
  if (!valOk(G_SPD)) snprintf(num, sizeof num, "--");
  text(num, 120, 90, F_XL, INK, textdatum_t::middle_center, strlen(num) > 3 ? 1.15f : 1.45f);
  text(unit, 120, 126, F_S, UNIT, textdatum_t::middle_center, 0.85f);

  // RPM read-out, second size.
  if (valOk(G_RPM)) snprintf(num, sizeof num, "%d", (int)(rpm / 10 + 0.5f) * 10); else snprintf(num, sizeof num, "--");
  int rw = textW(num, F_L), uw = textW(" rpm", F_S, 0.85f), rx = 120 - (rw + uw) / 2;
  text(num, rx, 151, F_L, shift ? WARN : INK, textdatum_t::middle_left);
  text(" rpm", rx + rw, 155, F_S, UNIT, textdatum_t::middle_left, 0.85f);

  // Boost and coolant: same size, small bar gauges.
  struct Cell { GaugeId g; const char* lab; int x; } cells[] = {{G_BST, "BOOST", 84}, {G_CLT, "COOLANT", 156}};
  for (auto& c : cells) {
    const GaugeDef& d = GAUGES[c.g];
    bool have = valOk(c.g);
    float v = car.v[c.g], w = warnLevel(c.g);
    bool hot = have && !isnan(w) && v >= w;
    bool coldC = have && c.g == G_CLT && v < WARM_C;
    uint32_t col = hot ? WARN : coldC ? COLD : accent();
    // Temperatures get a drawn degree ring in front of the unit (the fonts have no degree sign).
    bool temp = d.kind == K_TEMP;
    snprintf(unit, sizeof unit, "%s", formatValue(d.kind, v, num, sizeof num));
    if (!have) snprintf(num, sizeof num, "--");
    text(c.lab, c.x, 172, F_SB, LABEL, textdatum_t::middle_center, 0.6f);
    int gap = temp ? 10 : 4;
    int vw = textW(num, F_M), w2 = gap + textW(unit, F_S, 0.8f), vx = c.x - (vw + w2) / 2;
    text(num, vx, 189, F_M, hot ? WARN : INK, textdatum_t::middle_left);
    if (temp) S->drawCircle(vx + vw + 5, 185, 2, c565(UNIT));
    text(unit, vx + vw + gap, 191, F_S, UNIT, textdatum_t::middle_left, 0.8f);
    S->fillRoundRect(c.x - 24, 198, 48, 4, 2, c565(TRACK));
    if (have) {
      float f = constrain((v - d.min) / (d.max - d.min), 0.0f, 1.0f);
      if (f > 0.02f) S->fillRoundRect(c.x - 24, 198, max(4, (int)(48 * f)), 4, 2, c565(col));
    }
  }
  if (!can) { char t[32]; snprintf(t, sizeof t, "No CAN - sleep %d s", sleepLeftS); text(t, 120, 214, F_S, FAINT, textdatum_t::middle_center, 0.85f); }
}

static void drawDtc() {
  bool can = canActive();
  uint8_t stored = car.storedCount(), pend = car.dtcN - stored;
  // Ring at r=106 so the text block (y 46..192) stays inside it.
  constexpr int R = 106;
  if (!can) {
    arcSeg(R, 3, 0, 360, TRACK);
    text("Trouble codes", 120, 66, F_SB, LABEL);
    text("--", 120, 116, F_XL, INK);
    char t[32]; snprintf(t, sizeof t, "No CAN - sleep %d s", sleepLeftS);
    text(t, 120, 172, F_S, FAINT, textdatum_t::middle_center, 0.85f);
    return;
  }
  if (dtcIdx >= car.dtcN) dtcIdx = -1;
  if (dtcIdx < 0) {
    arcSeg(R, 3, 0, 360, stored ? AMB : car.dtcN ? TICK : OKG);
    text("Trouble codes", 120, 58, F_SB, LABEL);
    if (!car.dtcRead) { text("Reading...", 120, 116, F_M, UNIT); return; }
    if (!car.dtcN) {
      text("No codes", 120, 110, F_L, OKG);
      text("Check-engine light off", 120, 142, F_S, UNIT, textdatum_t::middle_center, 0.9f);
      return;
    }
    milIcon(120, 84, stored ? AMB : FAINT);
    char n[6]; snprintf(n, sizeof n, "%u", stored);
    text(n, 120, 118, F_XL, stored ? AMB : INK);
    text(stored == 1 ? "stored code" : "stored codes", 120, 148, F_S, UNIT, textdatum_t::middle_center, 0.95f);
    char t[40]; snprintf(t, sizeof t, "%u pending - light %s", pend, stored ? "on" : "off");
    text(t, 120, 168, F_S, FAINT, textdatum_t::middle_center, 0.8f);
    text("Tap: view - Hold: clear", 120, 186, F_S, FAINT, textdatum_t::middle_center, 0.8f);
    return;
  }
  const Dtc& d = car.dtc[dtcIdx];
  arcSeg(R, 3, 0, 360, d.stored ? AMB : TICK);
  char t[24]; snprintf(t, sizeof t, "Code %d of %u", dtcIdx + 1, car.dtcN);
  text(t, 120, 48, F_SB, LABEL, textdatum_t::middle_center, 0.85f);
  text(d.code, 120, 78, F_L, d.stored ? AMB : INK, textdatum_t::middle_center, 1.05f);
  const char* lab = d.stored ? "Stored" : "Pending";
  int w = textW(lab, F_SB, 0.8f) + 20;
  if (d.stored) pill(120, 96, w, 19, AMB); else pill(120, 96, w, 19, FAINT, true);
  text(lab, 120, 106, F_SB, d.stored ? 0x2a1a00 : UNIT, textdatum_t::middle_center, 0.8f);
  char lines[3][40];
  const char* hint = dtcHint(d.code);
  uint8_t n = wrapText(dtcDescription(d.code), 180, lines, hint ? 2 : 3);   // measured at full size, drawn at 0.85
  int y = 134;
  for (uint8_t i = 0; i < n; i++, y += 16) text(lines[i], 120, y, F_S, 0xe9edf1, textdatum_t::middle_center, 0.85f);
  if (hint) {
    // Likely cause on this engine, in amber so it reads as advice.
    char h[64]; snprintf(h, sizeof h, "Often: %s", hint);
    uint8_t m = wrapText(h, 170, lines, 2);                                // drawn at 0.8: about 136 px wide
    y += 4;
    for (uint8_t i = 0; i < m; i++, y += 15) text(lines[i], 120, y, F_S, 0xd9a441, textdatum_t::middle_center, 0.8f);
  } else text("Tap for next", 120, 188, F_S, FAINT, textdatum_t::middle_center, 0.8f);
}

// Six glow plugs as two banks of three (OM642: 1-3 right bank, 4-6 left).
// Status comes from the trouble codes; live per-plug data needs a Mercedes request.
static void drawGlow() {
  text("Glow plugs", 120, 50, F_SB, LABEL);
  if (!canActive()) {
    char t[32]; snprintf(t, sizeof t, "No CAN - sleep %d s", sleepLeftS);
    text("--", 120, 116, F_XL, INK);
    text(t, 120, 180, F_S, FAINT, textdatum_t::middle_center, 0.85f);
    return;
  }
  if (!car.dtcRead) { text("Reading...", 120, 116, F_M, UNIT); return; }
  uint8_t bad = 0, pend = 0;
  for (uint8_t c = 1; c <= 6; c++) {
    uint8_t st = glowPlugState(c);
    bad += st == 2; pend += st == 1;
    int x = 80 + ((c - 1) % 3) * 40, y = c <= 3 ? 96 : 140;
    uint32_t ring = st == 2 ? WARN : st == 1 ? AMB : OKG;
    S->fillCircle(x, y, 16, c565(st == 2 ? WARN : dim(ring, 0.18f)));
    S->drawCircle(x, y, 16, c565(ring));
    char n[2] = {char('0' + c), 0};
    text(n, x, y + 1, F_SB, st == 2 ? 0xffffff : INK);
  }
  text("R", 46, 97, F_S, FAINT, textdatum_t::middle_center, 0.85f);
  text("L", 46, 141, F_S, FAINT, textdatum_t::middle_center, 0.85f);

  uint8_t mod = glowModuleState();
  char t[32]; uint32_t col;
  if (mod == 2) { snprintf(t, sizeof t, "Glow module fault"); col = WARN; }
  else if (bad) { snprintf(t, sizeof t, "%u plug%s failed", bad, bad == 1 ? "" : "s"); col = WARN; }
  else if (pend || mod == 1) { snprintf(t, sizeof t, "%u pending", pend + (mod == 1)); col = AMB; }
  else { snprintf(t, sizeof t, "All plugs OK"); col = OKG; }
  text(t, 120, 178, F_SB, col, textdatum_t::middle_center, 0.95f);
  text("From trouble codes", 120, 198, F_S, FAINT, textdatum_t::middle_center, 0.8f);
}

static void drawGauges() {
  GaugeId P[G_COUNT];
  uint8_t n = pages(P);
  if (page >= n) page = 0;
  GaugeId g = P[page];
  if (g == G_QUAD) drawQuad(); else if (g == G_DTC) drawDtc(); else if (g == G_GLOW) drawGlow(); else drawArcGauge(g);

  if (n > 1 && canActive()) {
    int x0 = 120 - (n - 1) * 9 / 2;
    for (uint8_t i = 0; i < n; i++) S->fillCircle(x0 + i * 9, 214, i == page ? 3 : 2, c565(i == page ? accent() : TICK));
  }
  if (canActive() && car.storedCount() && g != G_DTC) milIcon(120, 229, AMB);
  uint32_t now = millis();
  // Shift light. While the engine is cold it trips earlier and in ice blue.
  bool cold = isCold();
  int shiftAt = cold ? min<int>(set.shift, COLD_SHIFT_RPM) : set.shift;
  if (canActive() && set.shift && valOk(G_RPM) && car.v[G_RPM] >= shiftAt && (now / 90) % 2 == 0)
    arcSeg(116, 7, 0, 360, cold ? COLD : accent());
  const char* W[8];
  uint8_t wn = warnings(W);
  if (wn) {
    float p = (sinf(now / 180.0f) + 1) / 2;
    arcSeg(116, 6, 0, 360, dim(WARN, 0.35f + 0.6f * p));
    const char* t = W[(now / 1600) % wn];
    int w = textW(t, F_SB, 0.9f) + 22;
    pill(120, 34, w, 22, WARN);
    text(t, 120, 45, F_SB, 0xffffff, textdatum_t::middle_center, 0.9f);
    return;
  }
  // Advice, quieter than a warning: no pulsing ring.
  const char* N[4]; uint32_t NC[4]; uint8_t nn = 0;
  if (canActive() && car.dpfRegen && car.running()) { N[nn] = "DPF regen"; NC[nn++] = AMB; N[nn] = "Keep driving"; NC[nn++] = AMB; }
  else if (thermoWarn) { N[nn] = "Thermostat?"; NC[nn++] = AMB; N[nn] = "Runs too cool"; NC[nn++] = AMB; }
  else if (cold && car.running()) { N[nn] = "Warming up"; NC[nn++] = COLD; }
  if (nn) {
    uint8_t i = (now / 1600) % nn;
    int w = textW(N[i], F_SB, 0.9f) + 22;
    pill(120, 34, w, 22, NC[i]);
    text(N[i], 120, 45, F_SB, 0x10141a, textdatum_t::middle_center, 0.9f);
  }
}

static void drawSettings() {
  uint32_t ac = accent();
  uint8_t n = gaugeMenu ? G_COUNT + 1 : MAIN_N;
  sy += (sel - sy) * 0.3f;
  text(gaugeMenu ? "Gauges" : "Settings", 120, 26, F_SB, LABEL, textdatum_t::middle_center, 0.9f);
  for (uint8_t i = 0; i < n; i++) {
    float d = i - sy;
    if (fabsf(d) > 2.5f) continue;
    int y = 120 + d * 34;
    float half = sqrtf(fmaxf(0, 112 * 112 - (y - 120) * (y - 120)));
    int xl = 120 - half + 18, xr = 120 + half - 18;
    bool cur = i == sel;
    float a = constrain(1 - fabsf(d) * 0.27f, 0.12f, 1.0f);
    if (cur) {
      S->fillRoundRect(xl - 9, y - 15, xr - xl + 18, 30, 15, c565(PILL));
      S->drawRoundRect(xl - 9, y - 15, xr - xl + 18, 30, 15, c565(editing ? ac : PILLB));
    }
    char label[24], val[24] = "";
    uint32_t lc = 0xe9edf1, vc = LABEL;
    if (gaugeMenu) {
      if (i == G_COUNT) snprintf(label, sizeof label, "Back");
      else { snprintf(label, sizeof label, "%s", GAUGES[i].label); bool on = set.gauges[i]; snprintf(val, sizeof val, on ? "On" : "Off"); vc = on ? ac : FAINT; }
    } else if (i < SF_N) {
      snprintf(label, sizeof label, "%s", FIELD_LABEL[i]);
      fieldText((Field)i, getField((Field)i), val, sizeof val);
      if (cur && editing) { char t[24]; snprintf(t, sizeof t, "< %s >", val); snprintf(val, sizeof val, "%s", t); vc = ac; }
    } else {
      snprintf(label, sizeof label, "%s", ACTIONS[i - SF_N]);
      if (i == SF_N) snprintf(val, sizeof val, ">");
      if (i == MAIN_N - 1) lc = ac;
    }
    text(label, xl, y, cur ? F_SB : F_S, dim(lc, a), textdatum_t::middle_left, cur ? 1.0f : 0.9f);
    if (val[0]) text(val, xr, y, F_SB, dim(vc, a), textdatum_t::middle_right, cur ? 1.0f : 0.9f);
  }
  text(editing ? "Turn to change - tap to set" : "Hold to save and exit", 120, 216, F_S, FAINT, textdatum_t::middle_center, 0.85f);
}

static void drawConfirm() {
  arcSeg(106, 3, 0, 360, AMB);
  text("Clear codes?", 120, 66, F_M, INK);
  text("Turns the light off and also", 120, 96, F_S, UNIT, textdatum_t::middle_center, 0.85f);
  text("resets emissions readiness", 120, 112, F_S, UNIT, textdatum_t::middle_center, 0.85f);
  const char* opt[2] = {"Cancel", "Clear"};
  for (uint8_t i = 0; i < 2; i++) {
    int x = i ? 162 : 78;
    bool on = cSel == i;
    if (on) pill(x, 138, 72, 30, i ? WARN : accent()); else { pill(x, 138, 72, 30, PILL); pill(x, 138, 72, 30, PILLB, true); }
    text(opt[i], x, 153, F_SB, on ? (i ? 0xffffff : 0x04202c) : UNIT);
  }
  text("Turn: choose - Tap: confirm", 120, 186, F_S, FAINT, textdatum_t::middle_center, 0.8f);
}

static void drawPowerOff() {
  uint32_t el = millis() - modeAt;
  float p = constrain(el / 3000.0f, 0.0f, 1.0f);
  int left = max(1, 3 - (int)(el / 1000));
  arcSeg(98, 6, ARC0, ARC0 + SW, TRACK);
  if (p < 1) arcRound(98, 6, ARC0, ARC0 + SW * (1 - p), UNIT);
  char t[24];
  if (poIdle) snprintf(t, sizeof t, "Idle %u min", set.idleMin); else snprintf(t, sizeof t, "Powering off");
  text(t, 120, 74, F_SB, 0xe9edf1);
  char n[4]; snprintf(n, sizeof n, "%d", left);
  text(n, 120, 118, F_XL, INK, textdatum_t::middle_center, 1.2f);
  text(poIdle ? "Turn the knob to keep on" : "Turn the knob to cancel", 120, 160, F_S, UNIT, textdatum_t::middle_center, 0.9f);
  text(poIdle ? "Back on when you drive" : "Wakes on the next drive", 120, 180, F_S, FAINT, textdatum_t::middle_center, 0.85f);
}

// Silver three-pointed star in a ring. Each arm is two triangles, one light
// and one dark, so it reads as a bevelled metal badge. `a` fades it in.
static void drawStar(int cx, int cy, int R, float a) {
  static constexpr uint32_t RING_HI = 0xe6e9ed, RING_MID = 0xaab1b9, RING_LO = 0x6b737c,
                            ARM_HI = 0xf2f4f6, ARM_LO = 0x8d959e;
  // Ring: dark outer edge, bright face, dark inner edge.
  S->fillArc(cx, cy, R, R - 2, 0, 360, c565(dim(RING_LO, a)));
  S->fillArc(cx, cy, R - 2, R - 6, 0, 360, c565(dim(RING_MID, a)));
  S->fillArc(cx, cy, R - 3, R - 5, 200, 340, c565(dim(RING_HI, a)));   // top highlight
  S->fillArc(cx, cy, R - 6, R - 7, 0, 360, c565(dim(RING_LO, a)));

  float tipR = R - 7, waistR = R * 0.17f;
  for (int i = 0; i < 3; i++) {
    float arm = (-90 + 120 * i) * DEG_TO_RAD;
    float wl = arm - 60 * DEG_TO_RAD, wr = arm + 60 * DEG_TO_RAD;
    int tx = cx + cosf(arm) * tipR, ty = cy + sinf(arm) * tipR;
    int lx = cx + cosf(wl) * waistR, ly = cy + sinf(wl) * waistR;
    int rx = cx + cosf(wr) * waistR, ry = cy + sinf(wr) * waistR;
    S->fillTriangle(cx, cy, tx, ty, lx, ly, c565(dim(ARM_HI, a)));
    S->fillTriangle(cx, cy, tx, ty, rx, ry, c565(dim(ARM_LO, a)));
  }
}

static void drawBoot() {
  uint32_t t = millis() - modeAt;
  float k = constrain(t / (float)BOOT_SWEEP_MS, 0.0f, 1.0f), e = 1 - powf(1 - k, 3);
  float fade = constrain(t / 1200.0f, 0.0f, 1.0f);
  arcSeg(98, 4, ARC0, ARC0 + SW, TRACK);
  if (e > 0.01f) arcRound(98, 4, ARC0, ARC0 + SW * e, accent());
  drawStar(120, 102, 56, fade);
  text("ML320 CDI", 120, 182, F_S, dim(INK, fade), textdatum_t::middle_center, 1.0f);
  text(canActive() ? "Connecting to CAN..." : "Waiting for CAN...", 120, 204, F_S, FAINT, textdatum_t::middle_center, 0.8f);
}

// Rear camera view: the picture full screen, with optional parking guide lines.
// Lines are fixed (not steering-linked): red = very close, amber = close, green = room to go.
static bool camDismissed = false;   // tapped away for this reverse
static void drawCamera() {
  camDraw(S);
  if (set.guides) {
    struct Band { int y0, y1; uint32_t col; } bands[] = {{232, 196, WARN}, {196, 162, AMB}, {162, 126, OKG}};
    auto xl = [](int y) { return 54 + (232 - y) * 34 / 106; };   // left line: 54,232 -> 88,126
    for (auto& b : bands) {
      uint16_t c = c565(b.col);
      S->drawWideLine(xl(b.y0), b.y0, xl(b.y1), b.y1, 1.5f, c);
      S->drawWideLine(240 - xl(b.y0), b.y0, 240 - xl(b.y1), b.y1, 1.5f, c);
      S->drawWideLine(xl(b.y1), b.y1, xl(b.y1) + 14, b.y1, 1.5f, c);
      S->drawWideLine(240 - xl(b.y1), b.y1, 240 - xl(b.y1) - 14, b.y1, 1.5f, c);
    }
  }
  S->fillRoundRect(100, 14, 40, 18, 9, c565(0x000000));
  text("REAR", 120, 23, F_SB, INK, textdatum_t::middle_center, 0.7f);
}

// Car scan screen. Text stays inside the ring (y 46..192), as on the codes page.
static void drawScan() {
  const ScanStatus& s = scanStatus();
  uint32_t now = millis(), el = now - s.phaseStart;
  float p = 0;
  uint32_t col = accent();
  char l1[32] = "", l2[32] = "", l3[32] = "";
  switch (s.phase) {
    case SC_LISTEN:
      p = constrain(el / (float)max<uint32_t>(s.listenMs, 1), 0.0f, 1.0f);
      snprintf(l1, sizeof l1, s.tool ? "Recording" : "Listening");
      if (s.tool) snprintf(l2, sizeof l2, "%lu:%02lu", (unsigned long)(el / 60000), (unsigned long)(el / 1000 % 60));
      else snprintf(l2, sizeof l2, "%lu s", (unsigned long)((s.listenMs - min(el, s.listenMs)) / 1000));
      snprintf(l3, sizeof l3, "%lu frames - %u IDs", (unsigned long)s.frames, s.ids);
      break;
    case SC_DISCOVER:
      p = s.pidsTotal ? s.pidsDone / (float)s.pidsTotal : 0;
      snprintf(l1, sizeof l1, "Asking the car");
      snprintf(l2, sizeof l2, "%u / %u", s.pidsDone, s.pidsTotal);
      snprintf(l3, sizeof l3, "%u computer%s answered", s.ecus, s.ecus == 1 ? "" : "s");
      break;
    case SC_SAVING:
      p = s.saveTotal ? s.saveDone / (float)s.saveTotal : 0;
      snprintf(l1, sizeof l1, "Saving");
      snprintf(l2, sizeof l2, "%d%%", (int)(p * 100));
      snprintf(l3, sizeof l3, "Keep the power on");
      break;
    case SC_DONE:
      p = 1; col = OKG;
      snprintf(l1, sizeof l1, "Saved");
      snprintf(l2, sizeof l2, "%u IDs", s.ids);
      if (s.tool) snprintf(l3, sizeof l3, "%lu frames", (unsigned long)s.frames);
      else snprintf(l3, sizeof l3, "%u computer%s - %u PIDs", s.ecus, s.ecus == 1 ? "" : "s", s.pidsTotal);
      break;
    default:
      p = 1; col = WARN;
      snprintf(l1, sizeof l1, "Scan failed");
      snprintf(l3, sizeof l3, "%s", s.msg);
      break;
  }
  arcSeg(106, 4, 0, 360, TRACK);
  if (p > 0.005f) arcSeg(106, 4, 270, 270 + 360 * p, col);
  text(s.tool ? "Record tool" : "Car scan", 120, 58, F_SB, LABEL);
  text(l1, 120, 88, F_M, INK);
  if (l2[0]) text(l2, 120, 122, F_L, col == WARN ? WARN : INK);
  text(l3, 120, 154, F_S, UNIT, textdatum_t::middle_center, 0.85f);
  bool busy = scanBusy();
  text(busy ? (s.phase == SC_SAVING ? "Please wait" : "Tap to stop") : "Tap to exit",
       120, 180, F_S, FAINT, textdatum_t::middle_center, 0.8f);
}

void uiStartScan(bool tool) {
  editing = false; gaugeMenu = false;
  setMode(M_SCAN);
  scanStart(tool);
}

static void scanExit() {
  setMode(M_GAUGE);
  noCanSince = 0; lastInput = millis();   // give the car time to answer again
#if !DEMO_MODE
  obdBegin();                     // back to normal polling
#endif
}

// ---------------------------------------------------------------------
//  Input handling
// ---------------------------------------------------------------------
// Knob click on the gauges: click = Overview, hold = night mode, double = camera.
static void clickEvent(const Event& e) {
  GaugeId P[G_COUNT];
  uint8_t n = pages(P);
  if (e.type == EV_CLICK) {
    uint8_t to = 0;
    for (uint8_t i = 0; i < n; i++) if (P[i] == G_QUAD) to = i;
    if (page != to) { page = to; dtcIdx = -1; obdSetFocus(P[page]); }
    return;
  }
  if (e.type == EV_CLICK_HOLD) {
    set.night = !set.night;
    settingsSave();
    toast(set.night ? "Night mode on" : "Night mode off");
    return;
  }
  if (e.type == EV_DCLICK) {                // the first click already went to the Overview
    if (!set.cam) toast("Camera is off");
    else if (!camLive()) toast("No camera");
    else camDismissed = false;               // uiUpdate switches to it
  }
}

static void gaugeEvent(const Event& e) {
  if (e.type >= EV_CLICK) { clickEvent(e); return; }
  GaugeId P[G_COUNT];
  uint8_t n = pages(P);
  if (page >= n) page = 0;
  uint32_t now = millis();
  if (e.type == EV_ROT) {
    page = (page + e.dir + n) % n;
    dtcIdx = -1;
    obdSetFocus(P[page]);
    return;
  }
  if (e.type == EV_TAP) {                  // four quick taps = power off
    tapTimes[tapN % 4] = now;
    tapN++;
    if (tapN >= 4 && now - tapTimes[(tapN - 4) % 4] <= MULTITAP_MS) {
      tapN = 0; poIdle = false; setMode(M_POWEROFF);
      Serial.println("[ui] four taps: powering off");
      return;
    }
  }
  GaugeId g = P[page];
  if (g == G_DTC && canActive()) {
    if (e.type == EV_TAP) { if (car.dtcN) dtcIdx = dtcIdx + 1 >= car.dtcN ? -1 : dtcIdx + 1; return; }
    if (e.type == EV_HOLD && car.dtcN) { cSel = 0; setMode(M_CONFIRM); return; }
  }
  if (e.type == EV_TAP) {
    if (GAUGES[g].kind != K_NONE) { hasPeak[g] = false; toast("Peak reset"); }
    return;
  }
  if (e.type == EV_HOLD) { gaugeMenu = false; editing = false; sel = 0; sy = 0; setMode(M_SETTINGS); }
}

static void settingsEvent(const Event& e) {
  if (e.type == EV_HOLD) { editing = false; settingsSave(); toast("Saved"); setMode(M_GAUGE); return; }
  uint8_t n = gaugeMenu ? G_COUNT + 1 : MAIN_N;
  if (e.type == EV_ROT) {
    if (editing) {
      Field f = (Field)sel;
      uint8_t cnt; const int16_t* vals = fieldVals(f, cnt);
      int cur = getField(f), idx = 0;
      for (uint8_t i = 0; i < cnt; i++) if (vals[i] == cur) idx = i;
      idx = constrain(idx + e.dir, 0, cnt - 1);
      setField(f, vals[idx]);
    } else sel = constrain(sel + e.dir, 0, n - 1);
    return;
  }
  // tap
  if (gaugeMenu) {
    if (sel == G_COUNT) { gaugeMenu = false; sel = SF_N; sy = sel; return; }
    bool on = !set.gauges[sel];
    if (!on) { uint8_t cnt = 0; for (bool b : set.gauges) cnt += b; if (cnt < 2) { toast("Keep one gauge"); return; } }
    set.gauges[sel] = on;
    page = 0;
    settingsSave();
    return;
  }
  if (sel < SF_N) { editing = !editing; if (!editing) settingsSave(); return; }
  switch (sel - SF_N) {
    case 0: gaugeMenu = true; sel = 0; sy = 0; break;
    case 1: for (bool& b : hasPeak) b = false; toast("Peaks cleared"); break;
    case 2: settingsSave(); uiStartScan(false); break;
    case 3: settingsSave(); uiStartScan(true); break;
    case 4: settingsSave(); toast("Saved"); setMode(M_GAUGE); break;
  }
}

void uiEvent(const Event& ev) {
  lastInput = millis();
  idleMs = 0;
  // Outside the gauges and the camera, a knob click works like a touch.
  Event e = ev;
  if (mode != M_GAUGE && mode != M_CAMERA) {
    if (e.type == EV_CLICK || e.type == EV_DCLICK) e.type = EV_TAP;
    else if (e.type == EV_CLICK_HOLD) e.type = EV_HOLD;
  }
  switch (mode) {
    case M_IDLEOFF:   setMode(M_GAUGE); return;
    case M_MANUALOFF:
    case M_DEMOSLEEP: setMode(M_BOOT); return;
    case M_BOOT:      return;
    case M_POWEROFF:  if (e.type == EV_ROT) { tapN = 0; setMode(M_GAUGE); } return;
    case M_CONFIRM:
      if (e.type == EV_ROT) cSel = constrain(cSel + e.dir, 0, 1);
      else if (e.type == EV_HOLD || !cSel) setMode(M_GAUGE);
      else {
        clearCodes(); dtcIdx = -1;
#if DEMO_MODE
        toast("Codes cleared");
#else
        toast("Clearing...");
#endif
        setMode(M_GAUGE);
      }
      return;
    case M_GAUGE:     gaugeEvent(e); return;
    case M_SETTINGS:  settingsEvent(e); return;
    case M_CAMERA:      // tap or click: back to the gauges until the next time you reverse
      if (e.type == EV_CLICK_HOLD) { clickEvent(e); return; }   // night mode works here too
      if (e.type != EV_ROT) { camDismissed = true; setMode(M_GAUGE); }
      return;
    case M_SCAN:
      if (e.type == EV_ROT) return;
      if (scanStatus().phase == SC_SAVING) return;
      if (scanBusy()) { scanStop(); toast("Stopping"); }
      else scanExit();
      return;
  }
}

// ---------------------------------------------------------------------
//  Timers, power and drawing
// ---------------------------------------------------------------------
static bool screenOn() { return mode != M_IDLEOFF && mode != M_MANUALOFF && mode != M_DEMOSLEEP; }

void uiBegin(LGFX* lcd, LGFX_Sprite* spr) {
  L = lcd; S = spr;
  for (int i = 0; i <= 20; i++) V_COOL[i] = 95 + i;
  setMode(M_BOOT);
  obdSetFocus(currentGauge());
}

void uiDemoSleep() { setMode(M_DEMOSLEEP); Serial.println("[ui] demo sleep (press i to turn the ignition back on)"); }

bool uiUpdate() {
#if !DEMO_MODE
  switch (obdClearResult()) {     // answer to an earlier "clear codes"
    case 1:  toast("Codes cleared"); break;
    case -1: toast("Refused: stop engine"); toastUntil = millis() + 4000; break;
    case -2: toast("No reply from car"); toastUntil = millis() + 3000; break;
  }
#endif
  uint32_t now = millis();
  uint32_t dt = lastUpd ? now - lastUpd : 0;
  lastUpd = now;
  bool can = canActive();
  thermoTrack(dt);

  if (can && car.running())
    for (uint8_t g = 0; g < G_COUNT; g++)
      if (GAUGES[g].kind != K_NONE && car.have[g] && (!hasPeak[g] || car.v[g] > peak[g])) { peak[g] = car.v[g]; hasPeak[g] = true; }

  // Rear camera: switch to it when it starts sending, back when it stops.
  camSetEnabled(set.cam);
  bool camOn = camLive();
  if (!camOn) camDismissed = false;
  if (camOn && !camDismissed && (mode == M_GAUGE || mode == M_IDLEOFF)) { idleMs = 0; setMode(M_CAMERA); }
  if (mode == M_CAMERA && !camOn) setMode(M_GAUGE);

  switch (mode) {
    case M_BOOT:     if (now - modeAt > BOOT_MS) setMode(M_GAUGE); break;
    case M_SCAN:     if (!scanBusy() && scanStatus().doneAt && now - scanStatus().doneAt > 60000) scanExit(); break;
    case M_POWEROFF:
      if (now - modeAt > 3000) {
        if (poIdle) { setMode(M_IDLEOFF); Serial.println("[ui] idle: screen off, still watching CAN"); }
        else { setMode(M_MANUALOFF); quietSince = now; Serial.println("[ui] off until the next drive"); }
      }
      break;
    case M_IDLEOFF:  if (can && !idleCond()) { idleMs = 0; setMode(M_GAUGE); } break;
    case M_MANUALOFF:
      if (can) quietSince = now;
      else if (now - quietSince > MANUAL_OFF_QUIET_MS) return true;
      return false;
    case M_DEMOSLEEP: if (can) setMode(M_BOOT); return false;
    case M_GAUGE:
      if (set.idleMin && idleCond()) {
        idleMs += dt;
        if (idleMs >= set.idleMin * 60000UL) { idleMs = 0; poIdle = true; setMode(M_POWEROFF); }
      } else idleMs = 0;
      break;
    default: break;
  }

  // A computer on USB (bench work, reading the car scan) keeps the dash awake: deep
  // sleep would drop the USB link. In the car the pigtail's data wires are not
  // connected, so this never applies there.
  bool usbHost = (bool)Serial;
  if (mode != M_BOOT && mode != M_POWEROFF && mode != M_SCAN && mode != M_CAMERA && !usbHost) {
    if (!can) {
      if (!noCanSince) noCanSince = now;
      uint32_t since = max(noCanSince, lastInput);
      int32_t left = (int32_t)set.sleepS * 1000 - (int32_t)(now - since);
      sleepLeftS = left > 0 ? (left + 999) / 1000 : 0;
      if (left <= 0) return true;
    } else noCanSince = 0;
  } else if (usbHost) { noCanSince = 0; sleepLeftS = 0; }

  int pct = set.night ? min<int>(set.nightBr, set.bright) : set.bright;
  int target = screenOn() ? pct * 255 / 100 : 0;
  if (target != appliedBright) { L->setBrightness(target); appliedBright = target; }
  return false;
}

void uiDraw() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 33) return;           // about 30 frames per second
  last = now;
  if (!screenOn()) return;

  S->fillScreen(0);
  switch (mode) {
    case M_BOOT:     drawBoot(); break;
    case M_GAUGE:    drawGauges(); break;
    case M_SETTINGS: drawSettings(); break;
    case M_CONFIRM:  drawConfirm(); break;
    case M_POWEROFF: drawPowerOff(); break;
    case M_SCAN:     drawScan(); break;
    case M_CAMERA:   drawCamera(); break;
    default: break;
  }
  uint32_t since;
  if (inputPressing(since) && mode != M_BOOT) {
    float p = constrain((now - since) / (float)HOLD_MS, 0.0f, 1.0f);
    if (p > 0.02f) arcSeg(117, 4, 270, 270 + 360 * p, 0xffffff);
  }
  if (now < toastUntil) {
    int w = textW(toastMsg, F_SB, 0.9f) + 24;
    pill(120, 186, w, 24, 0xe9edf1);
    text(toastMsg, 120, 198, F_SB, 0x0d1013, textdatum_t::middle_center, 0.9f);
  }
  S->pushSprite(0, 0);
}
