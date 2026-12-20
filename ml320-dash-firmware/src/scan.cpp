#include <esp_heap_caps.h>
#include "scan.h"
#include "config.h"
#include "obd.h"
#include "driver/twai.h"
#include "driver/gpio.h"
#include <LittleFS.h>

// ---------------------------------------------------------------------
//  Settings
// ---------------------------------------------------------------------
static constexpr uint32_t LISTEN_MS = 60000;        // car scan: listen time
static constexpr uint32_t TOOL_MAX_MS = 10 * 60000; // record tool: longest run
static constexpr uint32_t MAX_FRAMES = 80000;       // ~1.6 MB of PSRAM, ~2.5 MB CSV
static constexpr uint16_t MAX_IDS = 256;
static constexpr uint32_t GAP_MS = 30;              // between discovery requests

// ---------------------------------------------------------------------
//  Recording
// ---------------------------------------------------------------------
// A frame is logged when its data changes, at least once a second per ID,
// and always for diagnostic IDs (0x600 and up), so counters and scan-tool
// conversations are kept without filling the flash with repeats.
struct Frame { uint32_t t; uint32_t id; uint8_t dlc; uint8_t d[8]; };
struct IdStat {
  uint32_t id;          // bit 31 set = 29-bit ID
  uint8_t dlc;
  uint32_t count, firstT, lastT, lastLog;
  uint8_t first[8], last[8], logged[8], chg[8];
};

static Frame* frames = nullptr;
static uint32_t nFrames = 0, maxFrames = 0;
static IdStat* idTab = nullptr;
static uint16_t nIds = 0;
static uint32_t t0 = 0;
static volatile bool cancelReq = false;
static ScanStatus st;
static String disc;     // discovery results, as text

static void setPhase(ScanPhase p) { st.phase = p; st.phaseStart = millis(); }

static IdStat* findId(uint32_t key, uint8_t dlc) {
  for (uint16_t i = 0; i < nIds; i++) if (idTab[i].id == key) return &idTab[i];
  if (nIds >= MAX_IDS) return nullptr;
  IdStat* s = &idTab[nIds++];
  memset(s, 0, sizeof *s);
  s->id = key; s->dlc = dlc;
  return s;
}

static void record(const twai_message_t& m) {
  uint32_t t = millis() - t0;
  st.frames++;
  uint32_t key = m.identifier | (m.extd ? 0x80000000u : 0);
  IdStat* s = findId(key, m.data_length_code);
  st.ids = nIds;
  if (!s) return;
  uint8_t d[8] = {};
  memcpy(d, m.data, min<uint8_t>(m.data_length_code, 8));
  if (s->count == 0) { memcpy(s->first, d, 8); s->firstT = t; memcpy(s->logged, d, 8); s->lastLog = t - 1000; }
  else for (uint8_t i = 0; i < 8; i++) s->chg[i] |= s->last[i] ^ d[i];
  s->count++; s->lastT = t; s->dlc = m.data_length_code;
  memcpy(s->last, d, 8);

  bool diag = !m.extd && m.identifier >= 0x600;
  bool changed = memcmp(s->logged, d, 8) != 0;
  if ((diag || changed || t - s->lastLog >= 1000) && nFrames < maxFrames) {
    Frame& f = frames[nFrames++];
    f.t = t; f.id = key; f.dlc = m.data_length_code; memcpy(f.d, d, 8);
    s->lastLog = t; memcpy(s->logged, d, 8);
  }
}

// ---------------------------------------------------------------------
//  CAN driver
// ---------------------------------------------------------------------
static bool canOn(twai_mode_t mode) {
#if CAN_PWR >= 0
  gpio_hold_dis((gpio_num_t)CAN_PWR);
  pinMode(CAN_PWR, OUTPUT);
  digitalWrite(CAN_PWR, HIGH);
  delay(5);
#endif
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX, (gpio_num_t)CAN_RX, mode);
  g.rx_queue_len = 256;
  g.tx_queue_len = 8;
  twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) != ESP_OK) return false;
  if (twai_start() != ESP_OK) { twai_driver_uninstall(); return false; }
  return true;
}
static void canOff() { twai_stop(); twai_driver_uninstall(); }

// ---------------------------------------------------------------------
//  Discovery: standard OBD-II read requests only
// ---------------------------------------------------------------------
struct Reply { uint16_t ecu; uint16_t len; uint8_t d[256]; };
static Reply reps[8];

