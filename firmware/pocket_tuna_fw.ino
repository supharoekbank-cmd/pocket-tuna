// Pocket Tuna firmware v1 — Waveshare ESP32-S3-Touch-AMOLED-1.8 (V2: CO5300 + CST816/820)
// Shows the bright bedroom with the pixel bear walking around.
// Tap the bear: it hops and hearts float up. Tap the floor: the bear walks there.
// Screen dims after 45 s idle and turns off after 60 s; tap or press BOOT to wake.
#include <Arduino.h>
#include <Wire.h>
#include "pin_config.h"
#include "Arduino_GFX_Library.h"
#include "Arduino_DriveBus_Library.h"
#include <Adafruit_XCA9554.h>
#include "assets.h"

#define SW 368
#define SH 448
#define OX 4    // background offset (360x426 centred)
#define OY 11
#define BRIGHT 200
#define DIM_MS 45000
#define OFF_MS 60000

Adafruit_XCA9554 expander;
Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *gfx = new Arduino_CO5300(bus, GFX_NOT_DEFINED, 0, LCD_WIDTH, LCD_HEIGHT, 16, 0, 0, 0);
Arduino_Canvas *cv = nullptr;
uint16_t *fb = nullptr;

std::shared_ptr<Arduino_IIC_DriveBus> IIC_Bus = std::make_shared<Arduino_HWIIC>(IIC_SDA, IIC_SCL, &Wire);
// polling only (no touch interrupt) — v1.1
std::unique_ptr<Arduino_IIC> TP(new Arduino_CST816x(IIC_Bus, CST816T_DEVICE_ADDRESS, DRIVEBUS_DEFAULT_VALUE, DRIVEBUS_DEFAULT_VALUE, nullptr));
#include "esp_system.h"
RTC_NOINIT_ATTR uint32_t bootMagic, bootCount;
const char *rstName = "?";
uint32_t taps = 0;
const char *reasonStr(esp_reset_reason_t r){switch(r){case ESP_RST_POWERON:return "POWERON";case ESP_RST_SW:return "SW";case ESP_RST_PANIC:return "PANIC";case ESP_RST_INT_WDT:return "INT_WDT";case ESP_RST_TASK_WDT:return "TASK_WDT";case ESP_RST_WDT:return "WDT";case ESP_RST_BROWNOUT:return "BROWNOUT";case ESP_RST_USB:return "USB";case ESP_RST_DEEPSLEEP:return "DSLEEP";default:return "OTHER";}}
bool touchOK = false;

// walkable floor (device px, pet feet)
const float FX0 = 79, FX1 = 296, FY0 = 326, FY1 = 386;

struct Heart { float x, y, vy; int t; };
Heart hearts[12];
int nHearts = 0;

float px = 180, py = 360, tx = 180, ty = 360;
int dir = 0;            // -1 left, +1 right, 0 facing viewer
bool walking = false;
uint32_t idleUntil = 0;
float hop = 0, hopV = 0;
uint32_t frameN = 0;
uint32_t lastTouch = 0;
int bright = BRIGHT;
bool screenOn = true;
bool wasDown = false;

static inline uint16_t dark(uint16_t c) { return (c >> 1) & 0x7BEF; }

void drawBG() {
  memset(fb, 0, SW * SH * 2);
  for (int y = 0; y < BG_H; y++) memcpy(fb + (y + OY) * SW + OX, BG + y * BG_W, BG_W * 2);
}

void blit(const uint16_t *img, int w, int h, int x, int y, bool flip) {
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < 0 || yy >= SH) continue;
    const uint16_t *row = img + j * w;
    uint16_t *dst = fb + yy * SW;
    for (int i = 0; i < w; i++) {
      int xx = x + i;
      if (xx < 0 || xx >= SW) continue;
      uint16_t c = row[flip ? (w - 1 - i) : i];
      if (c != KEY) dst[xx] = c;
    }
  }
}

void shadow(int cx, int cy, int rx, int ry) {
  for (int j = -ry; j <= ry; j++) {
    int yy = cy + j;
    if (yy < 0 || yy >= SH) continue;
    float k = 1.0f - (float)(j * j) / (ry * ry);
    int hw = (int)(rx * sqrtf(k));
    for (int i = -hw; i <= hw; i++) {
      int xx = cx + i;
      if (xx >= 0 && xx < SW) fb[yy * SW + xx] = dark(fb[yy * SW + xx]);
    }
  }
}

const char *HEART[6] = {".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
void drawHeart(int x, int y, int s, uint16_t col) {
  for (int j = 0; j < 6; j++)
    for (int i = 0; i < 7; i++)
      if (HEART[j][i] == 'X')
        for (int a = 0; a < s; a++) {
          int yy = y + j * s + a;
          if (yy < 0 || yy >= SH) continue;
          for (int b = 0; b < s; b++) {
            int xx = x + i * s + b;
            if (xx >= 0 && xx < SW) fb[yy * SW + xx] = col;
          }
        }
}

void addHearts(float x, float y) {
  for (int k = 0; k < 3 && nHearts < 12; k++) {
    hearts[nHearts++] = {x - 30 + k * 22 + (float)random(-6, 6), y - 70 - k * 8, -1.2f - random(0, 8) / 10.0f, 50 + k * 6};
  }
}

void pickTarget() {
  tx = FX0 + random(0, (int)(FX1 - FX0));
  ty = FY0 + random(0, (int)(FY1 - FY0));
  walking = true;
}

void setBright(int b) {
  bright = b;
  gfx->setBrightness(b);
}

void wake() {
  lastTouch = millis();
  if (!screenOn) { screenOn = true; }
  if (bright != BRIGHT) setBright(BRIGHT);
}

bool readTouch(int &x, int &y) {
  if (!touchOK) return false;
  int n = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_FINGER_NUMBER);
  if (n <= 0) return false;
  x = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X);
  y = TP->IIC_Read_Device_Value(TP->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y);
  return true;
}

