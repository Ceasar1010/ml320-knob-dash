#include "obd.h"
#include "config.h"
#include "driver/twai.h"
#include "driver/gpio.h"

// ---------------------------------------------------------------------
//  Request plan
//  - Functional requests go to 0x7DF; ECUs answer on 0x7E8..0x7EF.
//  - The gauge on screen is asked for every other request (~10 Hz).
//  - Other shown gauges are asked round-robin.
//  - Light status every 10 s, trouble codes every 60 s (or on demand).
//  - Requests are spaced ~45 ms apart so we never flood the bus.
// ---------------------------------------------------------------------

static constexpr uint32_t REQ_ID = 0x7DF;
static constexpr uint32_t GAP_MS = 45;
static constexpr uint32_t SF_TIMEOUT_MS = 80;
static constexpr uint32_t MULTI_WINDOW_MS = 250;

static bool started = false;
static bool pidSupported[0x61];
static bool supportScanDone = false;
static GaugeId focus = G_SPD;
static uint8_t rr = 0;
static bool focusTurn = true;
static uint32_t lastMilAt = 0, lastDtcAt = 0, lastBaroAt = 0, lastStatusAt = 0;
static bool wantDtc = true, wantClear = false;
static uint8_t scanStep = 0;
static bool wasAlive = false;

enum ReqKind : uint8_t { R_NONE, R_PID, R_DTC_STORED, R_DTC_PENDING, R_CLEAR };
static ReqKind pendingKind = R_NONE;
static uint8_t pendingPid = 0;
static uint32_t sentAt = 0;
static bool gotReply = false;

// ISO-TP receive buffers, one per responding ECU (0x7E8 + slot).
struct Rx { uint8_t buf[80]; uint16_t len = 0, got = 0; uint8_t next = 1; bool active = false; };
static Rx rx[8];

static void setCanPower(bool on) {
#if CAN_PWR >= 0
  gpio_hold_dis((gpio_num_t)CAN_PWR);
  pinMode(CAN_PWR, OUTPUT);
  digitalWrite(CAN_PWR, on ? HIGH : LOW);
  if (on) delay(5);
#endif
}

void obdBegin() {
  if (started) return;
  setCanPower(true);
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX, (gpio_num_t)CAN_RX, TWAI_MODE_NORMAL);
  g.rx_queue_len = 32;
  g.tx_queue_len = 8;
  twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) != ESP_OK) { Serial.println("[obd] driver install failed"); return; }
  if (twai_start() != ESP_OK) { Serial.println("[obd] start failed"); twai_driver_uninstall(); return; }
  started = true;
  for (auto& b : pidSupported) b = false;
  supportScanDone = false;
  scanStep = 0;
  wantDtc = true;
  Serial.println("[obd] CAN started at 500 kbit/s");
}

void obdEnd() {
  if (started) { twai_stop(); twai_driver_uninstall(); started = false; }
  setCanPower(false);
#if CAN_PWR >= 0
  gpio_hold_en((gpio_num_t)CAN_PWR);   // keep it off through deep sleep
#endif
}

bool canActive() { return car.lastRx && (millis() - car.lastRx) < NO_CAN_MS; }

bool obdGaugeSupported(GaugeId g) {
#if DEMO_MODE
  return true;
#else
  uint8_t p = GAUGES[g].pid;
  if (!p) return GAUGES[g].kind == K_NONE;   // Mercedes-only gauges: not yet
  if (!supportScanDone) return true;
  bool any = false;
  for (bool b : pidSupported) any |= b;
  return !any || pidSupported[p];
#endif
}
void obdSetFocus(GaugeId g) { focus = g; }
void obdReadCodesSoon() { wantDtc = true; }
void obdClearCodes() { wantClear = true; }
static int8_t clearRes = 0;     // 1 cleared, -1 refused, -2 no reply
static bool clearGot = false;   // a computer answered the current clear request
int8_t obdClearResult() { int8_t r = clearRes; clearRes = 0; return r; }

static bool send(const uint8_t* payload, uint8_t n, uint32_t id = REQ_ID) {
  twai_message_t m = {};
  m.identifier = id;
  m.data_length_code = 8;
  m.data[0] = n;
  for (uint8_t i = 0; i < 7; i++) m.data[i + 1] = i < n ? payload[i] : 0x00;
  return twai_transmit(&m, pdMS_TO_TICKS(5)) == ESP_OK;
}

static void sendFlowControl(uint32_t ecuId) {
  twai_message_t m = {};
  m.identifier = ecuId - 8;            // physical request ID of that ECU
  m.data_length_code = 8;
  m.data[0] = 0x30;                    // continue to send, no block limit, no gap
  twai_transmit(&m, pdMS_TO_TICKS(5));
}

// Codes are collected into a scratch list during a read, then swapped in,
// so the screen never flickers to "0 codes" mid-read.
static Dtc tmpDtc[MAX_DTC];
static uint8_t tmpN = 0;

