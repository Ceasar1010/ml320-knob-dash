#include "demo.h"
#include "data.h"
#include <math.h>

static bool ign = true, overheat = false, parked = false, stuckThermo = false;
static float v = 0, rpm = 720, boost = 0, rail = 300, clt = 20, iat = 20, egt = 200, trn = 40, soot = 42, fuel = 64, volt = 14.1f;
static uint8_t gear = 1;
static uint32_t lastMs = 0, t0 = 0;
static const float RAT[] = {4.38f, 2.86f, 1.92f, 1.37f, 1.0f, 0.82f, 0.73f};

static float ease(float cur, float tgt, float k, float dt) { return cur + (tgt - cur) * fminf(1.0f, k * dt); }

static void addCode(const char* c, bool stored) {
  for (uint8_t i = 0; i < car.dtcN; i++) if (!strcmp(car.dtc[i].code, c)) { car.dtc[i].stored |= stored; return; }
  if (car.dtcN < MAX_DTC) { strncpy(car.dtc[car.dtcN].code, c, 6); car.dtc[car.dtcN].stored = stored; car.dtcN++; }
}

void demoBegin() {
  t0 = lastMs = millis();
  car.dtcN = 0;
  addCode("P0401", true);
  addCode("P2263", false);
  car.dtcRead = true;
  Serial.println("[demo] keys: i ignition, o overheat, e EGR codes, p glow plug code, r DPF regen, k stuck thermostat, s stop and idle, g drive");
}

void demoClearCodes() { car.dtcN = 0; car.mil = false; }

void demoKey(char c) {
  switch (c) {
    case 'i': ign = !ign; Serial.printf("[demo] ignition %s\n", ign ? "on" : "off"); break;
    case 'o': overheat = !overheat; Serial.printf("[demo] overheat %s\n", overheat ? "on" : "off"); break;
    case 'e': addCode("P0401", true); addCode("P2263", false); Serial.println("[demo] EGR codes added"); break;
    case 's': parked = true; Serial.println("[demo] stopped, engine idling"); break;
    case 'p': addCode("P0673", true); addCode("P0676", false); Serial.println("[demo] glow plug codes added"); break;
    case 'r': car.dpfRegen = !car.dpfRegen; Serial.printf("[demo] DPF regen %s\n", car.dpfRegen ? "on" : "off"); break;
    case 'k': stuckThermo = !stuckThermo; Serial.printf("[demo] stuck thermostat %s\n", stuckThermo ? "on" : "off"); break;
    case 'g': parked = false; t0 = millis(); Serial.println("[demo] driving"); break;
  }
}

void demoTask() {
  uint32_t now = millis();
  float dt = (now - lastMs) / 1000.0f;
  if (dt < 0.05f) return;
  lastMs = now;

  // 120 s loop: idle, pull away, cruise, coast, stop.
  float ph = fmodf((now - t0) / 1000.0f, 120.0f), thr;
  if (parked) thr = 0;
  else if (ph < 15) thr = 0;
  else if (ph < 40) thr = 0.6f;
  else if (ph < 80) thr = 0.4f;
  else if (ph < 95) thr = 0.05f;
  else thr = 0;
  bool run = ign;

  if (run) { float vt = (parked || ph >= 95) ? 0 : thr * 195; v = fmaxf(0, v + (vt - v) * dt * (vt > v ? 0.16f : 0.12f)); }
  else v = fmaxf(0, v - dt * 8);
  float wheel = v / 3.6f / 2.32f * 60;
  float load = 0;
  if (run) {
    float r = wheel * RAT[gear - 1] * 3.27f;
    if (r > 1500 + thr * 1900 && gear < 7) gear++; else if (r < 1000 + thr * 900 && gear > 1) gear--;
    r = wheel * RAT[gear - 1] * 3.27f;
    rpm = ease(rpm, v < 6 ? 720 + thr * 1500 : fmaxf(720, r + thr * 220), 6, dt) + random(-4, 5);
    load = fminf(100, 12 + thr * 78);
  } else { rpm = ease(rpm, 0, 5, dt); gear = 1; }
  boost = ease(boost, run ? fminf(1, fmaxf(0, (rpm - 1100) / 1600)) * load / 100 * 145 : 0, 1.8f, dt);
  rail = ease(rail, run ? 280 + load / 100 * 1150 * (0.55f + rpm / 5000 * 0.6f) : 0, 4, dt);
  float maf = run ? 3 * rpm / 120 * 1.18f * (1 + boost / 101) * 0.9f * (1 - 0.4f * (1 - load / 100)) : 0;
  float ct = run ? (overheat ? 116 : stuckThermo ? 66 : 88 + load * 0.05f) : 15;
  clt = ease(clt, ct, run ? 0.03f : 0.002f, dt);
  iat = ease(iat, 15 + boost * 0.1f + (run && v < 15 ? 8 : 0), 0.05f, dt);
  egt = ease(egt, run ? 170 + load * 5.2f : 15, run ? 0.5f : 0.02f, dt);
  trn = ease(trn, run ? 72 + load * 0.35f : 15, 0.01f, dt);
  volt = ease(volt, run ? 14.1f : 12.5f, 2, dt);
  if (run) { fuel = fmaxf(0, fuel - maf * dt * 0.00002f); soot = car.dpfRegen ? fmaxf(0, soot - dt * 0.5f) : fminf(100, soot + dt * 0.004f * load / 50); if (car.dpfRegen && soot <= 5) car.dpfRegen = false; }

  float vals[G_COUNT] = {0, 0, 0, v, rpm, boost, clt, rail, iat, maf, load, volt, fuel, egt, trn, soot};
  for (uint8_t g = 0; g < G_COUNT; g++) { car.v[g] = vals[g]; car.have[g] = GAUGES[g].kind != K_NONE; }
  if (overheat && clt > 110) addCode("P0217", true);
  car.mil = car.storedCount() > 0;
  if (ign) car.lastRx = now;               // ignition on = the car is "talking"
}