void onTap(int x, int y) {
  taps++;
  Serial.printf("tap %d,%d pet %.0f,%.0f\n", x, y, px, py);
  // tap on the bear?
  if (fabsf(x - px) < 48 && y > py - 80 && y < py + 10) {
    if (hop == 0) hopV = -7.5f;
    dir = 0;
    walking = false;
    idleUntil = millis() + 1500;
    addHearts(px, py);
    return;
  }
  // tap on the floor area: walk there
  tx = constrain((float)x, FX0, FX1);
  ty = constrain((float)y, FY0, FY1);
  walking = true;
}

void setup() {
  Serial.begin(115200);
  if (bootMagic != 0x7A11) { bootMagic = 0x7A11; bootCount = 0; }
  bootCount++;
  rstName = reasonStr(esp_reset_reason());
  Serial.printf("Pocket Tuna v1.2 boot %u reason %s\n", (unsigned)bootCount, rstName);
  Wire.begin(IIC_SDA, IIC_SCL);
  if (expander.begin(0x20)) {
    expander.pinMode(0, OUTPUT); expander.pinMode(1, OUTPUT); expander.pinMode(2, OUTPUT);
    expander.digitalWrite(0, LOW); expander.digitalWrite(1, LOW); expander.digitalWrite(2, LOW);
    delay(20);
    expander.digitalWrite(0, HIGH); expander.digitalWrite(1, HIGH); expander.digitalWrite(2, HIGH);
  }
  pinMode(0, INPUT_PULLUP);  // BOOT button
  for (int i = 0; i < 5 && !touchOK; i++) { touchOK = TP->begin(); if (!touchOK) delay(300); }
  if (touchOK)
    TP->IIC_Write_Device_State(TP->Arduino_IIC_Touch::Device::TOUCH_DEVICE_INTERRUPT_MODE,
                               TP->Arduino_IIC_Touch::Device_Mode::TOUCH_DEVICE_INTERRUPT_PERIODIC);

  gfx->begin();
  gfx->setBrightness(0);
  cv = new Arduino_Canvas(SW, SH, gfx);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  fb = cv->getFramebuffer();
  randomSeed(esp_random());

  // splash: bear on black, fade in
  memset(fb, 0, SW * SH * 2);
  blit(BEAR_S, BEAR_S_W, BEAR_S_H, (SW - BEAR_S_W) / 2, 170, false);
  cv->flush();
  for (int b = 0; b <= BRIGHT; b += 8) { gfx->setBrightness(b); delay(12); }
  delay(700);
  idleUntil = millis() + 800;
  lastTouch = millis();
}

void loop() {
  uint32_t now = millis();

  // ---- input
  int x, y;
  bool down = readTouch(x, y);
  bool boot = digitalRead(0) == LOW;
  if (down && !wasDown) {
    if (!screenOn || bright != BRIGHT) wake();   // first tap only wakes the screen
    else { wake(); onTap(x, y); }
  }
  wasDown = down;
  if (boot) wake();

  // ---- power saving
  if (screenOn) {
    // v1.2 fix: measure idle time with a fresh millis() (lastTouch may be newer than 'now')
    uint32_t idle = millis() - lastTouch;
    if (idle > OFF_MS) { screenOn = false; setBright(0); }
    else if (idle > DIM_MS && bright == BRIGHT) setBright(40);
  }
  if (!screenOn) { delay(60); return; }

  // ---- pet behaviour
  if (walking) {
    float dx = tx - px, dy = ty - py, d = sqrtf(dx * dx + dy * dy);
    if (d < 2) {
      walking = false; dir = 0;
      idleUntil = now + 1500 + random(0, 3500);
    } else {
      float sp = 1.6f;
      px += dx / d * sp; py += dy / d * sp;
      if (fabsf(dx) > 1) dir = dx > 0 ? 1 : -1;
    }
  } else if (now > idleUntil && hop == 0) {
    pickTarget();
  }
  if (hopV != 0 || hop < 0) {
    hop += hopV; hopV += 0.9f;
    if (hop >= 0) { hop = 0; hopV = 0; }
  }

  // ---- draw
  drawBG();
  int bob = (walking && (frameN / 5) % 2) ? -2 : 0;
  shadow((int)px, (int)py, 26, 6);
  if (walking && dir != 0) {
    // west-facing art; mirror when walking right
    blit(BEAR_W, BEAR_W_W, BEAR_W_H, (int)px - BEAR_W_W / 2, (int)(py + hop) - BEAR_W_H + bob, dir > 0);
  } else {
    blit(BEAR_S, BEAR_S_W, BEAR_S_H, (int)px - BEAR_S_W / 2, (int)(py + hop) - BEAR_S_H + bob, false);
  }
  for (int i = 0; i < nHearts;) {
    Heart &h = hearts[i];
    h.y += h.vy; h.t--;
    if (h.t <= 0) { hearts[i] = hearts[--nHearts]; continue; }
    drawHeart((int)h.x, (int)h.y, 3, 0xF8B2);
    i++;
  }
  // debug line in the bottom black margin
  cv->setTextSize(1);
  cv->setTextColor(0x8410);
  cv->setCursor(8, SH - 9);
  cv->printf("v1.2 boot %u %s tap %u", (unsigned)bootCount, rstName, (unsigned)taps);
  cv->flush();
  frameN++;
  uint32_t el = millis() - now;
  if (el < 33) delay(33 - el);
}