static void sendReq(uint32_t id, const uint8_t* q, uint8_t n) {
  twai_message_t m = {};
  m.identifier = id;
  m.data_length_code = 8;
  m.data[0] = n;
  for (uint8_t i = 0; i < 7; i++) m.data[i + 1] = i < n ? q[i] : 0x00;
  twai_transmit(&m, pdMS_TO_TICKS(10));
}

// Sends one request and gathers complete ISO-TP replies from 0x7E8-0x7EF.
// ecu = 0: collect every reply until the window ends (functional request).
// ecu != 0: stop at the first complete reply from that computer.
static uint8_t exchange(uint32_t txId, const uint8_t* q, uint8_t n, uint32_t windowMs, uint16_t ecu = 0) {
  struct Slot { uint16_t len, got; uint8_t next; bool active; uint8_t d[256]; };
  static Slot s[8];
  for (auto& x : s) x.active = false;
  uint8_t nr = 0;
  auto add = [&](uint16_t id, const uint8_t* d, uint16_t len) {
    if (len >= 3 && d[0] == 0x7F && d[2] == 0x78) return false;   // "busy, wait": keep listening
    if (nr >= 8) return false;
    reps[nr].ecu = id; reps[nr].len = len; memcpy(reps[nr].d, d, len); nr++;
    return true;
  };
  sendReq(txId, q, n);
  uint32_t start = millis();
  while (millis() - start < windowMs && !cancelReq) {
    twai_message_t m;
    if (twai_receive(&m, pdMS_TO_TICKS(5)) != ESP_OK) continue;
    record(m);
    if (m.extd || m.identifier < 0x7E8 || m.identifier > 0x7EF || m.data_length_code < 2) continue;
    if (ecu && m.identifier != ecu) continue;
    Slot& r = s[m.identifier - 0x7E8];
    uint8_t pci = m.data[0] >> 4;
    bool got = false;
    if (pci == 0) {
      uint8_t len = m.data[0] & 0x0F;
      if (len && len <= 7) {
        if (len >= 3 && m.data[1] == 0x7F && m.data[3] == 0x78) { start = millis(); continue; }
        got = add(m.identifier, m.data + 1, len);
      }
    } else if (pci == 1) {
      r.len = min<uint16_t>(((m.data[0] & 0x0F) << 8) | m.data[1], sizeof r.d);
      r.got = 0; r.next = 1; r.active = true;
      for (uint8_t i = 2; i < 8 && r.got < r.len; i++) r.d[r.got++] = m.data[i];
      twai_message_t fc = {};
      fc.identifier = m.identifier - 8; fc.data_length_code = 8; fc.data[0] = 0x30;
      twai_transmit(&fc, pdMS_TO_TICKS(10));
    } else if (pci == 2 && r.active) {
      if ((m.data[0] & 0x0F) != (r.next & 0x0F)) { r.active = false; continue; }
      r.next++;
      for (uint8_t i = 1; i < 8 && r.got < r.len; i++) r.d[r.got++] = m.data[i];
      if (r.got >= r.len) { r.active = false; got = add(m.identifier, r.d, r.len); }
    }
    if (got && ecu) break;
  }
  delay(GAP_MS);
  return nr;
}

static void hex(String& out, const uint8_t* d, uint16_t n) {
  char b[4];
  for (uint16_t i = 0; i < n; i++) { snprintf(b, sizeof b, "%02X ", d[i]); out += b; }
}
static void ascii(String& out, const uint8_t* d, uint16_t n) {
  out += " \"";
  for (uint16_t i = 0; i < n; i++) out += (d[i] >= 32 && d[i] < 127) ? (char)d[i] : '.';
  out += "\"";
}

struct Ecu { uint16_t id; bool pid[256]; bool info[32]; };
static Ecu ecus[8];
static uint8_t nEcu = 0;

static Ecu* ecuFor(uint16_t id) {
  for (uint8_t i = 0; i < nEcu; i++) if (ecus[i].id == id) return &ecus[i];
  if (nEcu >= 8) return nullptr;
  Ecu* e = &ecus[nEcu++];
  memset(e, 0, sizeof *e);
  e->id = id;
  return e;
}
static void bitmap(bool* tab, uint8_t base, const uint8_t* d, uint16_t n, uint16_t size) {
  for (uint8_t i = 0; i < 32 && n >= 4; i++)
    if (d[i / 8] & (0x80 >> (i % 8))) { uint16_t p = base + i + 1; if (p < size) tab[p] = true; }
}

