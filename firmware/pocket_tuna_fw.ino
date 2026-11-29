// Pocket Tuna firmware v4.0 (pet + home + apps + games + sound + Wi-Fi account sync) — Waveshare ESP32-S3-Touch-AMOLED-1.8 V2
// Pet logic + UI live in pt_core.h (shared with the desktop simulator).
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include "pin_config.h"
#include "Arduino_GFX_Library.h"
#include "Arduino_DriveBus_Library.h"
#include <Adafruit_XCA9554.h>
#include "SensorPCF85063.hpp"
#include "ESP_I2S.h"
#include "es8311.h"
#define XPOWERS_CHIP_AXP2101
#include "XPowersLib.h"
#include "pt_core.h"
#include "esp_ota_ops.h"
#include "esp_heap_caps.h"
#include "miniz.h"   // ESP32-S3 ROM inflate (tinfl)
SET_LOOP_TASK_STACK_SIZE(16 * 1024);   // UI task: room for drawing + inflate
// the inflate state is ~11 KB: keep it on the heap, never on a task stack
bool pt_inflate(void *dst, uint32_t dstLen, const void *src, uint32_t srcLen) {
  static tinfl_decompressor *d = nullptr;
  if (!d) d = (tinfl_decompressor *)heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_8BIT);
  if (!d) return false;
  tinfl_init(d);
  size_t in = srcLen, out = dstLen;
  tinfl_status st = tinfl_decompress(d, (const mz_uint8 *)src, &in, (mz_uint8 *)dst, (mz_uint8 *)dst, &out,
                                     TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  return st == TINFL_STATUS_DONE && out == dstLen;
}
void *pt_bigAlloc(uint32_t n) { return ps_malloc(n); }
// new firmware stays "on trial" until it has run 30 s; a crash before that makes the bootloader go back
bool verifyRollbackLater() { return true; }
static void markGoodBuild() {
  static bool done = false; if (done || millis() < 30000) return; done = true;
  const esp_partition_t *p = esp_ota_get_running_partition(); esp_ota_img_states_t st;
  if (esp_ota_get_state_partition(p, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) esp_ota_mark_app_valid_cancel_rollback();
}
void audioPlay(int16_t *pcm, uint32_t n);
extern int16_t *recBuf; extern volatile uint32_t recLen; extern int16_t *volatile playBuf;
#include "net.h"
#include "petcloud.h"

static int BRIGHT = 200; static uint32_t DIM_MS = 45000, OFF_MS = 60000;
static XPowersPMU pmu; static bool pmuOK = false;
#define TZ_OFFSET (7 * 3600)   // Thailand

Adafruit_XCA9554 expander;
Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *gfx = new Arduino_CO5300(bus, GFX_NOT_DEFINED, 0, LCD_WIDTH, LCD_HEIGHT, 16, 0, 0, 0);
Arduino_Canvas *cv = nullptr;
std::shared_ptr<Arduino_IIC_DriveBus> IIC_Bus = std::make_shared<Arduino_HWIIC>(IIC_SDA, IIC_SCL, &Wire);
std::unique_ptr<Arduino_IIC> TP(new Arduino_CST816x(IIC_Bus, CST816T_DEVICE_ADDRESS, DRIVEBUS_DEFAULT_VALUE, DRIVEBUS_DEFAULT_VALUE, nullptr));
SensorPCF85063 rtc;
Preferences prefs;
bool touchOK = false, rtcOK = false;

// ---- time
static int64_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}
static uint32_t rtcBase = 0, rtcBaseMs = 0;   // local seconds at a given millis()
static uint32_t readRtcLocal() {
  RTC_DateTime t = rtc.getDateTime();
  return (uint32_t)(daysFromCivil(t.getYear(), t.getMonth(), t.getDay()) * 86400 + t.getHour() * 3600 + t.getMinute() * 60 + t.getSecond());
}
uint32_t pt_ms() { return millis(); }
static uint32_t localNow() { return rtcBase + (millis() - rtcBaseMs) / 1000; }
uint32_t pt_now() { return localNow() - TZ_OFFSET; }
int pt_hour() { return (localNow() / 3600) % 24; }
int pt_min() { return (localNow() / 60) % 60; }
uint32_t pt_rand(uint32_t n) { return n ? esp_random() % n : 0; }
void pt_save(const void *p, int len) { prefs.putBytes("pet", p, len); cloudDirty = true; }
void pt_saveK(const char *k, const void *p, int len) { prefs.putBytes(k, p, len); }
bool pt_loadK(const char *k, void *p, int len) { return prefs.getBytesLength(k) == (size_t)len && prefs.getBytes(k, p, len) == (size_t)len; }
bool pt_load(void *p, int len) { return prefs.getBytesLength("pet") == (size_t)len && prefs.getBytes("pet", p, len) == (size_t)len; }
// ---- audio: ES8311 codec + I2S. Background task plays tones / voice clips and records the mic.
I2SClass i2s;
struct Tone { uint16_t f, ms; };
QueueHandle_t toneQ = nullptr;
bool audioOK = false;
#define REC_MAX (16000 * 20)
int16_t *recBuf = nullptr; volatile uint32_t recLen = 0; volatile bool recOn = false; volatile int recLv = 0;
int16_t *volatile playBuf = nullptr; volatile uint32_t playLen = 0;
void pt_beep(int f, int ms) { if (toneQ && CFG.vol) { Tone t = {(uint16_t)f, (uint16_t)ms}; xQueueSend(toneQ, &t, 0); } }
void pt_rec(bool on) { if (!recBuf) return; if (on) { recLen = 0; recLv = 0; } recOn = on; }
int pt_recLevel() { return recLv; }
uint32_t pt_recMs() { return recLen / 16; }
void audioPlay(int16_t *pcm, uint32_t n) { if (playBuf) return; playLen = n; playBuf = pcm; }   // takes ownership (freed after playing)
static void audioTask(void *) {
  static int16_t buf[2 * 256];
  Tone t;
  for (;;) {
    if (recOn) {
      size_t got = i2s.readBytes((char *)buf, sizeof(buf));
      int frames = got / 4, peak = 0;
      for (int k = 0; k < frames && recLen < REC_MAX; k++) { int v = ((int)buf[2 * k] + (int)buf[2 * k + 1]) / 2; recBuf[recLen++] = (int16_t)v; if (abs(v) > peak) peak = abs(v); }
      recLv = peak * 100 / 12000; if (recLv > 100) recLv = 100;
      if (recLen >= REC_MAX) recOn = false;
      continue;
    }
    if (playBuf) {
      digitalWrite(PA, HIGH);
      int16_t *p = playBuf; uint32_t n = playLen, i = 0;
      while (i < n && !recOn) { int k = 0; for (; k < 256 && i < n; k++, i++) { buf[2 * k] = p[i]; buf[2 * k + 1] = p[i]; } i2s.write((uint8_t *)buf, k * 4); }
      free(p); playBuf = nullptr;
      memset(buf, 0, sizeof(buf)); i2s.write((uint8_t *)buf, 64 * 4); delay(60); digitalWrite(PA, LOW);
      continue;
    }
    static uint32_t lastSnd = 0;
    if (xQueueReceive(toneQ, &t, pdMS_TO_TICKS(20)) != pdTRUE) { if (lastSnd && millis() - lastSnd > 400) { digitalWrite(PA, LOW); lastSnd = 0; } continue; }
    lastSnd = millis();
    digitalWrite(PA, HIGH);
    int total = 16000 * t.ms / 1000, n = 0; float ph = 0, inc = 2 * 3.14159f * t.f / 16000.0f;
    while (n < total) {
      int k = 0;
      for (; k < 256 && n < total; k++, n++) {
        float env = n < 160 ? n / 160.0f : (total - n < 320 ? (total - n) / 320.0f : 1);
        int16_t v = (int16_t)(sinf(ph) * 9000 * env); ph += inc; if (ph > 6.2832f) ph -= 6.2832f;
        buf[2 * k] = v; buf[2 * k + 1] = v;
      }
      i2s.write((uint8_t *)buf, k * 4);
    }
    memset(buf, 0, sizeof(buf)); i2s.write((uint8_t *)buf, 64 * 4);
    lastSnd = millis();
  }
}
static es8311_handle_t es = nullptr;
static void audioInit() {
  pinMode(PA, OUTPUT); digitalWrite(PA, LOW);   // speaker amp only on while sound plays
  i2s.setPins(BCLKPIN, WSPIN, DIPIN, DOPIN, MCLKPIN);
  if (!i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) return;
  es = es8311_create(0, ES8311_ADDRRES_0);
  if (!es) return;
  es8311_clock_config_t clk = {false, false, true, 16000 * 256, 16000};
  if (es8311_init(es, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return;
  es8311_sample_frequency_config(es, clk.mclk_frequency, clk.sample_frequency);
  es8311_voice_volume_set(es, CFG.vol, NULL);
  es8311_microphone_config(es, false);
  es8311_microphone_gain_set(es, ES8311_MIC_GAIN_24DB);
  recBuf = (int16_t *)ps_malloc(REC_MAX * 2);
  toneQ = xQueueCreate(32, sizeof(Tone));
  xTaskCreatePinnedToCore(audioTask, "audio", 6144, nullptr, 2, nullptr, 1);
  audioOK = true;
}


static void setRtcLocal(uint32_t t);
static void setRtcFromBuild() {
  static const char *M = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4] = {0}; int d, y, hh, mm, ss;
  sscanf(__DATE__, "%3s %d %d", mon, &d, &y);
  sscanf(__TIME__, "%d:%d:%d", &hh, &mm, &ss);
  int m = (strstr(M, mon) - M) / 3 + 1;
  // build machine runs on UTC: convert to Thailand time
  uint32_t t = (uint32_t)(daysFromCivil(y, m, d) * 86400 + hh * 3600 + mm * 60 + ss) + TZ_OFFSET + 60;
  setRtcLocal(t);
}
static void setRtcLocal(uint32_t t) {
  int64_t days = t / 86400; uint32_t sec = t % 86400;
  // civil from days
  int64_t z = days + 719468; int64_t era = (z >= 0 ? z : z - 146096) / 146097; unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; int yy = (int)yoe + (int)era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100); unsigned mp = (5 * doy + 2) / 153;
  unsigned dd = doy - (153 * mp + 2) / 5 + 1; unsigned mo = mp < 10 ? mp + 3 : mp - 9; yy += (mo <= 2);
  rtc.setDateTime(yy, mo, dd, sec / 3600, (sec / 60) % 60, sec % 60);
}