static void addDtc(const char* code, bool stored) {
  for (uint8_t i = 0; i < tmpN; i++)
    if (strcmp(tmpDtc[i].code, code) == 0) { if (stored) tmpDtc[i].stored = true; return; }
  if (tmpN >= MAX_DTC) return;
  strncpy(tmpDtc[tmpN].code, code, 6);
  tmpDtc[tmpN].stored = stored;
  tmpN++;
}

static void decodeDtc(uint8_t a, uint8_t b, char* out) {
  static const char sys[] = {'P', 'C', 'B', 'U'};
  snprintf(out, 6, "%c%d%X%02X", sys[a >> 6], (a >> 4) & 3, a & 0xF, b);
}

static void decodePid(uint8_t pid, const uint8_t* d, uint8_t n) {
  float A = n > 0 ? d[0] : 0, B = n > 1 ? d[1] : 0;
  auto put = [](GaugeId g, float v) { car.v[g] = v; car.have[g] = true; };
  switch (pid) {
    case 0x00: case 0x20: case 0x40:
      for (uint8_t i = 0; i < 32 && n >= 4; i++)
        if (d[i / 8] & (0x80 >> (i % 8))) { uint8_t p = pid + i + 1; if (p < sizeof(pidSupported)) pidSupported[p] = true; }
      break;
    case 0x01: car.mil = (d[0] & 0x80) != 0; break;
    case 0x04: put(G_LOAD, A * 100.0f / 255); break;
    case 0x05: put(G_CLT, A - 40); break;
    case 0x0B: put(G_BST, max(0.0f, A - car.baro)); break;
    case 0x0C: put(G_RPM, (256 * A + B) / 4); break;
    case 0x0D: put(G_SPD, A); break;
    case 0x0F: put(G_IAT, A - 40); break;
    case 0x10: put(G_MAF, (256 * A + B) / 100); break;
    case 0x23: put(G_RAIL, (256 * A + B) * 0.1f); break;  // 10 kPa per bit -> bar
    case 0x2F: put(G_FUEL, A * 100.0f / 255); break;
    case 0x33: if (A > 50) car.baro = A; break;
    case 0x42: put(G_VOLT, (256 * A + B) / 1000); break;
  }
}

static void handlePayload(const uint8_t* p, uint16_t n) {
  if (n < 1) return;
  switch (p[0]) {
    case 0x41: if (n >= 2) decodePid(p[1], p + 2, n - 2); break;
    case 0x43: case 0x47: {             // stored / pending codes: [svc, count, A, B, ...]
      bool stored = p[0] == 0x43;
      for (uint16_t i = 2; i + 1 < n; i += 2) {
        if (p[i] == 0 && p[i + 1] == 0) continue;
        char code[6]; decodeDtc(p[i], p[i + 1], code); addDtc(code, stored);
      }
      break;
    }
    case 0x44: car.dtcN = 0; tmpN = 0; car.mil = false; clearGot = true; clearRes = 1;
               Serial.println("[obd] codes cleared"); break;
    case 0x7F:                           // negative response: [7F, service, reason]
      if (n >= 3 && p[1] == 0x04) {
        if (p[2] == 0x78) { sentAt = millis(); break; }   // "busy, answer coming": keep waiting
        clearGot = true;
        if (clearRes != 1) clearRes = -1;
        Serial.printf("[obd] clear refused, reason %02X%s\n", p[2],
                      p[2] == 0x22 ? " (conditions not correct: engine running?)" : "");
      }
      break;
  }
  gotReply = true;
}

static void pollRx() {
  twai_message_t m;
  while (twai_receive(&m, 0) == ESP_OK) {
    car.lastRx = millis();             // any traffic means the car is awake
    if (m.extd || m.identifier < 0x7E8 || m.identifier > 0x7EF || m.data_length_code < 2) continue;
    Rx& r = rx[m.identifier - 0x7E8];
    uint8_t pci = m.data[0] >> 4;
    if (pci == 0) {                    // single frame
      uint8_t len = m.data[0] & 0x0F;
      if (len && len <= 7) handlePayload(m.data + 1, len);
    } else if (pci == 1) {             // first frame of a long reply
      r.len = ((m.data[0] & 0x0F) << 8) | m.data[1];
      if (r.len > sizeof(r.buf)) r.len = sizeof(r.buf);
      r.got = 0; r.next = 1; r.active = true;
      for (uint8_t i = 2; i < 8 && r.got < r.len; i++) r.buf[r.got++] = m.data[i];
      sendFlowControl(m.identifier);
    } else if (pci == 2 && r.active) { // consecutive frame
      if ((m.data[0] & 0x0F) != (r.next & 0x0F)) { r.active = false; continue; }
      r.next++;
      for (uint8_t i = 1; i < 8 && r.got < r.len; i++) r.buf[r.got++] = m.data[i];
      if (r.got >= r.len) { r.active = false; handlePayload(r.buf, r.len); }
    }
  }
}