static void discover() {
  char line[64];
  nEcu = 0;
  disc = "\n== Discovery (standard OBD-II read requests only) ==\n";

  // 1. Which computers answer, and which PIDs they support.
  const uint8_t q0[] = {0x01, 0x00};
  uint8_t nr = exchange(0x7DF, q0, 2, 250);
  if (!nr) nr = exchange(0x7DF, q0, 2, 400);
  for (uint8_t i = 0; i < nr; i++)
    if (reps[i].len >= 6 && reps[i].d[0] == 0x41 && reps[i].d[1] == 0x00)
      if (Ecu* e = ecuFor(reps[i].ecu)) bitmap(e->pid, 0x00, reps[i].d + 2, reps[i].len - 2, 256);
  st.ecus = nEcu;
  if (!nEcu) { disc += "No computer answered 01 00. Is the ignition on?\n"; return; }

  for (uint8_t k = 0; k < nEcu && !cancelReq; k++) {
    Ecu& e = ecus[k];
    for (uint16_t base = 0x20; base <= 0xE0 && e.pid[base] && !cancelReq; base += 0x20) {
      const uint8_t q[] = {0x01, (uint8_t)base};
      if (exchange(e.id - 8, q, 2, 150, e.id) && reps[0].d[0] == 0x41)
        bitmap(e.pid, base, reps[0].d + 2, reps[0].len - 2, 256);
    }
    for (uint16_t p = 1; p < 256; p++) if (e.pid[p] && p % 0x20) st.pidsTotal++;
  }

  // 2. The value of every supported PID, raw.
  for (uint8_t k = 0; k < nEcu && !cancelReq; k++) {
    Ecu& e = ecus[k];
    snprintf(line, sizeof line, "\n-- Computer %03X: mode 01 --\nSupported:", e.id); disc += line;
    for (uint16_t p = 1; p < 256; p++) if (e.pid[p]) { snprintf(line, sizeof line, " %02X", p); disc += line; }
    disc += "\n";
    for (uint16_t p = 1; p < 256 && !cancelReq; p++) {
      if (!e.pid[p] || p % 0x20 == 0) continue;
      const uint8_t q[] = {0x01, (uint8_t)p};
      snprintf(line, sizeof line, "01 %02X -> ", p); disc += line;
      if (exchange(e.id - 8, q, 2, 150, e.id)) hex(disc, reps[0].d, reps[0].len); else disc += "(no reply)";
      disc += "\n";
      st.pidsDone++;
    }
  }

  // 3. Vehicle information (mode 09): VIN, calibration IDs, ECU names.
  const uint8_t q9[] = {0x09, 0x00};
  nr = exchange(0x7DF, q9, 2, 250);
  for (uint8_t i = 0; i < nr; i++)
    if (reps[i].len >= 6 && reps[i].d[0] == 0x49 && reps[i].d[1] == 0x00)
      if (Ecu* e = ecuFor(reps[i].ecu)) bitmap(e->info, 0x00, reps[i].d + 2, reps[i].len - 2, 32);
  for (uint8_t k = 0; k < nEcu && !cancelReq; k++) {
    Ecu& e = ecus[k];
    snprintf(line, sizeof line, "\n-- Computer %03X: mode 09 --\n", e.id); disc += line;
    for (uint8_t t = 1; t < 32 && !cancelReq; t++) {
      if (!e.info[t]) continue;
      const uint8_t q[] = {0x09, t};
      snprintf(line, sizeof line, "09 %02X -> ", t); disc += line;
      if (exchange(e.id - 8, q, 2, 400, e.id)) { hex(disc, reps[0].d, reps[0].len); ascii(disc, reps[0].d, reps[0].len); }
      else disc += "(no reply)";
      disc += "\n";
    }
  }

  // 4. Trouble codes from every computer that answers (read only).
  const uint8_t modes[] = {0x03, 0x07};
  for (uint8_t mi = 0; mi < 2 && !cancelReq; mi++) {
    snprintf(line, sizeof line, "\n-- Mode %02X (%s codes), all computers --\n", modes[mi], mi ? "pending" : "stored");
    disc += line;
    nr = exchange(0x7DF, &modes[mi], 1, 300);
    if (!nr) disc += "(no reply)\n";
    for (uint8_t i = 0; i < nr; i++) {
      snprintf(line, sizeof line, "%03X: ", reps[i].ecu); disc += line;
      hex(disc, reps[i].d, reps[i].len); disc += "\n";
    }
  }
}

// ---------------------------------------------------------------------
//  Saving
// ---------------------------------------------------------------------
static bool fsReady() {
  static bool ok = false;
  if (!ok) ok = LittleFS.begin(true);
  return ok;
}