// ---- touch / power
int bright = BRIGHT; bool screenOn = true; uint32_t lastTouch = 0; bool wasDown = false;
static void setBright(int b) { bright = b; gfx->setBrightness(b); }
void pt_applyCfg() {
  if (es) es8311_voice_volume_set(es, CFG.vol, NULL);
  BRIGHT = 255 * CFG.bri / 100; if (BRIGHT < 20) BRIGHT = 20;
  uint32_t off = OFF_S[CFG.offIx] * 1000UL; OFF_MS = off ? off : 0xFFFFFFFFu; DIM_MS = off ? (off > 20000 ? off - 15000 : off * 2 / 3) : 0xFFFFFFFFu;
  if (gfx && screenOn && bright) setBright(BRIGHT);
}
void pt_batt(BattInfo &b) {
  static BattInfo c = {0, 0, false, false, false}; static uint32_t at = 0;
  if (pmuOK && (!at || millis() - at > 4000)) { at = millis(); c.ok = pmu.isBatteryConnect(); c.pct = pmu.getBatteryPercent(); c.mv = pmu.getBattVoltage(); c.chg = pmu.isCharging(); c.usb = pmu.isVbusIn(); }
  b = c;
}
static bool readTouch(int &x, int &y) {
  if (!touchOK) return false;
  int n = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_FINGER_NUMBER);
  if (n <= 0) return false;
  x = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X);
  y = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y);
  return true;
}