static uint8_t nextPid() {
  if (!supportScanDone) {
    static const uint8_t scan[] = {0x00, 0x20, 0x40};
    if (scanStep < 3) return scan[scanStep++];
    supportScanDone = true;
  }
  uint32_t now = millis();
  if (now - lastStatusAt > 10000) { lastStatusAt = now; return 0x01; }
  if (now - lastBaroAt > 30000 && pidSupported[0x33]) { lastBaroAt = now; return 0x33; }
  bool anySupported = false;
  for (bool b : pidSupported) anySupported |= b;
  auto ok = [&](GaugeId g) { uint8_t p = GAUGES[g].pid; return p && (!anySupported || pidSupported[p]); };
  focusTurn = !focusTurn;
  if (focusTurn && ok(focus)) return GAUGES[focus].pid;
  if (focus == G_QUAD) {               // overview needs four values
    static const GaugeId q[] = {G_SPD, G_RPM, G_BST, G_CLT};
    static uint8_t qi = 0;
    for (uint8_t k = 0; k < 4; k++) { GaugeId g = q[qi++ % 4]; if (ok(g)) return GAUGES[g].pid; }
  }
  for (uint8_t k = 0; k < G_COUNT; k++) {
    GaugeId g = (GaugeId)(rr++ % G_COUNT);
    if (set.gauges[g] && ok(g)) return GAUGES[g].pid;
  }
  if (ok(G_RPM)) return GAUGES[G_RPM].pid;   // needed for idle detection
  return 0x00;
}

void obdTask() {
  if (!started) return;
  pollRx();
  uint32_t now = millis();

  static uint32_t lastHealth = 0;
  if (now - lastHealth > 500) {
    lastHealth = now;
    twai_status_info_t s;
    if (twai_get_status_info(&s) == ESP_OK) {
      if (s.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
      else if (s.state == TWAI_STATE_STOPPED) twai_start();
    }
  }

  bool alive = canActive();
  if (alive && !wasAlive) { supportScanDone = false; scanStep = 0; wantDtc = true; }
  wasAlive = alive;
  car.ecuAlive = alive;

  // Is the current request finished?
  if (pendingKind != R_NONE) {
    uint32_t window = (pendingKind == R_PID || pendingKind == R_CLEAR) ? SF_TIMEOUT_MS : MULTI_WINDOW_MS;
    bool done = (pendingKind == R_PID && gotReply) || now - sentAt > window;
    if (!done) return;
    if (pendingKind == R_CLEAR && !clearGot) { clearRes = -2; Serial.println("[obd] clear: no reply"); }
    if (pendingKind == R_DTC_PENDING) {
      memcpy(car.dtc, tmpDtc, sizeof(tmpDtc));
      car.dtcN = tmpN;
      car.dtcRead = true;
    }
    pendingKind = R_NONE;
  }
  if (now - sentAt < GAP_MS) return;

  gotReply = false;
  sentAt = now;

  if (!alive) {                        // car quiet: a light keep-alive probe
    static uint32_t lastProbe = 0;
    if (now - lastProbe < 500) return;
    lastProbe = now;
    const uint8_t q[] = {0x01, 0x00};
    send(q, 2); pendingKind = R_PID; pendingPid = 0;
    return;
  }
  if (wantClear) {
    wantClear = false;
    const uint8_t q[] = {0x04};
    send(q, 1); pendingKind = R_CLEAR; clearGot = false;
    wantDtc = true; lastDtcAt = now;
    return;
  }
  if (wantDtc || now - lastDtcAt > 60000) {
    static bool storedNext = true;
    if (storedNext) {
      // Start a fresh read into the scratch list, stored codes first.
      tmpN = 0;
      const uint8_t q[] = {0x03};
      send(q, 1); pendingKind = R_DTC_STORED; storedNext = false;
    } else {
      const uint8_t q[] = {0x07};
      send(q, 1); pendingKind = R_DTC_PENDING; storedNext = true;
      wantDtc = false; lastDtcAt = now;
    }
    return;
  }
  pendingPid = nextPid();
  const uint8_t q[] = {0x01, pendingPid};
  send(q, 2);
  pendingKind = R_PID;
}

bool obdProbe(uint32_t listenMs) {
  obdBegin();
  if (!started) return false;
  car.lastRx = 0;
  const uint8_t q[] = {0x01, 0x00};
  uint32_t t0 = millis();
  send(q, 2);
  bool retried = false;
  while (millis() - t0 < listenMs) {
    twai_message_t m;
    if (twai_receive(&m, pdMS_TO_TICKS(10)) == ESP_OK) { car.lastRx = millis(); return true; }
    if (!retried && millis() - t0 > listenMs / 2) { send(q, 2); retried = true; }
  }
  return false;
}