static bool save() {
  if (!fsReady()) { snprintf(st.msg, sizeof st.msg, "Flash storage failed"); return false; }
  const char* base = st.tool ? "/tool" : "/scan";
  String txt = String(base) + ".txt", csv = String(base) + "_frames.csv";
  LittleFS.remove(txt); LittleFS.remove(csv);

  // Sort the ID table for a readable summary.
  for (uint16_t i = 1; i < nIds; i++)
    for (uint16_t j = i; j > 0 && idTab[j - 1].id > idTab[j].id; j--) { IdStat x = idTab[j]; idTab[j] = idTab[j - 1]; idTab[j - 1] = x; }

  File f = LittleFS.open(txt, "w");
  if (!f) { snprintf(st.msg, sizeof st.msg, "Could not write %s", txt.c_str()); return false; }
  uint32_t secs = (millis() - t0) / 1000;
  f.printf("ML320 knob dash %s\nFirmware built %s %s\n", st.tool ? "scan-tool recording" : "car scan", __DATE__, __TIME__);
  f.printf("Run time %lu s. Frames seen %lu, logged %lu%s. Distinct IDs %u.\n\n",
           (unsigned long)secs, (unsigned long)st.frames, (unsigned long)nFrames,
           nFrames >= maxFrames ? " (frame log full; the ID table still covers the whole run)" : "", nIds);
  if (!nIds) f.print("No CAN traffic at all on pins 6/14 while listening.\n"
                     "The OBD port is probably behind the gateway, which only answers requests.\n");
  else {
    f.print("== Traffic by ID ==\n");
    f.print("ID         DLC  count    Hz    first data               last data                changing bits\n");
    for (uint16_t i = 0; i < nIds; i++) {
      IdStat& s = idTab[i];
      float span = (s.lastT - s.firstT) / 1000.0f;
      float hz = (s.count > 1 && span > 0) ? (s.count - 1) / span : 0;
      char id[12];
      if (s.id & 0x80000000u) snprintf(id, sizeof id, "%08lX", (unsigned long)(s.id & 0x1FFFFFFF));
      else snprintf(id, sizeof id, "%03lX", (unsigned long)s.id);
      f.printf("%-10s %u  %7lu  %6.1f  ", id, s.dlc, (unsigned long)s.count, hz);
      for (uint8_t b = 0; b < 8; b++) f.printf("%02X ", s.first[b]);
      f.print(" ");
      for (uint8_t b = 0; b < 8; b++) f.printf("%02X ", s.last[b]);
      f.print(" ");
      for (uint8_t b = 0; b < 8; b++) f.printf("%02X ", s.chg[b]);
      f.print("\n");
    }
  }
  f.print(disc);
  f.close();

  File c = LittleFS.open(csv, "w");
  if (!c) { snprintf(st.msg, sizeof st.msg, "Could not write %s", csv.c_str()); return false; }
  c.print("t_ms,id,dlc,data\n");
  st.saveTotal = nFrames;
  char buf[2048]; size_t used = 0;
  for (uint32_t i = 0; i < nFrames; i++) {
    Frame& fr = frames[i];
    char id[12];
    if (fr.id & 0x80000000u) snprintf(id, sizeof id, "%08lX", (unsigned long)(fr.id & 0x1FFFFFFF));
    else snprintf(id, sizeof id, "%03lX", (unsigned long)fr.id);
    int n = snprintf(buf + used, sizeof buf - used, "%lu,%s,%u,%02X%02X%02X%02X%02X%02X%02X%02X\n",
                     (unsigned long)fr.t, id, fr.dlc, fr.d[0], fr.d[1], fr.d[2], fr.d[3], fr.d[4], fr.d[5], fr.d[6], fr.d[7]);
    used += n;
    if (used > sizeof buf - 64) {
      if (c.write((uint8_t*)buf, used) != used) { c.close(); snprintf(st.msg, sizeof st.msg, "Flash full at frame %lu", (unsigned long)i); return false; }
      used = 0;
    }
    st.saveDone = i + 1;
  }
  if (used) c.write((uint8_t*)buf, used);
  c.close();
  snprintf(st.msg, sizeof st.msg, "Saved %s", txt.c_str() + 1);
  return true;
}