// send only the rows that changed since the last frame (QSPI at 40 MHz needs ~16 ms for a full screen)
static uint16_t *prevFb = nullptr; static bool fullNext = true;
static void flushChanged() {
  static uint32_t fpsT = 0; static uint16_t fpsN = 0;
  if (!prevFb) { cv->flush(); return; }
  int y0 = -1, y1 = -1;
  if (fullNext) { y0 = 0; y1 = SH - 1; fullNext = false; }
  else {
    for (int y = 0; y < SH; y++) if (memcmp(fb + y * SW, prevFb + y * SW, SW * 2)) { y0 = y; break; }
    if (y0 >= 0) for (int y = SH - 1; y >= y0; y--) if (memcmp(fb + y * SW, prevFb + y * SW, SW * 2)) { y1 = y; break; }
  }
  if (y0 >= 0) {
    y0 &= ~1; y1 |= 1; if (y1 >= SH) y1 = SH - 1;   // the panel wants even start / odd end rows
    gfx->draw16bitRGBBitmap(0, y0, fb + y0 * SW, SW, y1 - y0 + 1);
    memcpy(prevFb + y0 * SW, fb + y0 * SW, (y1 - y0 + 1) * SW * 2);
    fpsN++;
  }
  if (millis() - fpsT >= 1000) { ptFps = fpsN; fpsN = 0; fpsT = millis(); }
}
// panel to sleep mode while the screen is off (brightness 0 alone keeps the panel driver running)
static void screenSleep() { screenOn = false; ptScreenOn = false; setBright(0); gfx->displayOff(); pt_save(&P, sizeof(P)); }
static void screenWake() { if (!screenOn) { gfx->displayOn(); fullNext = true; } screenOn = true; ptScreenOn = true; setBright(BRIGHT); }
void setup() {
  setCpuFrequencyMhz(160);   // plenty for this UI, ~20% less power than 240
  Serial.begin(115200);
  Wire.begin(IIC_SDA, IIC_SCL);
  if (expander.begin(0x20)) {
    expander.pinMode(0, OUTPUT); expander.pinMode(1, OUTPUT); expander.pinMode(2, OUTPUT);
    expander.digitalWrite(0, LOW); expander.digitalWrite(1, LOW); expander.digitalWrite(2, LOW);
    delay(20);
    expander.digitalWrite(0, HIGH); expander.digitalWrite(1, HIGH); expander.digitalWrite(2, HIGH);
  }
  pinMode(0, INPUT_PULLUP);
  for (int i = 0; i < 5 && !touchOK; i++) { touchOK = TP->begin(); if (!touchOK) delay(300); }
  pmuOK = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (pmuOK) { pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ); pmu.clearIrqStatus(); pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ); pmu.enableBattDetection(); pmu.enableVbusVoltageMeasure(); pmu.enableBattVoltageMeasure(); pmu.enableSystemVoltageMeasure(); }
  rtcOK = rtc.begin(Wire, IIC_SDA, IIC_SCL);
  if (rtcOK) {
    RTC_DateTime t = rtc.getDateTime();
    if (t.getYear() < 2026) setRtcFromBuild();
    rtcBase = readRtcLocal(); rtcBaseMs = millis();
  } else {
    rtcBase = 1764300000u + TZ_OFFSET; rtcBaseMs = millis();
  }
  prefs.begin("tuna", false);
  audioInit();
  netInit();

  gfx->begin();
  gfx->setBrightness(0);
  cv = new Arduino_Canvas(SW, SH, gfx);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  fb = cv->getFramebuffer();
  prevFb = (uint16_t *)ps_malloc(SW * SH * 2);

  memset(fb, 0, SW * SH * 2);
  sprite(BEAR_S, SPR_W, SPR_H, (SW - SPR_W) / 2, 170, false);
  textC(F20, "Pocket Tuna", SW / 2, 260, 0xFFFF);
  cv->flush();
  for (int b = 0; b <= BRIGHT; b += 8) { gfx->setBrightness(b); delay(12); }
  ptInit();
  delay(500);
  lastTouch = millis();
}

