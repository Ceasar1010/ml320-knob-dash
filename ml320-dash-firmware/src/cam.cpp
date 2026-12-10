#include "cam.h"
#include <WiFi.h>
#include "link.h"

static constexpr uint32_t LIVE_MS = 700;      // no frame this long = camera off
static constexpr uint32_t RETRY_MS = 1000;    // how often to look for the camera's network

static uint8_t* buf[2] = {nullptr, nullptr};  // [front] is drawn, [back] is filled
static uint32_t len[2] = {0, 0};
static uint8_t front = 0;
static volatile uint32_t lastFrameAt = 0;
static volatile bool enabled = false, demo = false;
static SemaphoreHandle_t lock;

static bool readAll(WiFiClient& c, uint8_t* p, uint32_t n, uint32_t timeoutMs) {
  uint32_t got = 0, t0 = millis();
  while (got < n) {
    if (!c.connected()) return false;
    int a = c.available();
    if (a <= 0) { if (millis() - t0 > timeoutMs) return false; vTaskDelay(1); continue; }
    int r = c.read(p + got, min<uint32_t>(a, n - got));
    if (r > 0) { got += r; t0 = millis(); }
  }
  return true;
}

static void task(void*) {
  bool wifiOn = false;
  uint32_t lastBegin = 0;
  WiFiClient c;
  for (;;) {
    if (!enabled) {
      if (wifiOn) { c.stop(); WiFi.disconnect(true); WiFi.mode(WIFI_OFF); wifiOn = false; Serial.println("[cam] Wi-Fi off"); }
      vTaskDelay(pdMS_TO_TICKS(300));
      continue;
    }
    if (!wifiOn) { WiFi.mode(WIFI_STA); WiFi.setSleep(false); wifiOn = true; lastBegin = 0; Serial.println("[cam] looking for the rear camera"); }

    if (WiFi.status() != WL_CONNECTED) {
      // The camera is only on while reversing, so keep knocking. A fixed channel
      // makes each try quick and keeps the radio from scanning every channel.
      if (millis() - lastBegin > RETRY_MS) { lastBegin = millis(); WiFi.disconnect(); WiFi.begin(CAM_SSID, CAM_PASS, CAM_CHANNEL); }
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    if (!c.connected()) {
      if (!c.connect(CAM_IP, CAM_PORT, 500)) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
      c.setNoDelay(true);
      Serial.println("[cam] connected to the rear camera");
    }
    uint8_t h[8];
    if (!readAll(c, h, 8, 1000) || memcmp(h, CAM_MAGIC, 4) != 0) { c.stop(); continue; }
    uint32_t n = h[4] | (h[5] << 8) | (h[6] << 16) | ((uint32_t)h[7] << 24);
    if (n == 0 || n > CAM_MAX_JPEG) { c.stop(); continue; }
    uint8_t back = front ^ 1;
    if (!readAll(c, buf[back], n, 1000)) { c.stop(); continue; }
    len[back] = n;
    xSemaphoreTake(lock, portMAX_DELAY);
    front = back;
    xSemaphoreGive(lock);
    lastFrameAt = millis();
  }
}

void camBegin() {
  if (sizeof(CAM_PASS) <= 8) { Serial.println("[cam] no cam_secrets.h with a password: rear camera disabled"); return; }
  lock = xSemaphoreCreateMutex();
  for (auto& b : buf) { b = (uint8_t*)ps_malloc(CAM_MAX_JPEG); if (!b) b = (uint8_t*)malloc(CAM_MAX_JPEG); }
  if (!buf[0] || !buf[1]) { Serial.println("[cam] out of memory, rear camera off"); return; }
  xTaskCreatePinnedToCore(task, "cam", 6144, nullptr, 1, nullptr, 0);
}

void camSetEnabled(bool on) { enabled = on && sizeof(CAM_PASS) > 8; }
bool camLive() { return demo || (enabled && lastFrameAt && millis() - lastFrameAt < LIVE_MS); }
void camDemoToggle() { demo = !demo; Serial.printf("[cam] test picture %s\n", demo ? "on" : "off"); }

// A stand-in picture for bench tests: sky, a driveway and a box behind the car.
static void drawTest(LGFX_Sprite* s) {
  for (int y = 0; y < 110; y++) s->drawFastHLine(0, y, 240, s->color565(60 + y / 3, 90 + y / 3, 120 + y / 4));
  s->fillRect(0, 110, 240, 130, s->color565(70, 72, 70));
  s->fillTriangle(60, 240, 108, 110, 132, 110, s->color565(95, 96, 92));
  s->fillTriangle(60, 240, 132, 110, 180, 240, s->color565(95, 96, 92));
  s->fillRect(150, 120, 34, 28, s->color565(150, 110, 60));
  s->setTextDatum(textdatum_t::top_center);
  s->setTextColor(TFT_WHITE);
  s->setFont(&fonts::FreeSansBold9pt7b);
  s->drawString("TEST PICTURE", 120, 30);
}

void camDraw(LGFX_Sprite* s) {
  if (enabled && lastFrameAt && millis() - lastFrameAt < LIVE_MS) {
    xSemaphoreTake(lock, portMAX_DELAY);
    s->drawJpg(buf[front], len[front], 0, 0, 240, 240);
    xSemaphoreGive(lock);
  } else drawTest(s);
}
