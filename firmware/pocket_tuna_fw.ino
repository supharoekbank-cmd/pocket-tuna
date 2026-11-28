// Pocket Tuna firmware v2.0 (round 1: pet screen) — Waveshare ESP32-S3-Touch-AMOLED-1.8 V2
// Pet logic + UI live in pt_core.h (shared with the desktop simulator).
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include "pin_config.h"
#include "Arduino_GFX_Library.h"
#include "Arduino_DriveBus_Library.h"
#include <Adafruit_XCA9554.h>
#include "SensorPCF85063.hpp"
#include "pt_core.h"

#define BRIGHT 200
#define DIM_MS 45000
#define OFF_MS 60000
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
void pt_save(const void *p, int len) { prefs.putBytes("pet", p, len); }
bool pt_load(void *p, int len) { return prefs.getBytesLength("pet") == (size_t)len && prefs.getBytes("pet", p, len) == (size_t)len; }
void pt_beep(int, int) {}   // audio comes in a later round

static void setRtcFromBuild() {
  static const char *M = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4] = {0}; int d, y, hh, mm, ss;
  sscanf(__DATE__, "%3s %d %d", mon, &d, &y);
  sscanf(__TIME__, "%d:%d:%d", &hh, &mm, &ss);
  int m = (strstr(M, mon) - M) / 3 + 1;
  // build machine runs on UTC: convert to Thailand time
  uint32_t t = (uint32_t)(daysFromCivil(y, m, d) * 86400 + hh * 3600 + mm * 60 + ss) + TZ_OFFSET + 60;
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
static bool readTouch(int &x, int &y) {
  if (!touchOK) return false;
  int n = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_FINGER_NUMBER);
  if (n <= 0) return false;
  x = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X);
  y = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y);
  return true;
}

void setup() {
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
  rtcOK = rtc.begin(Wire, IIC_SDA, IIC_SCL);
  if (rtcOK) {
    RTC_DateTime t = rtc.getDateTime();
    if (t.getYear() < 2026) setRtcFromBuild();
    rtcBase = readRtcLocal(); rtcBaseMs = millis();
  } else {
    rtcBase = 1764300000u + TZ_OFFSET; rtcBaseMs = millis();
  }
  prefs.begin("tuna", false);

  gfx->begin();
  gfx->setBrightness(0);
  cv = new Arduino_Canvas(SW, SH, gfx);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  fb = cv->getFramebuffer();

  memset(fb, 0, SW * SH * 2);
  sprite(BEAR_S, SPR_W, SPR_H, (SW - SPR_W) / 2, 170, false);
  textC(F20, "Pocket Tuna", SW / 2, 260, 0xFFFF);
  cv->flush();
  for (int b = 0; b <= BRIGHT; b += 8) { gfx->setBrightness(b); delay(12); }
  ptInit();
  delay(500);
  lastTouch = millis();
}

void loop() {
  uint32_t t0 = millis();
  // keep wall clock synced to the RTC every minute
  static uint32_t lastSync = 0;
  if (rtcOK && t0 - lastSync > 60000) { lastSync = t0; rtcBase = readRtcLocal(); rtcBaseMs = millis(); }

  int x = 0, y = 0;
  bool down = readTouch(x, y);
  bool boot = digitalRead(0) == LOW;
  if (down) {
    if (!screenOn || bright != BRIGHT) {   // first touch only wakes the screen
      if (!wasDown) { screenOn = true; setBright(BRIGHT); }
      lastTouch = millis();
      wasDown = true;
      delay(30);
      return;
    }
    lastTouch = millis();
  }
  if (boot) { lastTouch = millis(); if (!screenOn || bright != BRIGHT) { screenOn = true; setBright(BRIGHT); } }
  if (down || wasDown) ptTouch(down, x, y);
  wasDown = down;

  if (screenOn) {
    uint32_t idle = millis() - lastTouch;
    if (idle > OFF_MS) { screenOn = false; setBright(0); pt_save(&P, sizeof(P)); }
    else if (idle > DIM_MS && bright == BRIGHT) setBright(40);
  }
  if (!screenOn) {   // keep the pet alive while the screen is off
    static uint32_t lastDecay = 0;
    if (t0 - lastDecay > 30000) { lastDecay = t0; decay(); }
    delay(60);
    return;
  }
  ptFrame();
  cv->flush();
  uint32_t el = millis() - t0;
  if (el < 33) delay(33 - el);
}