static bool locked = false;   // locked with the PWR button: touch does not wake, a button does
void pt_lockNow() { locked = true; screenSleep(); }
static void pollPwrKey() {
  static uint32_t at = 0; if (!pmuOK || millis() - at < 120) return; at = millis();
  pmu.getIrqStatus();
  bool shortP = pmu.isPekeyShortPressIrq(); pmu.clearIrqStatus();
  if (!shortP) return;
  if (screenOn) { locked = true; screenSleep(); }
  else { locked = false; screenWake(); lastTouch = millis(); }
}
void loop() {
  uint32_t t0 = millis();
  pollPwrKey(); markGoodBuild();
  if (otaRebootAt && millis() > otaRebootAt) { pt_save(&P, sizeof(P)); delay(200); ESP.restart(); }
  // keep wall clock synced to the RTC every minute
  static uint32_t lastSync = 0;
  if (rtcOK && t0 - lastSync > 60000) { lastSync = t0; rtcBase = readRtcLocal(); rtcBaseMs = millis(); }

  netPull();
  strcpy(bcUi, "cloudTick");
  petCloudTick();
  if (ntpLocal) { uint32_t t = ntpLocal; ntpLocal = 0; rtcBase = t; rtcBaseMs = millis(); if (rtcOK) setRtcLocal(t); }
  int x = 0, y = 0;
  bool down = readTouch(x, y);
  bool boot = digitalRead(0) == LOW;
  if (down && locked && !screenOn) { delay(120); return; }   // locked: ignore touch
  if (down) {
    if (!screenOn || bright != BRIGHT) {   // first touch only wakes the screen
      if (!wasDown) screenWake();
      lastTouch = millis();
      wasDown = true;
      delay(30);
      return;
    }
    lastTouch = millis();
  }
  static bool bootWas = false;
  if (boot) { lastTouch = millis(); locked = false; if (!screenOn || bright != BRIGHT) screenWake(); else if (!bootWas && !ringing) go(SC_HOME); }
  bootWas = boot;
  if (down || wasDown) ptTouch(down, x, y);
  wasDown = down;

  if (screenOn) {
    uint32_t idle = millis() - lastTouch;
    if (idle > OFF_MS) screenSleep();
    else if (idle > DIM_MS && bright == BRIGHT) setBright(40);
  }
  if (!screenOn) {   // keep the pet alive while the screen is off
    static uint32_t lastDecay = 0;
    if (t0 - lastDecay > 30000) { lastDecay = t0; decay(); }
    ptBackground();
    if (wantWake) { wantWake = false; locked = false; screenWake(); lastTouch = millis(); return; }
    delay(120);
    return;
  }
  if (wantWake) { wantWake = false; if (bright != BRIGHT) setBright(BRIGHT); lastTouch = millis(); }
  if (ringing) lastTouch = millis();
  snprintf(bcUi, sizeof bcUi, "ui scr%d", (int)scr);
  ptFrame();
  flushChanged();
  // frame pacing: 60 fps while touching/scrolling, ~30 fps while something animates, 4 fps on still screens
  uint32_t target = (down || millis() - lastTouch < 1500) ? 16 : ptFrameMs();
  uint32_t el = millis() - t0;
  if (el < target) delay(target - el);
}
