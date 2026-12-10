// ML320 rear camera
// Powered from the reverse light circuit: it starts when you select reverse,
// makes its own Wi-Fi network, and streams 240x240 JPEG frames to the dash.
// When you leave reverse it simply loses power.
#include <Arduino.h>
#include <WiFi.h>
#include "esp_camera.h"
#include "config.h"
#include "link.h"

static WiFiServer server(CAM_PORT);

static bool cameraBegin() {
  camera_config_t c = {};
  c.pin_pwdn = CAM_PIN_PWDN;   c.pin_reset = CAM_PIN_RESET; c.pin_xclk = CAM_PIN_XCLK;
  c.pin_sccb_sda = CAM_PIN_SIOD; c.pin_sccb_scl = CAM_PIN_SIOC;
  c.pin_d7 = CAM_PIN_D7; c.pin_d6 = CAM_PIN_D6; c.pin_d5 = CAM_PIN_D5; c.pin_d4 = CAM_PIN_D4;
  c.pin_d3 = CAM_PIN_D3; c.pin_d2 = CAM_PIN_D2; c.pin_d1 = CAM_PIN_D1; c.pin_d0 = CAM_PIN_D0;
  c.pin_vsync = CAM_PIN_VSYNC; c.pin_href = CAM_PIN_HREF; c.pin_pclk = CAM_PIN_PCLK;
  c.xclk_freq_hz = 20000000;
  c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_240X240;
  c.jpeg_quality = JPEG_QUALITY;
  c.fb_count = 2;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;     // always the newest picture: lowest delay
  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) { Serial.printf("[cam] camera start failed: 0x%x (check the pins in config.h)\n", err); return false; }
  sensor_t* s = esp_camera_sensor_get();
  if (s) {
    s->set_hmirror(s, MIRROR);
    s->set_vflip(s, FLIP);
    Serial.printf("[cam] sensor id 0x%x\n", s->id.PID);
  }
  return true;
}

void setup() {
  Serial.begin(115200);
#if FLASH_LED >= 0
  pinMode(FLASH_LED, OUTPUT);
  digitalWrite(FLASH_LED, LOW);
#endif
  bool camOk = cameraBegin();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(CAM_SSID, CAM_PASS, CAM_CHANNEL, 0, 1);   // visible, one client: the dash
  WiFi.setSleep(false);
  server.begin();
  server.setNoDelay(true);
  Serial.printf("[cam] %s, Wi-Fi \"%s\" on channel %d, port %d\n",
                camOk ? "ready" : "NO CAMERA", CAM_SSID, CAM_CHANNEL, CAM_PORT);
  if (!camOk) { delay(3000); ESP.restart(); }
}

void loop() {
  WiFiClient dash = server.available();
  if (!dash) { delay(20); return; }
  dash.setNoDelay(true);
  Serial.println("[cam] dash connected");
  uint32_t frames = 0, bytes = 0, t0 = millis();
  while (dash.connected()) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) { delay(5); continue; }
    if (fb->len <= CAM_MAX_JPEG) {
      uint8_t hdr[8] = {'M', 'L', 'C', '1',
                        (uint8_t)fb->len, (uint8_t)(fb->len >> 8), (uint8_t)(fb->len >> 16), (uint8_t)(fb->len >> 24)};
      bool ok = dash.write(hdr, 8) == 8 && dash.write(fb->buf, fb->len) == fb->len;
      frames++; bytes += fb->len;
      if (!ok) { esp_camera_fb_return(fb); break; }
    }
    esp_camera_fb_return(fb);
    if (millis() - t0 >= 5000) {
      Serial.printf("[cam] %.1f fps, %lu bytes a frame\n", frames * 1000.0f / (millis() - t0), (unsigned long)(frames ? bytes / frames : 0));
      frames = bytes = 0; t0 = millis();
    }
  }
  dash.stop();
  Serial.println("[cam] dash disconnected");
}