// ---------------------------------------------------------------------
//  Worker task: the scan runs here so the screen keeps updating
// ---------------------------------------------------------------------
static void worker(void*) {
  t0 = millis();
  st.listenMs = st.tool ? TOOL_MAX_MS : LISTEN_MS;

  // 1. Listen: listen-only mode never transmits, not even acknowledgements.
  setPhase(SC_LISTEN);
  if (!canOn(TWAI_MODE_LISTEN_ONLY)) {
    snprintf(st.msg, sizeof st.msg, "CAN start failed");
    setPhase(SC_FAILED); st.doneAt = millis(); vTaskDelete(nullptr);
  }
  // Keep listening for the full time even when the frame log is full: the per-ID
  // table (counts, rates, changing bits) keeps covering the whole run.
  while (!cancelReq && millis() - st.phaseStart < st.listenMs) {
    twai_message_t m;
    if (twai_receive(&m, pdMS_TO_TICKS(20)) == ESP_OK) record(m);
  }
  canOff();
  bool stoppedEarly = cancelReq;
  cancelReq = false;

  // 2. Discover (car scan only, and only if not cancelled while listening).
  if (!st.tool && !stoppedEarly) {
    setPhase(SC_DISCOVER);
    if (canOn(TWAI_MODE_NORMAL)) { discover(); canOff(); }
    else disc = "\nDiscovery skipped: CAN start failed.\n";
  } else if (!st.tool) disc = "\nDiscovery skipped: stopped during listening.\n";

  // 3. Save.
  setPhase(SC_SAVING);
  bool ok = save();
  setPhase(ok ? SC_DONE : SC_FAILED);
  st.doneAt = millis();
  Serial.printf("[scan] %s\n", st.msg);
  vTaskDelete(nullptr);
}

void scanStart(bool tool) {
  if (scanBusy()) return;
  obdEnd();                               // the scan takes over the CAN driver
  if (!frames) {
    maxFrames = MAX_FRAMES;
    frames = (Frame*)ps_malloc(maxFrames * sizeof(Frame));
    if (!frames) {                         // no PSRAM: use what internal RAM can spare
      size_t blk = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
      const size_t keep = 64 * 1024;      // left for the screen, CAN and Wi-Fi
      uint32_t n = blk > keep + 2000 * sizeof(Frame) ? (blk - keep) / sizeof(Frame) : 2000;
      maxFrames = min<uint32_t>(n, 12000);
      frames = (Frame*)malloc(maxFrames * sizeof(Frame));
      if (!frames) { maxFrames = 2000; frames = (Frame*)malloc(maxFrames * sizeof(Frame)); }
    }
    idTab = (IdStat*)ps_malloc(MAX_IDS * sizeof(IdStat));
    if (!idTab) idTab = (IdStat*)malloc(MAX_IDS * sizeof(IdStat));
  }
  st = ScanStatus();
  st.tool = tool;
  if (!frames || !idTab) { snprintf(st.msg, sizeof st.msg, "Out of memory"); setPhase(SC_FAILED); st.doneAt = millis(); return; }
  nFrames = 0; nIds = 0; nEcu = 0; cancelReq = false;
  disc = "";
  setPhase(SC_LISTEN);
  Serial.printf("[scan] %s started\n", tool ? "scan-tool recording" : "car scan");
  xTaskCreatePinnedToCore(worker, "scan", 12288, nullptr, 1, nullptr, 0);
}

void scanStop() { if (st.phase == SC_LISTEN || st.phase == SC_DISCOVER) cancelReq = true; }
bool scanBusy() { return st.phase == SC_LISTEN || st.phase == SC_DISCOVER || st.phase == SC_SAVING; }
const ScanStatus& scanStatus() { return st; }

// ---------------------------------------------------------------------
//  Getting the files off the board (USB serial)
// ---------------------------------------------------------------------
static const char* const FILES[] = {"/scan.txt", "/scan_frames.csv", "/tool.txt", "/tool_frames.csv"};

void scanListFiles() {
  if (!fsReady()) { Serial.println("[scan] flash storage not available"); return; }
  for (auto name : FILES) {
    if (!LittleFS.exists(name)) continue;
    File f = LittleFS.open(name, "r");
    Serial.printf("  %-18s %8u bytes\n", name, (unsigned)f.size());
    f.close();
  }
  Serial.printf("  used %u of %u bytes\n", (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes());
}

void scanDumpSerial() {
  if (scanBusy()) { Serial.println("[scan] still running, try again when it says Saved"); return; }
  if (!fsReady()) { Serial.println("[scan] flash storage not available"); return; }
  uint8_t buf[512];
  for (auto name : FILES) {
    if (!LittleFS.exists(name)) continue;
    File f = LittleFS.open(name, "r");
    Serial.printf("\n===== BEGIN %s (%u bytes) =====\n", name + 1, (unsigned)f.size());
    size_t n;
    while ((n = f.read(buf, sizeof buf)) > 0) Serial.write(buf, n);
    f.close();
    Serial.printf("\n===== END %s =====\n", name + 1);
  }
  Serial.println("[scan] dump finished");
}
