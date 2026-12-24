// Pocket Tuna core: pet logic + UI renderer into a 368x448 RGB565 framebuffer.
// Platform-independent: the .ino (device) and sim.cpp (desktop test) provide the hooks below.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "assets.h"
#include "icons.h"
#include "fonts.h"

// ---------- platform hooks
uint32_t pt_ms();            // monotonic milliseconds
uint32_t pt_now();           // wall clock, unix seconds (RTC)
int pt_hour();               // local hour 0-23
int pt_min();
uint32_t pt_rand(uint32_t n);
void pt_save(const void *p, int len);
bool pt_load(void *p, int len);
void pt_saveK(const char *k, const void *p, int len);
bool pt_loadK(const char *k, void *p, int len);
// ---- device settings (saved on the board)
uint16_t ptFps = 0;
volatile bool ptScreenOn = true; volatile bool ptWoke = false, ptDimmed = false;   // screen just woke (net task syncs now) / dimmed
volatile uint16_t frN = 0; volatile uint32_t frMsSum = 0;   // frames drawn + time spent (battery log)
   // device sets it; the net task polls less while the screen is off   // frames actually sent to the screen per second (device fills it)
struct Cfg { uint32_t magic; uint8_t vol, bri, offIx, tap, nWt, nRem, nTask, calLead, calRing, pad[3]; };
static Cfg CFG = {0x43464732u, 75, 80, 2, 1, 1, 1, 1, 2, 1, {0, 0, 0}};
static const uint8_t LEAD_M[6] = {0, 5, 10, 15, 30, 60};
static const uint16_t OFF_S[6] = {15, 30, 60, 120, 300, 0};   // 0 = never
struct BattInfo { int pct, mv; bool chg, usb, ok; };
void pt_applyCfg();             // device: apply volume/brightness/timeout
void pt_batt(BattInfo &b);      // device: battery from the AXP2101
void pt_lockNow();              // device: screen off + locked (wake with a button)
static void cfgLoad() { Cfg c; if (pt_loadK("cfg", &c, sizeof c) && c.magic == CFG.magic) CFG = c; pt_applyCfg(); }
static void cfgSave() { pt_saveK("cfg", &CFG, sizeof CFG); pt_applyCfg(); }
void pt_beep(int f, int ms);

#define SW 368
#define SH 448
static uint16_t *fb;

// ---------- colour helpers
static inline uint16_t RGB(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
// RGB565 blend without divisions: spread the channels into one 32-bit word, one multiply (alpha in 32 steps)
static inline uint16_t blend(uint16_t d, uint16_t s, uint8_t a) {
  if (a >= 250) return s;
  if (a < 4) return d;
  uint32_t a5 = (a + 4) >> 3;
  uint32_t bg = (d | ((uint32_t)d << 16)) & 0x07E0F81Fu, fg = (s | ((uint32_t)s << 16)) & 0x07E0F81Fu;
  uint32_t r = ((((fg - bg) * a5) >> 5) + bg) & 0x07E0F81Fu;
  return (uint16_t)(r | (r >> 16));
}
// one colour over a run of pixels: the colour is spread once
static inline void blendRun(uint16_t *p, int n, uint16_t s, uint8_t a) {
  if (a >= 250) { for (int i = 0; i < n; i++) p[i] = s; return; }
  if (a < 4) return;
  uint32_t a5 = (a + 4) >> 3, fg = (s | ((uint32_t)s << 16)) & 0x07E0F81Fu;
  for (int i = 0; i < n; i++) { uint32_t bg = (p[i] | ((uint32_t)p[i] << 16)) & 0x07E0F81Fu; uint32_t r = ((((fg - bg) * a5) >> 5) + bg) & 0x07E0F81Fu; p[i] = (uint16_t)(r | (r >> 16)); }
}
static inline void px(int x, int y, uint16_t c, uint8_t a = 255) {
  if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = blend(fb[y * SW + x], c, a);
}
static void rect(int x, int y, int w, int h, uint16_t c, uint8_t a = 255) {
  int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > SW ? SW : x + w, y1 = y + h > SH ? SH : y + h;
  if (x1 <= x0) return;
  for (int j = y0; j < y1; j++) blendRun(fb + j * SW + x0, x1 - x0, c, a);
}
static void rrect(int x, int y, int w, int h, int rad, uint16_t c, uint8_t a = 255) {
  if (rad * 2 > h) rad = h / 2;
  if (rad * 2 > w) rad = w / 2;
  for (int j = 0; j < h; j++) {
    int inset = 0;
    int dy = j < rad ? rad - j : (j >= h - rad ? j - (h - rad - 1) : 0);
    if (dy) inset = rad - (int)sqrtf((float)(rad * rad - dy * dy) + .5f);
    int yy = y + j;
    if ((unsigned)yy >= SH) continue;
    int i0 = x + inset, i1 = x + w - inset; if (i0 < 0) i0 = 0; if (i1 > SW) i1 = SW;
    if (i1 > i0) blendRun(fb + yy * SW + i0, i1 - i0, c, a);
  }
}
static void rrectLine(int x, int y, int w, int h, int rad, int t, uint16_t c, uint8_t a = 255) {
  // outline by drawing ring rows (cheap approximation)
  for (int k = 0; k < t; k++) {
    rect(x + rad, y + k, w - 2 * rad, 1, c, a); rect(x + rad, y + h - 1 - k, w - 2 * rad, 1, c, a);
    rect(x + k, y + rad, 1, h - 2 * rad, c, a); rect(x + w - 1 - k, y + rad, 1, h - 2 * rad, c, a);
  }
  for (int i = 0; i < 90; i += 3) {
    float s = sinf(i * 0.01745f), co = cosf(i * 0.01745f);
    for (int k = 0; k < t; k++) {
      float r = rad - k - .5f;
      px(x + rad - (int)(co * r), y + rad - (int)(s * r), c, a);
      px(x + w - 1 - rad + (int)(co * r), y + rad - (int)(s * r), c, a);
      px(x + rad - (int)(co * r), y + h - 1 - rad + (int)(s * r), c, a);
      px(x + w - 1 - rad + (int)(co * r), y + h - 1 - rad + (int)(s * r), c, a);
    }
  }
}
static void disc(int cx, int cy, int r, uint16_t c, uint8_t a = 255) {
  for (int j = -r; j <= r; j++) { int hw = (int)sqrtf((float)(r * r - j * j)); rect(cx - hw, cy + j, hw * 2 + 1, 1, c, a); }
}
static void icon(const Icon &ic, int x, int y, uint8_t alpha = 255) {
  for (int j = 0; j < ic.h; j++) {
    int yy = y + j;
    if ((unsigned)yy >= SH) continue;
    for (int i = 0; i < ic.w; i++) {
      int xx = x + i;
      if ((unsigned)xx >= SW) continue;
      uint8_t a = ic.a[j * ic.w + i];
      if (!a) continue;
      if (alpha != 255) a = a * alpha / 255;
      fb[yy * SW + xx] = blend(fb[yy * SW + xx], ic.px[j * ic.w + i], a);
    }
  }
}
static void sprite(const uint16_t *img, int w, int h, int x, int y, bool flip, uint16_t tint = 0, uint8_t ta = 0) {
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    if ((unsigned)yy >= SH) continue;
    const uint16_t *row = img + j * w;
    uint16_t *dst = fb + yy * SW;
    for (int i = 0; i < w; i++) {
      int xx = x + i;
      if ((unsigned)xx >= SW) continue;
      uint16_t c = row[flip ? (w - 1 - i) : i];
      if (c == KEY) continue;
      dst[xx] = ta ? blend(c, tint, ta) : c;
    }
  }
}

// ---------- text (UTF-8, Thai with simple mark stacking)
static const Glyph *findG(const Font &f, uint16_t cp) {
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) { int m = (lo + hi) / 2; if (f.g[m].cp == cp) return &f.g[m]; if (f.g[m].cp < cp) lo = m + 1; else hi = m - 1; }
  return 0;
}
static int utf8next(const char *&s) {
  uint8_t c = *s++;
  if (c < 0x80) return c;
  if ((c >> 5) == 6) { int v = ((c & 31) << 6) | (*s++ & 63); return v; }
  if ((c >> 4) == 14) { int v = ((c & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63); s += 2; return v; }
  if ((c >> 3) == 30) { s += 3; return '?'; }
  return '?';
}
static inline bool upperMark(int c) { return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E37) || c == 0x0E47 || c == 0x0E4D; }
static inline bool toneMark(int c) { return c >= 0x0E48 && c <= 0x0E4C; }
static inline bool tallCons(int c) { return c == 0x0E1B || c == 0x0E1D || c == 0x0E1F || c == 0x0E2C; }
// draws text with top at y; returns width
static int text(const Font &f, const char *s, int x, int y, uint16_t col, uint8_t alpha = 255, bool draw = true) {
  int pen = x, prev = 0, prevBase = 0;
  while (*s) {
    int cp = utf8next(s);
    if (cp == 0x2B50) {   // ⭐ drawn as an emoji icon
      const Icon &st = EMO_BIG_STAR;
      if (draw) icon(st, pen, y + f.asc - st.h + 2, alpha);
      pen += st.w + 1; prev = prevBase = cp; continue;
    }
    if (cp == 0xFE0F) continue;
    const Glyph *g = findG(f, cp);
    if (!g) { g = findG(f, '?'); if (!g) continue; }
    int dx = 0, dy = 0;
    if (toneMark(cp) && upperMark(prev)) dy = -(f.size * 22) / 100;
    if ((upperMark(cp) || toneMark(cp)) && tallCons(prevBase)) dx = -(f.size * 18) / 100;
    if (draw && g->w) {
      const uint8_t *b = f.bits + g->off;
      int n = 0;
      for (int j = 0; j < g->h; j++)
        for (int i = 0; i < g->w; i++, n++) {
          uint8_t v = b[n >> 1];
          v = (n & 1) ? (v & 15) : (v >> 4);
          if (v) px(pen + g->x + i + dx, y + g->y + j + dy, col, (uint8_t)((v * 17) * alpha / 255));
        }
    }
    pen += g->adv;
    if (!(upperMark(cp) || toneMark(cp) || cp == 0x0E38 || cp == 0x0E39 || cp == 0x0E3A)) prevBase = cp;
    prev = cp;
  }
  return pen - x;
}
static int textW(const Font &f, const char *s) { return text(f, s, 0, 0, 0, 0, false); }
static void textC(const Font &f, const char *s, int cx, int y, uint16_t col, uint8_t a = 255) { text(f, s, cx - textW(f, s) / 2, y, col, a); }
static void textR(const Font &f, const char *s, int rx, int y, uint16_t col, uint8_t a = 255) { text(f, s, rx - textW(f, s), y, col, a); }

// ---------- geometry: web logical (240x284) -> device
static inline int DX(float x) { return 4 + (int)(x * 1.5f); }
static inline int DY(float y) { return 11 + (int)(y * 1.5f); }

// ---------- data: scenes
struct Rect4 { int16_t x0, y0, x1, y1; };
struct Scene { const char *name; uint8_t bgi; int16_t wy0, wy1; Rect4 fp[6]; uint8_t nfp; Rect4 win; int16_t lampX, lampY; };
static const Scene SCENES[] = {
  {"ห้องนอนสดใส", BG_RPG, 192, 250, {{78, 108, 158, 205}, {10, 176, 44, 264}, {160, 112, 224, 186}, {200, 212, 230, 264}}, 4, {97, 68, 137, 103}, 32, 183},
  {"ห้องนั่งเล่น", BG_LIVING, 150, 250, {{0, 112, 46, 220}, {0, 222, 34, 284}, {86, 222, 151, 266}, {202, 193, 240, 284}, {206, 123, 240, 195}}, 5, {90, 52, 148, 100}, 130, 73},
  {"ห้องน้ำ", BG_BATHP, 150, 250, {{2, 113, 92, 273}, {157, 103, 227, 183}, {120, 123, 157, 178}, {202, 168, 240, 253}}, 4, {90, 43, 152, 83}, -1, -1},
  {"ห้องนอนไม้", BG_COZY, 214, 250, {{0, 180, 82, 234}, {0, 190, 24, 256}, {148, 170, 240, 234}}, 3, {92, 60, 140, 146}, 20, 128},
  {"กระท่อมไม้", BG_CABIN, 236, 250, {{0, 170, 96, 262}, {168, 150, 240, 284}}, 2, {85, 80, 147, 161}, 6, 152},
};
#define NSCENE 5

// ---------- data: care items (same as web care.js)
enum { K_FOOD, K_TOY, K_HYG, K_MED, K_SLEEP };
struct Item { const char *n; uint8_t emo; uint8_t stars; int8_t food, fun, en, dirty, clean; uint8_t flag; };
// flag bits: 1 full bath, 2 thermo, 4 cure, 8 vitamin, 16 pill, 32 nap, 64 song
static const Item FOOD[] = {{"ข้าวต้ม", 0, 0, 25, 0, 0, 4, 0, 0}, {"ปลาทู", 1, 0, 30, 3, 0, 4, 0, 0}, {"นม", 2, 0, 10, 0, 15, 1, 0, 0}, {"แอปเปิล", 3, 1, 15, 6, 0, 0, 0, 0}, {"ไข่เจียว", 4, 2, 40, 4, 0, 4, 0, 0}, {"ไก่ทอด", 5, 2, 35, 10, 0, 8, 0, 0}, {"ไอศกรีม", 6, 3, 10, 25, 0, 4, 0, 0}, {"ซูชิ", 7, 3, 45, 6, 0, 4, 0, 0}, {"เค้ก", 8, 4, 20, 30, 0, 4, 0, 0}};
static const Item TOYS[] = {{"ลูกบอล", 9, 0, 0, 25, -4, 0, 0, 0}, {"ไหมพรม", 10, 0, 0, 25, -4, 0, 0, 0}, {"เป็ดยาง", 11, 0, 0, 25, -4, 0, 0, 0}, {"บอลชายหาด", 12, 1, 0, 28, -4, 0, 0, 0}, {"รถของเล่น", 13, 2, 0, 30, -4, 0, 0, 0}, {"ตุ๊กตาหมี", 14, 2, 0, 30, 2, 0, 0, 0}, {"ว่าว", 15, 3, 0, 35, -4, 0, 0, 0}, {"หุ่นยนต์", 16, 4, 0, 40, -4, 0, 0, 0}};
static const Item HYG[] = {{"อาบน้ำ", 17, 0, 0, 0, 0, 0, 100, 1}, {"ล้างมือ", 18, 0, 0, 0, 0, 0, 25, 0}, {"แปรงฟัน", 19, 0, 0, 3, 0, 0, 20, 0}, {"เข้าห้องน้ำ", 20, 0, 0, 0, 0, 0, 15, 0}, {"หวีขน", 21, 1, 0, 8, 0, 0, 15, 0}, {"ตัดเล็บ", 22, 1, 0, 0, 0, 0, 15, 0}, {"สปาฟองหอม", 23, 3, 0, 20, 0, 0, 100, 1}};
static const Item MED[] = {{"กินยา", 24, 0, 0, 0, 0, 0, 0, 16}, {"วัดไข้", 25, 0, 0, 0, 0, 0, 0, 2}, {"พลาสเตอร์", 26, 0, 0, 8, 0, 0, 0, 0}, {"วิตามิน", 27, 2, 0, 0, 10, 0, 0, 8}, {"ยาน้ำผึ้ง", 28, 3, 0, 10, 0, 0, 0, 4}};
static const Item SLEEP[] = {{"นอน", 29, 0, 0, 0, 0, 0, 0, 0}, {"งีบ 30 วิ", 30, 0, 0, 0, 0, 0, 0, 32}, {"เพลงกล่อม", 31, 1, 0, 0, 12, 0, 0, 64}, {"ผ้าห่มอุ่น", 32, 2, 0, 0, 14, 0, 0, 0}, {"หมอนนุ่ม", 33, 3, 0, 0, 18, 0, 0, 0}};
struct Cat { const char *n; const Icon *ic; const Item *items; uint8_t count; uint8_t base; };
static const Cat CATS[] = {{"อาหาร", &CAT_FOOD, FOOD, 9, 0}, {"ของเล่น", &CAT_TOY, TOYS, 8, 9}, {"อนามัย", &CAT_HYG, HYG, 7, 17}, {"ยา", &CAT_MED, MED, 5, 24}, {"นอน", &CAT_SLEEP, SLEEP, 5, 29}};
#define EMO_LOCK 34
#define EMO_STAR 35
#define EMO_POOP 36
#define EMO_BUBBLE 37

// ---------- pet state (same rules as web)
struct Stage { const char *n; float end; float m; };
static const Stage STAGES[] = {{"เบบี๋", 1, 1.4f}, {"เด็ก", 4, 1.15f}, {"วัยรุ่น", 9, 1}, {"ผู้ใหญ่", 25, 1}, {"แก่", 999, 1.25f}};
static const char *NAMES[] = {"ปุยฝ้าย", "มะม่วง", "ข้าวปั้น", "โมจิ", "ส้มโอ", "ชานม", "บัวลอย", "ไข่ตุ๋น", "ทองหยอด", "น้ำตาล", "หมูหยอง", "ถุงทอง"};
struct Pet {
  uint32_t magic, born, ts;
  float food, fun, energy, clean;
  uint8_t sleeping, sick, stage, dead, deadCause, scene, lifespan, pad;
  float neglect, starveH, sickH, critH, pillow;
  uint32_t deadTs, vitUntil, napUntil, sulkUntil;
  int32_t stars;
  uint64_t inv;
  uint32_t cntFeed, cntPlay, cntBath, cntMed;
  char name[40];
  char species[12];
  char wear[5][3][6];   // per stage: s, a, h outfit ids (same as the web)
  char form[10];
  uint64_t cloudTs;   // ms timestamp of the cloud save we last pushed or adopted
  uint8_t easy;
};
#define PET_MAGIC 0x50540004
static const char *SPN[10] = {"cat", "dog", "hamster", "bird", "chicken", "otter", "bear", "tiger", "monkey", "rabbit"};
static const char *SPTH[10] = {"แมว", "หมา", "แฮมสเตอร์", "นก", "ไก่", "นาก", "หมี", "เสือ", "ลิง", "กระต่าย"};
static int spIdx(const char *s) { for (int i = 0; i < 10; i++) if (!strcmp(s, SPN[i])) return i; return 6; }
static Pet P;
static const char *DEATH[] = {"แก่ชรา (จากไปอย่างสงบ)", "อดอาหาร", "ป่วยหนักไม่ได้รักษา", "ถูกปล่อยปละละเลย"};

static float clampf(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
static void newPet() {
  memset(&P, 0, sizeof(P));
  P.magic = PET_MAGIC; P.born = P.ts = pt_now();
  P.food = 80; P.fun = 80; P.energy = 90; P.clean = 100;
  P.lifespan = 30 + pt_rand(7); P.stars = 3; P.scene = 0;
  strncpy(P.name, NAMES[pt_rand(12)], sizeof(P.name) - 1);
  strcpy(P.species, "bear");
}
static void cloudStartNew(const char *cause);
// a new pet after a death or a reset: chosen kind + name, stars carried over, default outfits (like the web)
static void startNewPet(const char *cause, const char *sp, const char *name) {
  int32_t stars = P.stars;
  cloudStartNew(cause);
  newPet(); P.stars = stars;
  if (sp && sp[0]) strlcpy(P.species, sp, sizeof P.species);
  if (name && name[0]) strlcpy(P.name, name, sizeof P.name);
  strcpy(P.wear[0][1], "ab1"); strcpy(P.wear[2][2], "ht1"); strcpy(P.wear[3][1], "aa1"); strcpy(P.wear[4][1], "ae1");
}
static float ageDays() { return ((P.dead ? P.deadTs : pt_now()) - P.born) / 86400.0f; }
static int stageIdx() { float d = ageDays(); for (int i = 0; i < 4; i++) if (d < STAGES[i].end) return i; return 4; }
static void die(int cause, uint32_t ts) { P.dead = 1; P.deadCause = cause; P.deadTs = ts; P.sleeping = 0; }
static bool dirtyFlag = false;
static void decay() {
  uint32_t now = pt_now();
  if (P.dead) { P.ts = now; return; }
  float h = (now - P.ts) / 3600.0f;
  if (h > 48) h = 48;
  if (h > 0) {
    float m = (P.sick ? 1.4f : 1) * STAGES[P.stage].m;
    if (P.sleeping) { P.food = clampf(P.food - 3 * h * m); P.fun = clampf(P.fun - 2 * h * m); P.energy = clampf(P.energy + 20 * h * (P.pillow > 0 ? P.pillow : 1)); P.clean = clampf(P.clean - 2 * h * m); }
    else { P.food = clampf(P.food - 8 * h * m); P.fun = clampf(P.fun - 6 * h * m); P.energy = clampf(P.energy - 4 * h); P.clean = clampf(P.clean - 5 * h * m); }
    if (P.sleeping && P.energy >= 100) P.sleeping = 0;
    int low = (P.food < 20) + (P.fun < 20) + (P.energy < 20) + (P.clean < 20);
    if (P.clean < 15 || low >= 3) P.neglect += h; else P.neglect = fmaxf(0, P.neglect - h * .5f);
    if (P.neglect >= (P.stage == 4 ? 1 : 2) && !P.sick && P.vitUntil < now) P.sick = 1;
    if (P.food <= 0) P.starveH += h; else P.starveH = fmaxf(0, P.starveH - h);
    if (P.sick) P.sickH += h; else P.sickH = 0;
    float mn = fminf(fminf(P.food, P.fun), fminf(P.energy, P.clean));
    if (low >= 3 && mn <= 5) P.critH += h; else P.critH = fmaxf(0, P.critH - h);
  }
  P.ts = now;
  uint32_t life = P.born + P.lifespan * 86400u;
  if (now >= life) die(0, life);
  else if (P.easy) {}
  else if (P.starveH >= 36) die(1, now);
  else if (P.sickH >= 48) die(2, now);
  else if (P.critH >= 48) die(3, now);
  if (!P.dead) { int si = stageIdx(); if (si > P.stage) P.stage = si; }
}
enum { ST_HAPPY, ST_HUNGRY, ST_SLEEP, ST_SICK, ST_SAD, ST_DIRTY, ST_TIRED, ST_ANGRY, ST_SULK, ST_SORROW, ST_CRY, ST_COAX, ST_DEAD };
static int petState() {
  if (P.dead) return ST_DEAD;
  if (P.sleeping) return ST_SLEEP;
  if (P.sick) return ST_SICK;
  int low = (P.food < 20) + (P.fun < 20) + (P.energy < 20) + (P.clean < 20);
  if (low >= 3) return ST_CRY;
  if (P.sulkUntil > pt_now()) return ST_SULK;
  if (P.food < 8 || P.clean < 8) return ST_ANGRY;
  if (P.fun < 10) return ST_SORROW;
  if (P.food < 20) return ST_HUNGRY;
  if (P.clean < 25) return ST_DIRTY;
  if (P.energy < 20) return ST_TIRED;
  if (P.fun < 25) return ST_SAD;
  if (P.fun < 50) return ST_COAX;
  return ST_HAPPY;
}
static const char *STMSG[] = {"อารมณ์ดี", "หิวแล้ว!", "zzz… กำลังหลับ", "ป่วย… กินยาหน่อย", "เหงา ชวนเล่นหน่อย", "ตัวเลอะ", "ง่วงมาก", "โกรธแล้วนะ!", "งอน… ไม่คุยด้วย", "เสียใจ…", "ฮือออ ร้องไห้อยู่", "อ้อน~ เล่นด้วยหน่อย", "จากไปแล้ว"};

// ---------- UI / effect state
static float petX = 120, petY = 225, tgtX = 120, tgtY = 225;   // logical coords, feet
static int dir = 0; static bool walking = false; static uint32_t idleUntil = 0;
static float hop = 0, hopV = 0;
static uint32_t frameN = 0;
static int eatT = 0, bathT = 0, playT = 0, danceT = 0, medT = 0; static uint8_t fxEmo = 0;
struct Floaty { float x, y, vy; int t; uint8_t kind; uint8_t emo; };   // kind 0 heart, 1 emoji, 2 bubble
static Floaty fl[24]; static int nfl = 0;
static float toyX = 0, toyY = 0, toyVY = 0; static int toyT = 0; static uint8_t toyEmo = 0;
static bool tabsOpen = false; static int tab = -1;   // 0 home 1 care 2 wear 3 scene 4 info 5 menu
static int careCat = -1, careArm = -1; static float careScroll = 0;
static char toastMsg[160]; static uint32_t toastUntil = 0;
static bool panelOpen = false;   // scene / info overlay
static uint16_t *thumbs[NSCENE];

static void toast(const char *m) { strncpy(toastMsg, m, sizeof(toastMsg) - 1); toastMsg[sizeof(toastMsg) - 1] = 0; toastUntil = pt_ms() + (strlen(m) > 60 ? 3200 : 2200); }
static void addFloat(float x, float y, uint8_t kind, uint8_t emo = 0) { if (nfl < 24) fl[nfl++] = {x, y, -0.8f - pt_rand(6) / 10.0f, 50, kind, emo}; }
static void hearts(int n) { for (int i = 0; i < n; i++) addFloat(petX - 14 + i * 12 + (int)pt_rand(6), petY - 50 - i * 4, 0); }

static bool inFp(float x, float y) {
  const Scene &s = SCENES[P.scene];
  for (int i = 0; i < s.nfp; i++) { const Rect4 &r = s.fp[i]; if (x >= r.x0 - 14 && x <= r.x1 + 14 && y >= r.y0 && y <= r.y1 + 6) return true; }
  return false;
}
static void pickTarget() {
  const Scene &s = SCENES[P.scene];
  for (int k = 0; k < 40; k++) {
    float x = 30 + pt_rand(180), y = s.wy0 + pt_rand(s.wy1 - s.wy0 + 1);
    if (!inFp(x, y)) { tgtX = x; tgtY = y; walking = true; return; }
  }
}
static void placePet() {
  const Scene &s = SCENES[P.scene];
  for (int k = 0; k < 60; k++) { float x = 40 + pt_rand(160), y = s.wy0 + pt_rand(s.wy1 - s.wy0 + 1); if (!inFp(x, y)) { petX = tgtX = x; petY = tgtY = y; return; } }
  petX = tgtX = 120; petY = tgtY = s.wy1;
}

// ---------- actions
static bool owned(int cat, int i) { const Item &it = CATS[cat].items[i]; return !it.stars || (P.inv >> (CATS[cat].base + i) & 1); }
static void useItem(int cat, int i) {
  const Item &it = CATS[cat].items[i];
  uint32_t now = pt_now();
  dirtyFlag = true;
  if (cat == K_FOOD) {
    if (P.sleeping) { toast("หลับอยู่ ปลุกก่อนนะ"); return; }
    if (P.food >= 95 && it.food >= 15) { toast("อิ่มแล้ว"); return; }
    P.food = clampf(P.food + it.food); P.fun = clampf(P.fun + it.fun); P.energy = clampf(P.energy + it.en); P.clean = clampf(P.clean - it.dirty);
    P.cntFeed++; eatT = 60; fxEmo = it.emo; addFloat(petX + 22, petY - 60, 1, it.emo); pt_beep(880, 60);
  } else if (cat == K_TOY) {
    if (P.sleeping) { toast("หลับอยู่ ปลุกก่อนนะ"); return; }
    if (P.energy < 10) { toast("เหนื่อยแล้ว พักก่อนนะ"); return; }
    P.fun = clampf(P.fun + it.fun); P.energy = clampf(P.energy + it.en); P.cntPlay++;
    playT = 150; toyT = 150; toyEmo = it.emo; toyX = petX + 30; toyY = petY - 40; toyVY = -3; walking = false;
  } else if (cat == K_HYG) {
    if (P.sleeping) { toast("หลับอยู่ ปลุกก่อนนะ"); return; }
    if (!(it.flag & 1) && P.clean >= 98 && !it.fun) { toast("สะอาดอยู่แล้ว"); return; }
    P.clean = clampf(P.clean + it.clean); P.fun = clampf(P.fun + it.fun); P.cntBath++;
    bathT = (it.flag & 1) ? 90 : 40; addFloat(petX + 22, petY - 60, 1, it.emo);
    if (it.flag & 1) toast("ฟอง ๆ สะอาดแล้ว");
    else toast(i == 1 ? "ล้างมือสะอาดแล้ว" : i == 2 ? "ฟันขาวสะอาด!" : i == 3 ? "เก่งมาก เข้าห้องน้ำเองได้" : i == 4 ? "ขนฟูสวยเลย" : "ตัดเล็บเรียบร้อย");
  } else if (cat == K_MED) {
    if (it.flag & 2) { toast(P.sick ? "ตัวร้อน! ป่วยอยู่ ต้องกินยานะ" : "ไม่มีไข้ แข็งแรงดี"); addFloat(petX + 22, petY - 60, 1, it.emo); return; }
    if (it.flag & (16 | 4)) {
      if (!P.sick) { toast("ไม่ได้ป่วย ไม่ต้องกินยา"); return; }
      P.sick = 0; P.sickH = 0; P.neglect = 0; P.cntMed++; medT = 60; P.fun = clampf(P.fun + it.fun); toast("หายป่วยแล้ว!"); addFloat(petX + 22, petY - 60, 1, it.emo); return;
    }
    if (it.flag & 8) { if (P.vitUntil > now) { toast("กินวิตามินไปแล้ว ภูมิดีอยู่"); return; } P.vitUntil = now + 8 * 3600; P.energy = clampf(P.energy + 10); toast("ภูมิดี 8 ชม. ไม่ป่วยง่าย"); addFloat(petX + 22, petY - 60, 1, it.emo); return; }
    P.fun = clampf(P.fun + it.fun); danceT = 30; toast("แปะแล้ว หายเจ็บนะ"); addFloat(petX + 22, petY - 60, 1, it.emo);
  } else {
    if (P.sleeping) { P.sleeping = 0; P.pillow = 0; P.napUntil = 0; toast("ตื่นแล้ว!"); return; }
    if (P.energy >= 95) { toast("ยังไม่ง่วงเลย"); return; }
    P.sleeping = 1; walking = false; dir = 0;
    P.pillow = i == 2 ? 1.2f : i == 3 ? 1.4f : i == 4 ? 1.8f : 0;
    P.napUntil = (it.flag & 32) ? now + 30 : 0;
    if (it.flag & 64) { int nn[] = {523, 659, 784, 659, 523, 392, 523}; for (int k = 0; k < 7; k++) pt_beep(nn[k], 300); }
    addFloat(petX + 22, petY - 60, 1, it.emo);
  }
}
static void tapItem(int cat, int i) {
  const Item &it = CATS[cat].items[i];
  if (!owned(cat, i)) {
    char b[96];
    if (P.stars < it.stars) { snprintf(b, sizeof b, "%s ใช้ ⭐%d (มี ⭐%d)", it.n, it.stars, (int)P.stars); toast(b); return; }
    if (careArm != i) { careArm = i; snprintf(b, sizeof b, "แตะอีกครั้งเพื่อแลก %s", it.n); toast(b); return; }
    P.stars -= it.stars; P.inv |= (uint64_t)1 << (CATS[cat].base + i); careArm = -1; dirtyFlag = true;
    snprintf(b, sizeof b, "ได้ %s แล้ว!", it.n); toast(b); pt_beep(1319, 120); return;
  }
  careArm = -1; useItem(cat, i);
}

// ---------- UI v2: big touch targets for a 1.8" screen
// screens
enum { SC_PET, SC_MENU, SC_CATS, SC_ITEMS, SC_SCENE, SC_INFO, SC_HOME, SC_TODO, SC_WATER, SC_ALARM, SC_ALEDIT, SC_TIMER, SC_GAMES, SC_GAME, SC_RING, SC_SCHED, SC_SETTINGS, SC_PORTAL, SC_FRIENDS, SC_WALKIE, SC_WTCHAT, SC_CHAT, SC_APPS, SC_WIFI, SC_KB, SC_HATCH, SC_SHOP, SC_WEAR };
static int scr = SC_HOME;
static float listScroll = 0;
static const uint16_t NAVY = 0x0866;   // rgb(10,12,34)
#define PANEL_BG NAVY
static const uint16_t PINK = 0xFCF7;   // #ff9fbd
static const uint16_t GOLD = 0xFE8C;   // #ffd166
#define FAB_X 274
#define FAB_Y 350
#define FAB_S 84

// half-size icon (nearest), used for floating emoji in the scene
static void iconHalf(const Icon &ic, int x, int y, uint8_t alpha = 255) {
  for (int j = 0; j < ic.h / 2; j++)
    for (int i = 0; i < ic.w / 2; i++) {
      uint8_t a = ic.a[(j * 2) * ic.w + i * 2];
      if (!a) continue;
      if (alpha != 255) a = a * alpha / 255;
      px(x + i, y + j, ic.px[(j * 2) * ic.w + i * 2], a);
    }
}

// battery: outline + level + "85%" (lightning when charging); right edge at xr, vertically centred on cy; returns its width
static int battBadge(int xr, int cy, const Font &f, uint16_t fg) {
  BattInfo b; pt_batt(b); if (!b.ok) return 0;
  int pct = b.pct < 0 ? 0 : b.pct > 100 ? 100 : b.pct; char t[8]; snprintf(t, sizeof t, "%d%%", pct);
  int tw = textW(f, t), bw = 28, bh = 15, gap = 5, w = bw + 3 + gap + tw;
  int x = xr - w, y = cy - bh / 2;
  uint16_t lc = b.chg || b.usb ? RGB(124, 224, 140) : pct <= 15 ? RGB(255, 99, 99) : pct <= 30 ? RGB(255, 209, 102) : fg;
  rrectLine(x, y, bw, bh, 4, 2, fg, 220); rect(x + bw, y + 4, 3, bh - 8, fg, 220);
  int fw = (bw - 6) * pct / 100; if (fw < 2 && pct > 0) fw = 2;
  if (fw > 0) rrect(x + 3, y + 3, fw, bh - 6, 2, lc);
  if (b.chg) { int cx = x + bw / 2; for (int k = 0; k < 5; k++) { rect(cx + 1 - k, y + 2 + k, 2, 1, RGB(20, 24, 40)); rect(cx - 2 + k, y + 7 + k, 2, 1, RGB(20, 24, 40)); } }
  text(f, t, x + bw + 3 + gap, cy - (int)lroundf(f.size * 1.511f / 2), lc == fg ? fg : lc);
  return w;
}
static void drawHUD() {
  char b[48];
  rect(4, 11, 360, 78, 0, 70);   // soft dark band so text reads on any scene
  snprintf(b, sizeof b, "%02d:%02d", pt_hour(), pt_min());
  int tw = text(F26, b, 14, 12, 0xFFFF);
  int bw = battBadge(354, 12 + 20, F20, 0xFFFF);
  snprintf(b, sizeof b, "%s · %s", P.name, STAGES[P.stage].n);
  int L = 14 + tw + 10, R = 354 - bw - 10;
  if (textW(F26, b) > R - L) strlcpy(b, P.name, sizeof b);
  int nw = textW(F26, b), nx = 184 - nw / 2; if (nx < L) nx = L; if (nx + nw > R) nx = R - nw;
  text(F26, b, nx, 12, 0xFFFF);
  const Icon *ic[4] = {&HUD_FOOD, &HUD_FUN, &HUD_EN, &HUD_CLEAN};
  uint16_t col[4] = {RGB(255, 159, 67), RGB(255, 107, 154), RGB(255, 212, 71), RGB(95, 211, 255)};
  float v[4] = {P.food, P.fun, P.energy, P.clean};
  for (int i = 0; i < 4; i++) {
    int x = 10 + i * 88, y = 48, w = 84;
    bool low = v[i] < 20;
    uint8_t fade = (low && (frameN / 15) % 2) ? 110 : 255;
    rrect(x, y, w, 36, 12, NAVY, 150 * fade / 255);
    if (low) rrectLine(x, y, w, 36, 12, 3, col[i], fade);
    icon(*ic[i], x + 5, y + 5, fade);
    rrect(x + 34, y + 12, w - 41, 12, 6, 0xFFFF, 56 * fade / 255);
    int fw = (int)((w - 41) * v[i] / 100);
    if (fw > 6) rrect(x + 34, y + 12, fw, 12, 6, col[i], fade);
  }
}

// compose species sprite + face + outfit into a 96x96 buffer, then draw it scaled for the stage
static uint16_t comp[96 * 96]; static uint8_t compM[96 * 96];
static void rdraw(const RImg &im) {
  const uint8_t *sp = im.sp; const uint16_t *p = im.px;
  for (int n = 0; n < im.n; n++, sp += 3) { int y = sp[0], x = sp[1], l = sp[2]; for (int k = 0; k < l; k++) { comp[y * 96 + x + k] = *p++; compM[y * 96 + x + k] = 1; } }
}
static int wearIdx(const char *id) { if (!id || !id[0]) return -1; for (int i = 0; i < NWID; i++) if (!strcmp(WID[i], id)) return i; return -1; }
static void composePet(int si, int st) {
  memset(compM, 0, sizeof(compM));
  rdraw(*RBASE[si][st]);
  int sg = P.stage > 4 ? 4 : P.stage;
  for (int slot = 0; slot < 3; slot++) { int wi = wearIdx(P.wear[sg][slot]); if (wi >= 0) rdraw(*RWEAR[si][wi]); }
}
static void drawComposite(int cx, int bottom, int size, int wpct, bool flip, uint16_t tint, uint8_t ta) {
  int w = size * wpct / 100, h = size, x0 = cx - w / 2, y0 = bottom - h;
  for (int j = 0; j < h; j++) {
    int yy = y0 + j; if ((unsigned)yy >= SH) continue; int sy = j * 96 / h;
    for (int i = 0; i < w; i++) {
      int sx = i * 96 / w; if (flip) sx = 95 - sx;
      int k = sy * 96 + sx; if (!compM[k]) continue;
      int xx = x0 + i; if ((unsigned)xx >= SW) continue;
      fb[yy * SW + xx] = ta ? blend(comp[k], tint, ta) : comp[k];
    }
  }
}
static void drawPet() {
  int st = petState();
  int sx = DX(petX), sy = DY(petY) + (int)hop;
  for (int j = -5; j <= 5; j++) { int hw = (int)(26 * sqrtf(1 - j * j / 25.0f)); rect(sx - hw, DY(petY) + j, hw * 2, 1, 0, 70); }
  int bob = (walking && (frameN / 5) % 2) ? -2 : 0;
  if (danceT > 0) bob = -(int)(fabsf(sinf(frameN * .45f)) * 7);
  uint16_t tint = 0; uint8_t ta = 0;
  if (st == ST_SICK) { tint = RGB(120, 200, 90); ta = 70; }
  if (st == ST_DEAD) { tint = RGB(200, 200, 210); ta = 150; }
  int si = spIdx(P.species);
  if (si != 6) {
    if (st == ST_SICK || st == ST_DEAD) ta = 0;
    static const int KS[5] = {64, 80, 96, 96, 96};
    int sg = P.stage > 4 ? 4 : P.stage, wpct = 100;
    if (!ta) {
      if (!strcmp(P.form, "grumpy")) { tint = RGB(90, 60, 140); ta = 56; }
      else if (!strcmp(P.form, "star")) { tint = RGB(255, 220, 90); ta = 56; }
      else if (!strcmp(P.form, "sporty")) { tint = RGB(255, 120, 60); ta = 30; }
      else if (!strcmp(P.form, "chubby")) { tint = RGB(255, 190, 200); ta = 38; wpct = 115; }
      if (sg == 4) { tint = RGB(200, 200, 210); ta = 76; }
    }
    composePet(si, st);
    drawComposite(sx, sy + 6 + bob, KS[sg], wpct, walking && dir > 0, tint, ta);
  }
  else if (walking && dir) sprite(BEAR_W, SPR_W, SPR_H, sx - SPR_W / 2, sy - SPR_H + bob, dir > 0, tint, ta);
  else sprite(BEAR_S, SPR_W, SPR_H, sx - SPR_W / 2, sy - SPR_H + bob, false, tint, ta);
  if (st == ST_SLEEP)
    for (int k = 0; k < 3; k++) { int t = (frameN + k * 20) % 60; text(F26, "z", sx + 22 + k * 10 + t / 6, sy - SPR_H - t / 2 + 4, 0xFFFF, 255 - t * 4); }
  if (eatT > 0) {
    rrect(sx - 22, sy - 16, 44, 14, 6, RGB(90, 169, 230));
    rrect(sx - 18, sy - 20, 36, 7, 3, RGB(191, 230, 255));
    iconHalf(*EMOJI[fxEmo], sx - EMOJI[fxEmo]->w / 4, sy - 44);
  }
}

static void drawEffects() {
  if (toyT > 0) {
    toyY += toyVY; toyVY += .35f;
    float floorY = petY - 2;
    if (toyY > floorY) { toyY = floorY; toyVY = -3.2f; pt_beep(660, 20); }
    if (frameN % 40 == 0) tgtX = 40 + pt_rand(160);
    toyX += (tgtX - toyX) * .03f;
    const Icon &ic = *EMOJI[toyEmo];
    iconHalf(ic, DX(toyX) - ic.w / 4, DY(toyY) - ic.h / 2);
  }
  if (bathT > 0 && frameN % 3 == 0) addFloat(petX - 18 + pt_rand(36), petY - 10, 2);
  if (medT > 0 && frameN % 6 == 0) addFloat(petX - 12 + pt_rand(24), petY - 20, 0);
  for (int i = 0; i < nfl;) {
    Floaty &f = fl[i];
    f.y += f.vy * (f.kind == 2 ? .7f : 1); f.t--;
    if (f.t <= 0) { fl[i] = fl[--nfl]; continue; }
    uint8_t a = f.t > 15 ? 255 : f.t * 17;
    if (f.kind == 0) {
      static const char *H[6] = {".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
      for (int j = 0; j < 6; j++) for (int k = 0; k < 7; k++) if (H[j][k] == 'X') rect(DX(f.x) + k * 4, DY(f.y) + j * 4, 4, 4, RGB(255, 107, 154), a);
    } else if (f.kind == 1) {
      const Icon &ic = *EMOJI[f.emo]; iconHalf(ic, DX(f.x) - ic.w / 4, DY(f.y) - 20, a);
    } else {
      int r = 6 + (i % 3); disc(DX(f.x), DY(f.y), r, RGB(207, 232, 245), a / 2); px(DX(f.x) - 2, DY(f.y) - 2, 0xFFFF, a);
    }
    i++;
  }
}

static void drawOverlays() {
  int h = pt_hour();
  const Scene &s = SCENES[P.scene];
  if (h >= 19 || h < 6) {
    rect(s.win.x0 * 3 / 2 + 4, DY(s.win.y0), (s.win.x1 - s.win.x0) * 3 / 2, (s.win.y1 - s.win.y0) * 3 / 2, RGB(18, 26, 72), 150);
    rect(4, 11, 360, 426, RGB(18, 26, 72), 70);
    if (s.lampX >= 0) for (int r = 60; r > 0; r -= 6) disc(DX(s.lampX), DY(s.lampY), r, RGB(255, 210, 140), 10);
  } else if (h >= 17) rect(4, 11, 360, 426, RGB(255, 140, 60), 22);
  if (P.sleeping) rect(4, 11, 360, 426, RGB(0, 0, 28), 82);
}

static void drawStrip() {
  char b[96];
  snprintf(b, sizeof b, "%s", eatT > 0 ? "อร่อย!" : bathT > 0 ? "ฟอง ๆ สะอาดแล้ว" : playT > 0 ? "กำลังเล่น" : danceT > 0 ? "ดีใจ!" : STMSG[petState()]);
  int w = textW(F26, b) + 28, x = 12;
  if (w > FAB_X - 20) w = FAB_X - 20;
  rrect(x, 378, w, 48, 16, NAVY, 170);
  text(F26, b, x + 14, 382, 0xFFFF);
}
static void drawFAB() {
  rrect(FAB_X, FAB_Y, FAB_S, FAB_S, 26, NAVY, 190);
  rrectLine(FAB_X, FAB_Y, FAB_S, FAB_S, 26, 4, PINK, 230);
  icon(FAB, FAB_X + 19, FAB_Y + 19);
}

static void drawDead() {
  rrect(16, 270, 336, 150, 20, NAVY, 240); rrectLine(16, 270, 336, 150, 20, 3, RGB(74, 81, 112));
  textC(F32, "RIP", 184, 276, RGB(207, 214, 255));
  char b[96]; snprintf(b, sizeof b, "%s · %s", P.name, DEATH[P.deadCause]); textC(F20, b, 184, 318, 0xFFFF);
  rrect(36, 356, 296, 54, 16, PINK); textC(F26, "เลี้ยงตัวใหม่", 184, 362, RGB(42, 16, 32));
}

static void drawToast() {
  if (pt_ms() > toastUntil) return;
  // up to two lines: break at the last space (or character) that fits 324 px
  char l1[160], l2[160] = ""; strlcpy(l1, toastMsg, sizeof l1);
  if (textW(F26, l1) > 324) {
    int n = strlen(toastMsg), cut = 0, sp = 0;
    for (int i = 1; i <= n; i++) { if (i < n && ((uint8_t)toastMsg[i] & 0xC0) == 0x80) continue; char t[160]; memcpy(t, toastMsg, i); t[i] = 0; if (textW(F26, t) > 324) break; cut = i; if (toastMsg[i] == ' ') sp = i; }
    if (sp > cut / 2) cut = sp;
    memcpy(l1, toastMsg, cut); l1[cut] = 0; strlcpy(l2, toastMsg + cut + (toastMsg[cut] == ' '), sizeof l2);
    while (textW(F26, l2) > 324) { int L = strlen(l2); do L--; while (L > 0 && ((uint8_t)l2[L] & 0xC0) == 0x80); l2[L] = 0; }
  }
  int w1 = textW(F26, l1), w2 = l2[0] ? textW(F26, l2) : 0, w = (w1 > w2 ? w1 : w2) + 32, h = l2[0] ? 88 : 48;
  int x = 184 - w / 2;
  rrect(x, 96, w, h, 16, RGB(236, 232, 216), 245);
  textC(F26, l1, 184, 100, RGB(35, 33, 28)); if (l2[0]) textC(F26, l2, 184, 140, RGB(35, 33, 28));
}

// ---- full-screen menus (v2.2: one big row per entry, items two per row)
static void panelHeader(const char *title, bool back) {
  rect(4, 11, 360, 66, NAVY, 255);
  if (back) { rrect(12, 18, 110, 52, 16, 0xFFFF, 30); text(F26, "‹ กลับ", 26, 22, 0xFFFF); }
  else { rrect(298, 18, 58, 52, 16, 0xFFFF, 30); textC(F32, "×", 327, 18, 0xFFFF); }
  textC(F32, title, back ? 240 : 184, 20, PINK);
}
#define LIST_Y0 84
#define ROW_H 104
#define ROW_GAP 10
static float listMax(int rows, int rowH) { float h = rows * (rowH + ROW_GAP) - (437 - LIST_Y0); return h > 0 ? h : 0; }
static void scrollBar(float mx) {
  if (mx <= 0) return;
  int th = 437 - LIST_Y0, bh = th * th / (th + (int)mx);
  rrect(358, LIST_Y0 + (int)((th - bh) * listScroll / mx), 5, bh, 2, 0xFFFF, 100);
}
// one wide row: icon on the left, big label
static void bigRow(int i, const Icon *ic, const char *label, bool on, const char *sub = 0, uint16_t subCol = GOLD) {
  int y = LIST_Y0 + i * (ROW_H + ROW_GAP) - (int)listScroll;
  if (y > 437 || y + ROW_H < 70) return;
  rrect(14, y, 340, ROW_H, 26, on ? PINK : 0xFFFF, on ? 255 : 28);
  if (ic) icon(*ic, 34, y + ROW_H / 2 - ic->h / 2);
  text(F32, label, 116, y + (sub ? 16 : 30), on ? RGB(42, 16, 32) : 0xFFFF);
  if (sub) text(F20, sub, 118, y + 60, on ? RGB(42, 16, 32) : subCol);
}
static int rowAt(int y) { if (y < LIST_Y0) return -1; int r = (y - LIST_Y0 + (int)listScroll); if (r % (ROW_H + ROW_GAP) >= ROW_H) return -1; return r / (ROW_H + ROW_GAP); }

// ---- coins (the web's S.coins), shop and wardrobe ------------------------------------------------
static int32_t coinBal = -1;            // -1: unknown (no account yet / not loaded)
static bool coinDirty = false;          // spent on the board, not pushed yet
static uint64_t wOwn = 0, wBought = 0;  // outfits owned (web S.inv.w) / bought on the board, by WID index
static uint8_t wearDirty = 0;           // outfit choice changed: write the wear map
static void coinPill(int xr, int y) {   // gold pill, right edge at xr
  char b[16]; snprintf(b, sizeof b, "%d", coinBal < 0 ? 0 : (int)coinBal);
  int tw = textW(F26, b), w = tw + 56, x = xr - w;
  rrect(x, y, w, 46, 23, RGB(255, 209, 102), 40);
  rrect(x + 10, y + 11, 24, 24, 12, RGB(255, 209, 102)); rrect(x + 15, y + 16, 14, 14, 7, RGB(230, 170, 40));
  text(F26, b, x + 42, y + 3, RGB(255, 209, 102));
}
// main menu: only what works today
static const int MENU_N = 3;
static void drawMenu() {
  rect(4, 11, 360, 426, NAVY, 240);
  bigRow(0, EMOJI[8], "ร้านค้า", false, "อาหารพิเศษ ใช้เหรียญ", GOLD);
  bigRow(1, &TAB_CARE, "เลี้ยง", false, "อาหาร ของเล่น ยา นอน", RGB(174, 183, 245));
  bigRow(2, &TAB_SCENE, "ฉาก", false, SCENES[P.scene].name, RGB(174, 183, 245));
  bigRow(3, EMOJI[14], "แต่งตัว", false, "หมวก เสื้อ ของตกแต่ง", RGB(174, 183, 245));
  bigRow(4, &TAB_INFO, "ข้อมูล", false, STMSG[petState()], RGB(174, 183, 245));
  bigRow(5, EMOJI[43], "มินิเกม", false, "เล่นได้ดาว", RGB(174, 183, 245));
  bigRow(6, EMOJI[63], "เพื่อน", false, "สัตว์ของทุกคน", RGB(174, 183, 245));
  bigRow(7, &TAB_HOME, "หน้าหลัก", false, "นาฬิกา · แอป", RGB(174, 183, 245));
  panelHeader("เมนู", false);
  if (coinBal >= 0) { char cb[16]; snprintf(cb, sizeof cb, "%d", (int)coinBal); coinPill(12 + textW(F26, cb) + 56, 21); }
  scrollBar(listMax(8, ROW_H));
}
static void drawCats() {
  rect(4, 11, 360, 426, NAVY, 240);
  for (int i = 0; i < 5; i++) {
    bool on = i == K_SLEEP && P.sleeping;
    bigRow(i, CATS[i].ic, on ? "ตื่น" : CATS[i].n, on);
  }
  panelHeader("เลี้ยง", true);
  char b[72]; snprintf(b, sizeof b, "⭐%d", (int)P.stars); textR(F26, b, 352, 52, GOLD);
  scrollBar(listMax(5, ROW_H));
}
// items: 2 per row
#define IT_W 166
#define IT_H 150
#define IT_X(c) (14 + (c) * 174)
static float itemsMax() { return listMax((CATS[careCat].count + 1) / 2, IT_H); }
static void drawItems() {
  const Cat &c = CATS[careCat];
  rect(4, 11, 360, 426, NAVY, 240);
  for (int i = 0; i < c.count; i++) {
    int x = IT_X(i % 2), y = LIST_Y0 + (i / 2) * (IT_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + IT_H < 70) continue;
    bool own = owned(careCat, i);
    rrect(x, y, IT_W, IT_H, 26, 0xFFFF, careArm == i ? 60 : 28);
    if (careArm == i) rrectLine(x, y, IT_W, IT_H, 26, 3, GOLD);
    const Icon &ic = *EMOJI[c.items[i].emo];
    icon(ic, x + IT_W / 2 - ic.w / 2, y + 12, own ? 255 : 90);
    const char *lab = c.items[i].n; char b[72];
    if (careCat == K_SLEEP && i == 0 && P.sleeping) lab = "ตื่น";
    if (!own) { snprintf(b, sizeof b, careArm == i ? "แลก?" : "⭐%d", c.items[i].stars); lab = b; }
    const Font &f = textW(F26, lab) > IT_W - 8 ? F20 : F26;
    textC(f, lab, x + IT_W / 2, y + 100, own ? 0xFFFF : GOLD);
  }
  panelHeader(c.n, true);
  scrollBar(itemsMax());
}
static void makeThumbs() {
  for (int s = 0; s < NSCENE; s++) {
    if (!thumbs[s]) thumbs[s] = (uint16_t *)malloc(120 * 142 * 2);
    if (!thumbs[s]) continue;
    for (int y = 0; y < 142; y++) for (int x = 0; x < 120; x++) thumbs[s][y * 120 + x] = bgPtr(SCENES[s].bgi)[(y * 3) * BG_W + x * 3];
  }
}
static void drawScenes() {
  rect(4, 11, 360, 426, NAVY, 240);
  for (int s = 0; s < NSCENE; s++) {
    int y = LIST_Y0 + s * (ROW_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + ROW_H < 70) continue;
    bool on = P.scene == s;
    rrect(14, y, 340, ROW_H, 22, on ? PINK : 0xFFFF, on ? 255 : 28);
    if (thumbs[s]) for (int j = 0; j < ROW_H - 12; j++) { int yy = y + 6 + j; if (yy >= 77 && yy < SH) memcpy(fb + yy * SW + 22, thumbs[s] + (j + 30) * 120, 120 * 2); }
    text(F26, SCENES[s].name, 156, y + 34, on ? RGB(42, 16, 32) : 0xFFFF);
  }
  panelHeader("ฉาก", true);
  scrollBar(listMax(NSCENE, ROW_H));
}
static void openHatch(const char *cause, bool fromInfo);
static uint32_t infoAskAt = 0; static int infoBtnY = 0;
static void drawInfo() {
  rect(4, 11, 360, 426, PANEL_BG);
  char b[96]; int y = 86 - (int)listScroll;
  snprintf(b, sizeof b, "%s · %s", P.name, SPTH[spIdx(P.species)]); text(F32, b, 20, y, 0xFFFF); y += 48;
  float ad = ageDays();
  if (ad < 1) snprintf(b, sizeof b, "ช่วงวัย: %s · อายุ %d ชม.", STAGES[P.stage].n, (int)(ad * 24)); else snprintf(b, sizeof b, "ช่วงวัย: %s · อายุ %d วัน", STAGES[P.stage].n, (int)ad);
  text(F20, b, 20, y, RGB(174, 183, 245)); y += 32;
  if (!P.dead && P.stage < 4) {
    float left = STAGES[P.stage].end - ad; if (left < 0) left = 0;
    if (left < 1) snprintf(b, sizeof b, "โตเป็นช่วงถัดไปในอีก %d ชม.", (int)ceilf(left * 24)); else snprintf(b, sizeof b, "โตเป็นช่วงถัดไปในอีก %d วัน", (int)ceilf(left));
    text(F20, b, 20, y, RGB(174, 183, 245)); y += 32;
  }
  y += 6;
  const char *lb[4] = {"อิ่ม", "สุข", "พลัง", "สะอาด"};
  float v[4] = {P.food, P.fun, P.energy, P.clean};
  uint16_t col[4] = {RGB(255, 159, 67), RGB(255, 107, 154), RGB(255, 212, 71), RGB(95, 211, 255)};
  for (int i = 0; i < 4; i++) {
    text(F26, lb[i], 20, y, 0xFFFF);
    rrect(116, y + 10, 180, 18, 9, 0xFFFF, 40); rrect(116, y + 10, (int)(180 * v[i] / 100), 18, 9, col[i]);
    snprintf(b, sizeof b, "%d", (int)v[i]); textR(F26, b, 352, y, 0xFFFF); y += 44;
  }
  y += 4;
  rrect(20, y, 328, 92, 18, 0xFFFF, 22);
  snprintf(b, sizeof b, "กิน %u · เล่น %u · อาบน้ำ %u · ยา %u", (unsigned)P.cntFeed, (unsigned)P.cntPlay, (unsigned)P.cntBath, (unsigned)P.cntMed); textC(F20, b, 184, y + 10, 0xFFFF);
  snprintf(b, sizeof b, "ดาว %d%s", (int)P.stars, coinBal >= 0 ? "" : ""); int tw = textW(F26, b);
  char c2[24] = ""; if (coinBal >= 0) snprintf(c2, sizeof c2, "   เหรียญ %d", (int)coinBal);
  int tw2 = textW(F26, c2), x0 = 184 - (tw + tw2) / 2;
  text(F26, b, x0, y + 46, GOLD); if (c2[0]) text(F26, c2, x0 + tw, y + 46, RGB(255, 209, 102));
  y += 104;
  bool ask = infoAskAt && pt_ms() - infoAskAt < 3000; if (!ask) infoAskAt = 0;
  infoBtnY = y + (int)listScroll;
  rrect(20, y, 328, 58, 18, RGB(255, 125, 99), ask ? 150 : 55); textC(F20, ask ? "แตะอีกครั้งเพื่อยืนยัน" : "เริ่มเลี้ยงตัวใหม่ (แตะ 2 ครั้ง)", 184, y + 14, ask ? 0xFFFF : RGB(255, 180, 164));
  panelHeader("ข้อมูล", true);
}
static float infoMax() { float h = infoBtnY + 58 + 16 - 437; return h > 0 ? h : 0; }
static void tapInfo(int x, int y) {
  (void)x; int by = infoBtnY - (int)listScroll;
  if (y < by || y >= by + 58) return;
  if (infoAskAt && pt_ms() - infoAskAt < 3000) { infoAskAt = 0; openHatch("ถูกรีเซ็ต", true); }
  else { infoAskAt = pt_ms(); pt_beep(990, 30); }
}

// ---------- Round 2: home screen + apps (todo, water, alarm, timer) + kids games
// Persisted separately from the pet.
#define TZS 25200   // Thailand UTC+7
struct Alarm { uint8_t h, m, on, days; };   // days bit0=Sun..bit6=Sat
struct Apps {
  uint32_t magic, day;
  uint8_t todo[8];
  uint8_t water, goal, hist[7], allBonus;
  Alarm al[3];
  uint32_t lastFire[3];
  uint32_t gamesPlayed, best[4];
};
#define APPS_MAGIC 0x41500002
static Apps A;
static uint32_t localSec() { return pt_now() + TZS; }
static uint32_t localDay() { return localSec() / 86400; }
static int weekday() { return (int)((localDay() + 4) % 7); }   // 1970-01-01 was Thursday
static const char *WD[7] = {"อาทิตย์", "จันทร์", "อังคาร", "พุธ", "พฤหัส", "ศุกร์", "เสาร์"};
static const char *WD1[7] = {"อา", "จ", "อ", "พ", "พฤ", "ศ", "ส"};
static const char *MON[12] = {"ม.ค.", "ก.พ.", "มี.ค.", "เม.ย.", "พ.ค.", "มิ.ย.", "ก.ค.", "ส.ค.", "ก.ย.", "ต.ค.", "พ.ย.", "ธ.ค."};
static void civil(uint32_t days, int &y, int &m, int &d) {
  int64_t z = days + 719468; int64_t era = (z >= 0 ? z : z - 146096) / 146097; unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; y = (int)yoe + (int)era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100); unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1; m = mp < 10 ? mp + 3 : mp - 9; y += (m <= 2);
}
static bool appsDirty = false;
static void appsNewDay() {
  uint32_t d = localDay();
  if (A.day == d) return;
  // shift water history by the number of days passed
  uint32_t gap = A.day ? d - A.day : 7;
  for (uint32_t k = 0; k < gap && k < 7; k++) { for (int i = 0; i < 6; i++) A.hist[i] = A.hist[i + 1]; A.hist[6] = (k == 0) ? A.water : 0; }
  A.day = d; A.water = 0; memset(A.todo, 0, sizeof(A.todo)); A.allBonus = 0; appsDirty = true;
}
static void appsInit() {
  if (!pt_loadK("apps", &A, sizeof(A)) || A.magic != APPS_MAGIC) {
    memset(&A, 0, sizeof(A)); A.magic = APPS_MAGIC; A.goal = 8;
    A.al[0] = {7, 0, 0, 0x3E}; A.al[1] = {19, 30, 0, 0x7F}; A.al[2] = {12, 0, 0, 0x7F};
  }
  appsNewDay();
}

// ---- shared bits
static void iconS(const Icon &ic, int x, int y, int size, uint8_t alpha = 255) {   // nearest scale into size x size
  int mx = ic.w > ic.h ? ic.w : ic.h;
  int w = ic.w * size / mx, h = ic.h * size / mx;
  x += (size - w) / 2; y += (size - h) / 2;
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    int sx = i * mx / size, sy = j * mx / size;
    uint8_t a = ic.a[sy * ic.w + sx];
    if (a) px(x + i, y + j, ic.px[sy * ic.w + sx], alpha == 255 ? a : a * alpha / 255);
  }
}
static int ringing = 0; static uint32_t ringUntil = 0, ringNext = 0; static char ringTitle[48]; static int ringFrom = 0;
static bool wantWake = false;
static void startRing(const char *t) {
  strncpy(ringTitle, t, sizeof(ringTitle) - 1); ringing = 1; ringUntil = pt_ms() + 60000; ringNext = 0; ringFrom = scr; scr = SC_RING; wantWake = true;
}
static void ringTick() {
  if (!ringing) return;
  if (pt_ms() > ringUntil) { ringing = 0; scr = ringFrom == SC_RING ? SC_HOME : ringFrom; return; }
  if (pt_ms() >= ringNext) { ringNext = pt_ms() + 1400; int nn[] = {784, 988, 784, 988}; for (int k = 0; k < 4; k++) pt_beep(nn[k], 160); }
}
static void alarmsCheck() {
  uint32_t ls = localSec();
  int h = (ls / 3600) % 24, m = (ls / 60) % 60, wd = weekday();
  for (int i = 0; i < 3; i++) {
    Alarm &a = A.al[i];
    if (!a.on || !(a.days >> wd & 1) || a.h != h || a.m != m) continue;
    if (ls - A.lastFire[i] < 120) continue;
    A.lastFire[i] = ls; appsDirty = true;
    char b[48]; snprintf(b, sizeof b, "%02d:%02d ตื่นได้แล้ว!", a.h, a.m); startRing(b);
  }
}
// timer
static int tmMode = 0;   // 0 countdown, 1 stopwatch
static uint32_t tmTotal = 180, tmLeft = 180, tmStart = 0, swAcc = 0; static bool tmRun = false;
static void timerTick() {
  if (tmMode == 0 && tmRun) {
    uint32_t el = (pt_ms() - tmStart) / 1000;
    tmLeft = el >= tmTotal ? 0 : tmTotal - el;
    if (tmLeft == 0) { tmRun = false; tmLeft = tmTotal; startRing("หมดเวลาแล้ว!"); }
  }
}
static void netApply(); static void remindersCheck(); static void cloudAlarmsCheck(); static void webTimerTick(); static bool useCloudAlarms();
// called every loop (also while the screen is off)
static void ptBackground() {
  appsNewDay(); netApply(); if (useCloudAlarms()) cloudAlarmsCheck(); else alarmsCheck(); remindersCheck(); timerTick(); webTimerTick(); ringTick();
  if (appsDirty && frameN % 60 == 0) { pt_saveK("apps", &A, sizeof(A)); appsDirty = false; }
}

struct NetTodo { char id[20]; char t[124]; char tm[6]; char due[11]; uint8_t done; };
struct NetEv { char id[20]; char t[124]; char d[11]; char tm[6]; };
struct NetAP { char ssid[33]; int8_t rssi; uint8_t lock; };
struct NetCal { char t[96]; char d[11]; char tm[6]; };   // read-only calendar (Google/Apple .ics via server)
struct NetAl { char id[20]; char tm[6]; char l[96]; uint8_t on, days; };   // days bit0=Sun..bit6=Sat
struct Friend { char k[17], u[33], n[41], sp[10], mood[8], h[6], s[6], a[6]; uint8_t dead, liked; uint16_t likes; };
struct Contact { char u[17], name[33], sp[10]; uint8_t st; uint16_t unread; };
struct WtMsg { int32_t id; uint8_t me, heard; float secs; };
struct NetView {
  uint8_t wifi;      // 0 off, 1 connecting, 2 connected, 3 failed
  uint8_t acct;      // 0 none, 1 ok, 2 auth error
  uint8_t portal;    // 1 = setup hotspot running
  uint8_t syncing;
  char ssid[33], user[33], apName[24], portalMsg[96];
  uint32_t syncAt;   // unix seconds of last good sync
  int ntodo; NetTodo todo[24];
  int nev; NetEv ev[24];
  int nap; NetAP ap[16]; uint8_t scanning, setupBusy;
  uint8_t otaState, otaPct; char otaVer[12], otaMsg[64];   // otaState: 0 idle 1 checking 2 new version 3 updating 4 failed 5 up to date
  int ncal; NetCal cal[40]; uint32_t calAt; uint8_t calLinked; char calErr[48];
  int waterCup, waterGoal, waterToday; int wlog[7];   // wlog[6] = today
  int nal; NetAl al[12];
  int nfr; Friend fr[30];
  int ncon; Contact con[12];
  int nth; WtMsg th[12];
  uint16_t wtUnread; uint32_t wtNewSeq; char wtNewName[33];
  uint8_t socBusy, wtSending; int32_t playId;
  uint8_t vBusy; char vName[40]; uint32_t vNameSeq;   // add by voice running / a new pet's name heard by voice
  int nknown; char known[10][33];   // saved Wi-Fi networks (newest first)
  // diagnostics (shown in Settings -> tap the Wi-Fi box)
  char dFn[20]; int16_t dCode; char dSync[40]; char dPrev[40]; uint8_t dReason; int8_t dRssi; char dIp[16];
  uint32_t dHeap, dHeapMin, dStackMin, dBootN; uint16_t dOk, dFail;
  uint32_t ver;      // bumped on every update
};
#define FW_VER "6.13.0"

static NetView NV;
enum { NC_PORTAL = 1, NC_PORTAL_STOP, NC_SYNC, NC_LOGOUT, NC_TODO, NC_WATER, NC_LIKE, NC_FRIENDS, NC_WT_CONTACTS, NC_WT_THREAD, NC_WT_PLAY, NC_WT_SEND,
       NC_TODO_CLR, NC_CUP, NC_GOAL, NC_AL_TOG, NC_AL_SAVE, NC_AL_DEL, NC_EV_DEL, NC_SCAN, NC_WIFI_SET, NC_LOGIN, NC_OTA_CHECK, NC_OTA_RUN,
       NC_TODO_ADD, NC_EV_ADD, NC_VOICE_ADD, NC_WIFI_FORGET };
#define NC_IS_OP(c) ((c) == NC_TODO || (c) == NC_WATER || ((c) >= NC_TODO_CLR && (c) <= NC_EV_DEL) || (c) == NC_TODO_ADD || (c) == NC_EV_ADD)
void pt_netCmd(int cmd, const char *arg);

static void todayStr(char *o) { int y, m, d; civil(localDay(), y, m, d); sprintf(o, "%04d-%02d-%02d", y, m, d); }
static void dayStr(uint32_t day, char *o) { int y, m, d; civil(day, y, m, d); sprintf(o, "%04d-%02d-%02d", y, m, d); }
static int todoVisible(int *idx) {   // family todos for today (open, or done today), overdue first
  char td[12]; todayStr(td); int n = 0;
  for (int i = 0; i < NV.ntodo && n < 24; i++) { NetTodo &t = NV.todo[i]; if (t.due[0] && strcmp(t.due, td) > 0) continue; if (t.done && strcmp(t.due, td) != 0) continue; idx[n++] = i; }
  return n;
}
// ---- home
#define HOME_N 10
static const char *HOME_L[HOME_N] = {"เลี้ยงสัตว์", "วอ", "งานวันนี้", "ตารางนัด", "ดื่มน้ำ", "นาฬิกาปลุก", "จับเวลา", "มินิเกม", "เพื่อน", "ตั้งค่า"};
static const uint8_t HOME_E[HOME_N] = {0, 62, 39, 58, 40, 41, 42, 43, 63, 60};
#define HT_W 166
#define HT_H 112
static void drawHome() {
  rect(0, 0, SW, SH, 0);
  // gradient band
  for (int y = 11; y < 437; y++) rect(4, y, 360, 1, RGB(20 + (y < 200 ? (200 - y) / 12 : 0), 24, 66 + (y < 200 ? (200 - y) / 5 : 0)));
  uint32_t ls = localSec();
  char b[48];
  snprintf(b, sizeof b, "%02d:%02d", (int)(ls / 3600 % 24), (int)(ls / 60 % 60));
  textC(F72, b, 184, 2 - (int)listScroll, 0xFFFF);
  int y, m, d; civil(localDay(), y, m, d);
  snprintf(b, sizeof b, "วัน%s %d %s", WD[weekday()], d, MON[m - 1]);
  textC(F20, b, 184, 92 - (int)listScroll, RGB(174, 183, 245));
  for (int i = 0; i < HOME_N; i++) {
    int x = 14 + (i % 2) * 174, yy = 132 + (i / 2) * (HT_H + 10) - (int)listScroll;
    if (yy > 437 || yy + HT_H < 11) continue;
    rrect(x, yy, HT_W, HT_H, 26, 0xFFFF, 26);
    if (i == 0) { int si = spIdx(P.species); if (si != 6) { composePet(si, 0); drawComposite(x + HT_W / 2, yy + 74, 80, 100, false, 0, 0); } else sprite(BEAR_S, SPR_W, SPR_H, x + HT_W / 2 - SPR_W / 2 + 10, yy + 2, false); }
    else iconS(*EMOJI[HOME_E[i]], x + HT_W / 2 - 30, yy + 8, 60);
    textC(F26, HOME_L[i], x + HT_W / 2, yy + 72, 0xFFFF);
    if (i == 1 && NV.wtUnread) { snprintf(b, sizeof b, "%d", NV.wtUnread); disc(x + HT_W - 22, yy + 20, 15, RGB(255, 93, 122)); textC(F20, b, x + HT_W - 22, yy + 7, 0xFFFF); }
    if (i == 2) { int n = 0; for (int k = 0; k < 6; k++) n += A.todo[k]; if (n < 6) { snprintf(b, sizeof b, "%d", 6 - n); disc(x + HT_W - 22, yy + 20, 15, RGB(255, 93, 122)); textC(F20, b, x + HT_W - 22, yy + 7, 0xFFFF); } }
    if (i == 4) { snprintf(b, sizeof b, "%d/%d", A.water, A.goal); textR(F20, b, x + HT_W - 10, yy + 8, RGB(95, 211, 255)); }
  }
}
static float homeMax() { float h = 132 + 5 * (HT_H + 10) - 437; return h > 0 ? h : 0; }

// ---- todo (kids daily tasks; each gives a star, all done gives +2)
#define TODO_N 6
static const char *TODO_L[TODO_N] = {"แปรงฟันตอนเช้า", "กินข้าวเช้า", "อาบน้ำ", "เก็บของเล่น", "อ่านหนังสือ", "แปรงฟันก่อนนอน"};
static const uint8_t TODO_E[TODO_N] = {19, 0, 17, 14, 38, 19};
static void drawTodo() {
  rect(4, 11, 360, 426, NAVY, 240);
  for (int i = 0; i < TODO_N; i++) {
    int y = LIST_Y0 + i * (ROW_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + ROW_H < 70) continue;
    bool done = A.todo[i];
    rrect(14, y, 340, ROW_H, 26, done ? RGB(143, 224, 168) : 0xFFFF, done ? 255 : 28);
    iconS(*EMOJI[TODO_E[i]], 28, y + 20, 64, done ? 150 : 255);
    text(F26, TODO_L[i], 104, y + 34, done ? RGB(16, 48, 26) : 0xFFFF);
    rrect(300, y + 30, 44, 44, 12, done ? RGB(47, 140, 80) : 0xFFFF, done ? 255 : 60);
    if (done) { for (int t = -2; t <= 2; t++) { for (int k = 0; k < 9; k++) px(310 + k, y + 50 + k + t, 0xFFFF); for (int k = 0; k < 18; k++) px(319 + k, y + 59 - k + t, 0xFFFF); } }
  }
  int fam[24], nf = todoVisible(fam);
  for (int k = 0; k < nf; k++) {
    int y = LIST_Y0 + (TODO_N + k) * (ROW_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + ROW_H < 70) continue;
    NetTodo &t = NV.todo[fam[k]]; bool done = t.done;
    rrect(14, y, 340, ROW_H, 26, done ? RGB(143, 224, 168) : RGB(95, 160, 255), done ? 255 : 70);
    iconS(*EMOJI[61], 28, y + 22, 60, done ? 150 : 255);
    char b2[96]; snprintf(b2, sizeof b2, "%s", t.t); text(F26, b2, 104, y + (t.tm[0] ? 20 : 34), done ? RGB(16, 48, 26) : 0xFFFF);
    if (t.tm[0]) text(F20, t.tm, 106, y + 60, done ? RGB(16, 48, 26) : RGB(200, 215, 255));
    rrect(300, y + 30, 44, 44, 12, done ? RGB(47, 140, 80) : 0xFFFF, done ? 255 : 60);
    if (done) { for (int q = -2; q <= 2; q++) { for (int kk = 0; kk < 9; kk++) px(310 + kk, y + 50 + kk + q, 0xFFFF); for (int kk = 0; kk < 18; kk++) px(319 + kk, y + 59 - kk + q, 0xFFFF); } }
  }
  panelHeader("งานวันนี้", true);
  int n = 0; for (int k = 0; k < TODO_N; k++) n += A.todo[k];
  char b[72]; snprintf(b, sizeof b, "%d/%d", n, TODO_N); textR(F26, b, 352, 52, RGB(143, 224, 168));
  scrollBar(listMax(TODO_N + nf, ROW_H));
}
static void tapTodo(int y) {
  int r = rowAt(y);
  if (r >= TODO_N) {
    int fam[24], nf = todoVisible(fam);
    if (r - TODO_N < nf) { NetTodo &t = NV.todo[fam[r - TODO_N]]; t.done = !t.done; pt_netCmd(NC_TODO, t.id); if (t.done) { pt_beep(1047, 80); pt_beep(1568, 120); toast("ทำเสร็จแล้ว!"); } }
    return;
  }
  if (r < 0) return;
  if (A.todo[r]) { A.todo[r] = 0; appsDirty = true; return; }
  A.todo[r] = 1; appsDirty = true; P.stars++; dirtyFlag = true;
  pt_beep(1047, 80); pt_beep(1319, 80); pt_beep(1568, 140);
  int n = 0; for (int k = 0; k < TODO_N; k++) n += A.todo[k];
  if (n == TODO_N && !A.allBonus) { A.allBonus = 1; P.stars += 2; toast("ครบทุกงาน! +3 ⭐"); }
  else toast("เก่งมาก! +1 ⭐");
}

// ---- water
static void drawWater() {
  rect(4, 11, 360, 426, NAVY, 240);
  panelHeader("ดื่มน้ำ", true);
  // cup
  int cx = 96, top = 92, h = 168, w = 120;
  rrect(cx - w / 2 - 5, top - 5, w + 10, h + 10, 22, RGB(95, 211, 255));
  rrect(cx - w / 2, top, w, h, 18, RGB(10, 30, 60));
  int fh = h * (A.water > A.goal ? A.goal : A.water) / A.goal;
  if (fh > 0) rrect(cx - w / 2, top + h - fh, w, fh, 18, RGB(60, 160, 230));
  for (int k = 0; k < A.goal && fh > 6; k++) { int bx = cx - 40 + (k * 23) % 80, by = top + h - 10 - (k * 37 + frameN) % (fh > 12 ? fh - 6 : 6); disc(bx, by, 4, 0xFFFF, 90); }
  char b[72]; snprintf(b, sizeof b, "%d", A.water);
  textC(F72, b, 270, 92, 0xFFFF);
  snprintf(b, sizeof b, "จาก %d แก้ว", A.goal); textC(F26, b, 270, 176, A.water >= A.goal ? RGB(143, 224, 168) : RGB(174, 183, 245));
  if (A.water >= A.goal) textC(F20, "ครบแล้ว เก่งมาก!", 270, 212, RGB(143, 224, 168));
  // buttons
  rrect(14, 278, 250, 70, 24, RGB(95, 211, 255)); iconS(*EMOJI[40], 30, 285, 56); text(F32, "ดื่ม 1 แก้ว", 92, 290, RGB(10, 30, 60));
  rrect(274, 278, 80, 70, 24, 0xFFFF, 40); textC(F32, "−", 314, 288, 0xFFFF);
  // 7-day chart
  for (int i = 0; i < 7; i++) {
    int v = i == 6 ? A.water : A.hist[i + 1 > 6 ? 6 : i + 1];
    if (i < 6) v = A.hist[i + 1];
    int bh = 46 * (v > A.goal ? A.goal : v) / A.goal, x = 30 + i * 46;
    rrect(x, 426 - 46, 26, 46, 6, 0xFFFF, 25);
    if (bh > 3) rrect(x, 426 - bh, 26, bh, 6, v >= A.goal ? RGB(143, 224, 168) : RGB(58, 74, 154));
    textC(F16, WD1[(weekday() + 1 + i) % 7], x + 13, 380 - 22, RGB(143, 152, 214));
  }
}
static void tapWater(int x, int y) {
  if (y >= 278 && y < 348) {
    if (x < 264) { if (A.water < 20) A.water++; appsDirty = true; if (NV.acct == 1) pt_netCmd(NC_WATER, "1"); pt_beep(659, 60); pt_beep(988, 90); if (A.water == A.goal) { P.stars++; dirtyFlag = true; toast("ดื่มน้ำครบ! +1 ⭐"); } }
    else if (A.water > 0) { A.water--; appsDirty = true; if (NV.acct == 1) pt_netCmd(NC_WATER, "-1"); }
  }
}

// ---- alarms
static int alEdit = 0;
static void drawAlarms() {
  rect(4, 11, 360, 426, NAVY, 240);
  char b[40];
  for (int i = 0; i < 3; i++) {
    Alarm &a = A.al[i];
    int y = LIST_Y0 + i * (ROW_H + ROW_GAP);
    rrect(14, y, 340, ROW_H, 26, 0xFFFF, a.on ? 40 : 20);
    snprintf(b, sizeof b, "%02d:%02d", a.h, a.m); text(F32, b, 32, y + 14, a.on ? 0xFFFF : RGB(143, 152, 214));
    char d[64] = ""; if (a.days == 0x7F) strcpy(d, "ทุกวัน"); else if (a.days == 0x3E) strcpy(d, "จันทร์–ศุกร์"); else { for (int k = 0; k < 7; k++) if (a.days >> k & 1) { strcat(d, WD1[k]); strcat(d, " "); } }
    text(F20, d, 34, y + 60, RGB(174, 183, 245));
    // switch
    int sx = 270, sy = y + 32;
    rrect(sx, sy, 70, 40, 20, a.on ? GOLD : RGB(58, 65, 128));
    disc(a.on ? sx + 50 : sx + 20, sy + 20, 15, 0xFFFF);
  }
  panelHeader("นาฬิกาปลุก", true);
  textC(F16, "แตะเวลาเพื่อแก้ไข · แตะสวิตช์เพื่อเปิด/ปิด", 184, 422 - 8, RGB(143, 152, 214));
}
static void tapAlarms(int x, int y) {
  int r = (y - LIST_Y0) / (ROW_H + ROW_GAP);
  if (y < LIST_Y0 || r < 0 || r > 2) return;
  if (x > 250) { A.al[r].on = !A.al[r].on; appsDirty = true; toast(A.al[r].on ? "เปิดปลุกแล้ว" : "ปิดปลุกแล้ว"); return; }
  alEdit = r; scr = SC_ALEDIT;
}
static void drawAlEdit() {
  rect(4, 11, 360, 426, NAVY, 240);
  panelHeader("ตั้งเวลาปลุก", true);
  Alarm &a = A.al[alEdit];
  char b[72];
  // hour / minute with big +/- buttons
  for (int k = 0; k < 2; k++) {
    int cx = k == 0 ? 100 : 268;
    rrect(cx - 70, 84, 140, 56, 18, 0xFFFF, 40); textC(F32, "+", cx, 92, 0xFFFF);
    snprintf(b, sizeof b, "%02d", k == 0 ? a.h : a.m); textC(F72, b, cx, 140, 0xFFFF);
    rrect(cx - 70, 232, 140, 56, 18, 0xFFFF, 40); textC(F32, "−", cx, 240, 0xFFFF);
  }
  textC(F72, ":", 184, 136, 0xFFFF);
  for (int d = 0; d < 7; d++) {
    int x = 14 + d * 49; bool on = a.days >> d & 1;
    rrect(x, 304, 44, 50, 14, on ? GOLD : 0xFFFF, on ? 255 : 30);
    textC(F20, WD1[d], x + 22, 314, on ? RGB(42, 30, 0) : 0xFFFF);
  }
  rrect(14, 366, 340, 62, 22, PINK); textC(F26, a.on ? "บันทึก" : "บันทึกและเปิดปลุก", 184, 380, RGB(42, 16, 32));
}
static void tapAlEdit(int x, int y) {
  Alarm &a = A.al[alEdit];
  int k = x < 184 ? 0 : 1;
  if (y >= 84 && y < 140) { if (k == 0) a.h = (a.h + 1) % 24; else a.m = (a.m + 5) % 60; }
  else if (y >= 232 && y < 288) { if (k == 0) a.h = (a.h + 23) % 24; else a.m = (a.m + 55) % 60; }
  else if (y >= 304 && y < 354) { int d = (x - 14) / 49; if (d >= 0 && d < 7) { a.days ^= 1 << d; if (!a.days) a.days = 1 << d; } }
  else if (y >= 366) { a.on = 1; appsDirty = true; char b[48]; snprintf(b, sizeof b, "ปลุก %02d:%02d แล้ว", a.h, a.m); toast(b); scr = SC_ALARM; return; }
  appsDirty = true;
}

// ---- timer
static const int PRESET[4] = {60, 180, 300, 600};
static void drawTimer() {
  rect(4, 11, 360, 426, NAVY, 240);
  panelHeader("จับเวลา", true);
  // mode switch
  rrect(14, 82, 340, 52, 18, 0, 90);
  rrect(tmMode == 0 ? 18 : 186, 86, 164, 44, 14, GOLD);
  textC(F20, "นับถอยหลัง", 100, 94, tmMode == 0 ? RGB(42, 30, 0) : 0xFFFF);
  textC(F20, "จับเวลา", 268, 94, tmMode == 1 ? RGB(42, 30, 0) : 0xFFFF);
  char b[72];
  uint32_t s = tmMode == 0 ? tmLeft : (swAcc + (tmRun ? pt_ms() - tmStart : 0)) / 1000;
  snprintf(b, sizeof b, "%02d:%02d", (int)(s / 60), (int)(s % 60));
  textC(F72, b, 184, 146, 0xFFFF);
  if (tmMode == 0) {
    for (int i = 0; i < 4; i++) {
      int x = 14 + i * 86; bool on = tmTotal == (uint32_t)PRESET[i];
      rrect(x, 246, 80, 52, 16, on ? GOLD : 0xFFFF, on ? 255 : 30);
      snprintf(b, sizeof b, "%dนาที", PRESET[i] / 60); textC(F20, b, x + 40, 258, on ? RGB(42, 30, 0) : 0xFFFF);
    }
  }
  rrect(14, 318, 200, 92, 28, tmRun ? RGB(255, 125, 99) : RGB(143, 224, 168));
  textC(F32, tmRun ? "หยุด" : "เริ่ม", 114, 342, RGB(20, 30, 20));
  rrect(224, 318, 130, 92, 28, 0xFFFF, 40); textC(F26, "รีเซ็ต", 289, 346, 0xFFFF);
}
static void tapTimer(int x, int y) {
  if (y >= 82 && y < 134) { tmMode = x < 184 ? 0 : 1; tmRun = false; swAcc = 0; tmLeft = tmTotal; return; }
  if (tmMode == 0 && y >= 246 && y < 298 && !tmRun) { int i = (x - 14) / 86; if (i >= 0 && i < 4) { tmTotal = tmLeft = PRESET[i]; } return; }
  if (y >= 318 && y < 410) {
    if (x < 214) {
      if (tmRun) { if (tmMode == 0) { tmTotal = tmLeft; } else swAcc += pt_ms() - tmStart; tmRun = false; }
      else { tmStart = pt_ms(); tmRun = true; if (tmMode == 0 && tmLeft == 0) tmLeft = tmTotal; }
      pt_beep(880, 60);
    } else { tmRun = false; swAcc = 0; tmTotal = tmLeft = tmTotal ? tmTotal : 180; if (tmMode == 0) { tmLeft = tmTotal; } }
  }
}

// ---- ring
static void drawRing() {
  rect(4, 11, 360, 426, NAVY, 250);
  int bob = (int)(sinf(frameN * .3f) * 8);
  iconS(*EMOJI[41], 124, 70 + bob, 120);
  textC(F26, ringTitle, 184, 214, 0xFFFF);
  rrect(14, 280, 160, 120, 28, 0xFFFF, 40); textC(F26, "เลื่อน 5 นาที", 94, 326, 0xFFFF);
  rrect(194, 280, 160, 120, 28, PINK); textC(F32, "ปิด", 274, 322, RGB(42, 16, 32));
}
static void tapRing(int x, int y) {
  if (y < 280) return;
  ringing = 0; scr = (ringFrom == SC_RING) ? SC_HOME : ringFrom;
  if (x < 184) {   // snooze: one-shot alarm in 5 minutes using slot overrides is overkill; reuse timer
    tmMode = 0; tmTotal = tmLeft = 300; tmStart = pt_ms(); tmRun = true; toast("อีก 5 นาทีปลุกใหม่");
  }
}

// ---------- kids games (same four as the web version)
enum { GM_COUNT, GM_BALLOON, GM_ODD, GM_ORDER };
static const char *GNAME[4] = {"นับเลข", "ลูกโป่งสี", "ตัวไหนไม่เหมือน", "แตะตามลำดับ"};
static const uint8_t GICON[4] = {3, 44, 45, 57};
static const int GDUR[4] = {60, 45, 50, 60};
struct GState {
  int kind, score, ok, bad, sh, n, lv, next; uint32_t t0; bool over;
  uint8_t em; int16_t pos[10][2]; int8_t ch[3];
  int base, oddE, at;
  struct B { float x, y, v; int c, w, s; bool pop; } bl[8]; int nbl, tc, hits;
  struct O { int16_t x, y; int8_t v; bool pop; int8_t w; } ob[9]; int nob;
};
static GState G;
static const uint8_t COUNT_E[8] = {3, 1, 35, 53, 44, 54, 55, 56};
static const uint8_t ODD_E[8] = {45, 46, 47, 48, 49, 50, 51, 52};
static const char *COLN[6] = {"แดง", "เหลือง", "เขียว", "ฟ้า", "ชมพู", "ม่วง"};
static const uint16_t COLV[6] = {0xE249, 0xFEA8, 0x5E4B, 0x5D5C, 0xFC78, 0x9B5C};
static void gCount() {
  int mx = 4 + G.score / 2; if (mx > 10) mx = 10;
  G.n = 1 + pt_rand(mx); G.em = COUNT_E[pt_rand(8)];
  int slots[10]; for (int i = 0; i < 10; i++) slots[i] = i;
  for (int i = 9; i > 0; i--) { int j = pt_rand(i + 1), t = slots[i]; slots[i] = slots[j]; slots[j] = t; }
  for (int i = 0; i < G.n; i++) { G.pos[i][0] = 30 + (slots[i] % 5) * 45; G.pos[i][1] = 96 + (slots[i] / 5) * 52; }
  G.ch[0] = G.n; int k = 1;
  while (k < 3) { int c = 1 + pt_rand(10); bool dup = false; for (int q = 0; q < k; q++) if (G.ch[q] == c) dup = true; if (!dup && abs(c - G.n) <= 3) G.ch[k++] = c; }
  for (int i = 2; i > 0; i--) { int j = pt_rand(i + 1), t = G.ch[i]; G.ch[i] = G.ch[j]; G.ch[j] = t; }
  G.bad = -1; G.ok = 0;
}
static void gBalloonPick() { int c = pt_rand(6); if (c == G.tc) c = (c + 1) % 6; G.tc = c; }
static void gOdd() { G.n = G.score < 3 ? 2 : G.score < 7 ? 3 : 4; int a = pt_rand(8), b = pt_rand(7); if (b >= a) b++; G.base = ODD_E[a]; G.oddE = ODD_E[b]; G.at = pt_rand(G.n * G.n); G.ok = 0; G.bad = -1; G.sh = 0; }
static void gOrder() {
  int n = G.lv > 9 ? 9 : G.lv; G.nob = 0;
  for (int tries = 0; G.nob < n && tries < 400; tries++) {
    int x = 30 + pt_rand(180), y = 92 + pt_rand(162); bool okp = true;
    for (int i = 0; i < G.nob; i++) { int dx = G.ob[i].x - x, dy = G.ob[i].y - y; if (dx * dx + dy * dy < 54 * 54) okp = false; }
    if (okp) { G.ob[G.nob] = {(int16_t)x, (int16_t)y, (int8_t)(G.nob + 1), false, 0}; G.nob++; }
  }
  G.next = 1; G.ok = 0;
}
static void gStart(int kind) {
  memset(&G, 0, sizeof(G)); G.kind = kind; G.t0 = pt_ms(); G.lv = 3; G.tc = -1;
  if (kind == GM_COUNT) gCount(); else if (kind == GM_BALLOON) gBalloonPick(); else if (kind == GM_ODD) gOdd(); else gOrder();
  scr = SC_GAME;
}
static void okSnd() { pt_beep(1047, 80); pt_beep(1568, 120); }
static void noSnd() { pt_beep(220, 150); }
static void gBg(uint16_t a, uint16_t b, uint16_t band) { rect(4, 11, 360, 426, a); rect(4, DY(32), 360, 45, band); (void)b; }
static void gEnd() {
  G.over = true;
  A.gamesPlayed++; if ((uint32_t)G.score > A.best[G.kind]) A.best[G.kind] = G.score; appsDirty = true;
  if (G.score >= 5) { P.stars++; dirtyFlag = true; }
}
static void drawGame() {
  int left = GDUR[G.kind] - (int)((pt_ms() - G.t0) / 1000); if (left < 0) left = 0;
  if (!G.over && left == 0) gEnd();
  char b[64];
  if (G.kind == GM_COUNT) {
    gBg(RGB(255, 233, 176), 0, RGB(255, 243, 207));
    textC(F26, "มีกี่อัน? นับเลย!", 184, DY(47) - 16, RGB(122, 74, 16));
    for (int i = 0; i < G.n; i++) { int bo = G.ok ? (int)(sinf((frameN + i) * .5f) * 4) : 0; iconS(*EMOJI[G.em], DX(G.pos[i][0]) - 28, DY(G.pos[i][1]) - 28 + bo, 56); }
    for (int i = 0; i < 3; i++) {
      int x = DX(14 + i * 76), y = DY(196);
      uint16_t c = (G.ok && G.ch[i] == G.n) ? RGB(143, 224, 168) : G.bad == i ? RGB(255, 155, 155) : 0xFFFF;
      rrect(x, y, 96, 93, 20, RGB(122, 74, 16)); rrect(x + 3, y + 3, 90, 87, 18, c);
      snprintf(b, sizeof b, "%d", G.ch[i]); textC(F72, b, x + 48, y + 2, RGB(122, 74, 16));
    }
    if (G.ok && --G.ok == 0) gCount();
  } else if (G.kind == GM_BALLOON) {
    gBg(RGB(191, 231, 255), 0, RGB(232, 246, 255));
    snprintf(b, sizeof b, "แตะลูกโป่งสี%s", COLN[G.tc]); textC(F26, b, 170, DY(47) - 16, RGB(29, 79, 122));
    disc(DX(206) + 30, DY(46), 16, RGB(43, 28, 26)); disc(DX(206) + 30, DY(46), 14, COLV[G.tc]);
    if (!G.over && G.nbl < 7 && pt_rand(100) < 6) {
      int c = pt_rand(100) < 45 ? G.tc : pt_rand(6);
      G.bl[G.nbl++] = {(float)(24 + pt_rand(192)), 300.0f, .9f + pt_rand(90) / 100.0f, c, 0, (int)pt_rand(100), false};
    }
    for (int i = 0; i < G.nbl;) {
      auto &o = G.bl[i]; o.y -= o.v;
      if (o.y < -40 || o.pop) { G.bl[i] = G.bl[--G.nbl]; continue; }
      float x = o.x + sinf((frameN + o.s) * .06f) * 6 + (o.w > 0 ? sinf(o.w-- * 1.5f) * 4 : 0);
      int X = DX(x), Y = DY(o.y);
      for (int k = 0; k < 18; k++) px(X + (int)(sinf(k * .35f) * 3), Y + 30 + k * 2, RGB(90, 106, 122));
      for (int j = -32; j <= 32; j++) { int hw = (int)(26 * sqrtf(1 - j * j / 1024.0f)); rect(X - hw, Y + j, hw * 2, 1, COLV[o.c]); }
      disc(X - 9, Y - 12, 6, 0xFFFF, 140);
      i++;
    }
  } else if (G.kind == GM_ODD) {
    gBg(RGB(217, 242, 201), 0, RGB(238, 251, 230));
    textC(F26, "ตัวไหนไม่เหมือนเพื่อน?", 184, DY(47) - 16, RGB(47, 107, 47));
    int cs = 214 / G.n;
    for (int i = 0; i < G.n * G.n; i++) {
      int x = 13 + (i % G.n) * cs, y = 66 + (i / G.n) * cs, sh = (G.bad == i && G.sh > 0) ? (int)(sinf(G.sh * 2) * 3) : 0;
      rrect(DX(x + 3 + sh), DY(y + 3), (cs - 6) * 3 / 2, (cs - 6) * 3 / 2, 14, (G.ok && i == G.at) ? RGB(255, 246, 168) : 0xFFFF);
      iconS(*EMOJI[i == G.at ? G.oddE : G.base], DX(x + 8 + sh), DY(y + 8), (cs - 16) * 3 / 2);
    }
    if (G.sh > 0) G.sh--;
    if (G.ok && --G.ok == 0) gOdd();
  } else {
    gBg(RGB(201, 230, 255), 0, RGB(230, 244, 255));
    snprintf(b, sizeof b, "แตะตามลำดับ · ต่อไปเลข %d", G.next); textC(F26, b, 184, DY(47) - 16, RGB(29, 79, 122));
    for (int i = 0; i < G.nob; i++) {
      auto &o = G.ob[i]; if (o.pop) continue;
      int bob = (int)(sinf((frameN + i * 9) * .08f) * 3), sh = o.w > 0 ? (int)(sinf(o.w-- * 1.6f) * 4) : 0;
      int X = DX(o.x + sh), Y = DY(o.y + bob);
      disc(X, Y, 36, RGB(127, 182, 232)); disc(X, Y, 33, RGB(233, 246, 255)); disc(X - 12, Y - 13, 7, 0xFFFF);
      snprintf(b, sizeof b, "%d", o.v); textC(F32, b, X, Y - 22, RGB(29, 79, 122));
    }
    if (G.ok && --G.ok == 0) { G.lv++; gOrder(); }
  }
  // HUD
  rrect(10, 16, 110, 40, 14, 0, 110); snprintf(b, sizeof b, "⭐ %d", G.score); text(F26, b, 22, 18, 0xFFFF);
  rrect(146, 16, 76, 40, 14, 0, 110); snprintf(b, sizeof b, "%d", left); textC(F26, b, 184, 18, 0xFFFF);
  rrect(298, 14, 58, 48, 16, 0, 110); textC(F32, "×", 327, 14, 0xFFFF);
  if (G.over) {
    rrect(28, 140, 312, 220, 26, NAVY, 245);
    textC(F32, "จบเกม!", 184, 154, 0xFFFF);
    snprintf(b, sizeof b, "ได้ %d คะแนน%s", G.score, G.score >= 5 ? " · +1 ⭐" : ""); textC(F26, b, 184, 200, GOLD);
    rrect(44, 250, 136, 90, 24, PINK); textC(F26, "เล่นอีก", 112, 280, RGB(42, 16, 32));
    rrect(188, 250, 136, 90, 24, 0xFFFF, 40); textC(F26, "เลือกเกม", 256, 280, 0xFFFF);
  }
}
static void tapGame(int x, int y) {
  if (y < 64 && x > 290) { scr = SC_GAMES; return; }
  if (G.over) { if (y >= 250 && y < 340) { if (x < 184) gStart(G.kind); else scr = SC_GAMES; } return; }
  float lx = (x - 4) / 1.5f, ly = (y - 11) / 1.5f;
  if (G.kind == GM_COUNT) {
    if (G.ok) return;
    for (int i = 0; i < 3; i++) { float bx = 14 + i * 76; if (lx > bx && lx < bx + 64 && ly > 196 && ly < 258) { if (G.ch[i] == G.n) { G.score++; G.ok = 22; okSnd(); } else { G.bad = i; noSnd(); } } }
  } else if (G.kind == GM_BALLOON) {
    for (int i = 0; i < G.nbl; i++) {
      auto &o = G.bl[i]; float bx = o.x + sinf((frameN + o.s) * .06f) * 6;
      if (fabsf(lx - bx) < 22 && fabsf(ly - o.y) < 26) {
        if (o.c == G.tc) { o.pop = true; G.score++; okSnd(); if (++G.hits % 5 == 0) gBalloonPick(); } else { o.w = 10; noSnd(); }
        return;
      }
    }
  } else if (G.kind == GM_ODD) {
    if (G.ok) return;
    int cs = 214 / G.n, cx = (int)(lx - 13) / cs, cy = (int)(ly - 66) / cs;
    if (lx < 13 || ly < 66 || cx >= G.n || cy >= G.n) return;
    int i = cy * G.n + cx;
    if (i == G.at) { G.score++; G.ok = 18; okSnd(); } else { G.bad = i; G.sh = 10; noSnd(); }
  } else {
    if (G.ok) return;
    for (int i = 0; i < G.nob; i++) {
      auto &o = G.ob[i]; if (o.pop) continue;
      float dx = lx - o.x, dy = ly - o.y; if (dx * dx + dy * dy > 26 * 26) continue;
      if (o.v == G.next) { o.pop = true; G.next++; G.score++; pt_beep(523 + o.v * 80, 90); if (G.next > G.nob) { G.ok = 16; okSnd(); } } else { o.w = 10; noSnd(); }
      return;
    }
  }
}
static void drawGames() {
  rect(4, 11, 360, 426, NAVY, 240);
  char b[72];
  for (int i = 0; i < 4; i++) {
    int y = LIST_Y0 + i * (ROW_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + ROW_H < 70) continue;
    rrect(14, y, 340, ROW_H, 26, 0xFFFF, 28);
    iconS(*EMOJI[GICON[i]], 28, y + 20, 64);
    text(F26, GNAME[i], 108, y + 18, 0xFFFF);
    snprintf(b, sizeof b, "สูงสุด %d · %d วินาที", (int)A.best[i], GDUR[i]); text(F20, b, 110, y + 58, RGB(174, 183, 245));
  }
  panelHeader("มินิเกม", true);
  scrollBar(listMax(4, ROW_H));
}

// ---------- Round 3: Wi-Fi + same account as the web (todo, schedule, water, time)
static uint32_t netVerSeen = 0;
static uint32_t wtSeqSeen = 0;
static void netApply() {   // called when NV changes
  if (NV.ver == netVerSeen) return;
  netVerSeen = NV.ver;
  if (NV.wtNewSeq != wtSeqSeen) { if (wtSeqSeen && CFG.nWt) { char b[80]; snprintf(b, sizeof b, "%s ส่งเสียงมา", NV.wtNewName); toast(b); pt_beep(784, 90); pt_beep(1175, 140); wantWake = true; } wtSeqSeen = NV.wtNewSeq; }
  if (NV.acct == 1 && NV.waterCup > 0) {
    A.goal = (NV.waterGoal + NV.waterCup - 1) / NV.waterCup; if (A.goal < 1) A.goal = 8;
    A.water = NV.waterToday / NV.waterCup;
  }
}
// reminders for events / timed todos (10 minutes before, and on time)
static uint32_t firedKeys[32]; static int nFired = 0;
static uint32_t hashS(const char *s, uint32_t salt) { uint32_t h = 2166136261u ^ salt; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static bool fireOnce(uint32_t k) { for (int i = 0; i < nFired; i++) if (firedKeys[i] == k) return false; firedKeys[nFired++ % 32] = k; if (nFired > 32) nFired = 32; return true; }
static void remindersCheck() {
  if (NV.acct != 1) return;
  char td[12]; todayStr(td);
  uint32_t ls = localSec(); int now = (ls / 60) % 1440;
  int lead = LEAD_M[CFG.calLead < 6 ? CFG.calLead : 2];
  for (int i = 0; i < NV.nev + NV.ncal && CFG.nRem; i++) {
    bool cal = i >= NV.nev; const char *d = cal ? NV.cal[i - NV.nev].d : NV.ev[i].d, *tm = cal ? NV.cal[i - NV.nev].tm : NV.ev[i].tm, *tt = cal ? NV.cal[i - NV.nev].t : NV.ev[i].t;
    if (strcmp(d, td)) continue;
    char key[140]; snprintf(key, sizeof key, "%s|%s|%s", d, tm, tt);
    if (!tm[0]) {   // all-day: once in the morning
      if (now >= 7 * 60 && now < 7 * 60 + 5 && fireOnce(hashS(key, 5))) { char b[120]; snprintf(b, sizeof b, "วันนี้: %s", tt); toast(b); pt_beep(988, 120); wantWake = true; }
      continue;
    }
    int t = atoi(tm) * 60 + atoi(tm + 3);
    if (lead && now >= t - lead && now < t && fireOnce(hashS(key, 1))) { char b[120]; snprintf(b, sizeof b, "อีก %d นาที: %s", t - now, tt); toast(b); pt_beep(988, 120); pt_beep(1319, 160); wantWake = true; }
    if (now >= t && now < t + 3 && fireOnce(hashS(key, 2))) {
      char b[120]; snprintf(b, sizeof b, "%s %s", tm, tt);
      if (CFG.calRing) startRing(b); else { toast(b); pt_beep(1319, 160); wantWake = true; }
    }
  }
  for (int i = 0; i < NV.ntodo && CFG.nTask; i++) {
    NetTodo &t = NV.todo[i]; if (t.done || strcmp(t.due, td) || !t.tm[0]) continue;
    int tt = atoi(t.tm) * 60 + atoi(t.tm + 3);
    if (now >= tt && now < tt + 3 && fireOnce(hashS(t.id, 3))) { char b[96]; snprintf(b, sizeof b, "ถึงเวลา: %s", t.t); startRing(b); }
  }
}

// ---- schedule screen
static float schedMax() { return listMax(NV.nev, ROW_H); }
static void drawSched() {
  rect(4, 11, 360, 426, NAVY, 240);
  char td[12], tm2[12], b[96]; todayStr(td); dayStr(localDay() + 1, tm2);
  if (NV.acct != 1) { textC(F26, "ยังไม่ได้เชื่อมบัญชี", 184, 160, 0xFFFF); textC(F20, "ไปที่ ตั้งค่า เพื่อต่อ Wi-Fi", 184, 204, RGB(174, 183, 245)); textC(F20, "และเข้าบัญชีเดียวกับในมือถือ", 184, 236, RGB(174, 183, 245)); }
  else if (!NV.nev) { iconS(*EMOJI[58], 144, 130, 80); textC(F26, "ไม่มีนัดเร็ว ๆ นี้", 184, 230, 0xFFFF); }
  for (int i = 0; i < NV.nev; i++) {
    int y = LIST_Y0 + i * (ROW_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + ROW_H < 70) continue;
    NetEv &e = NV.ev[i]; bool today = !strcmp(e.d, td);
    rrect(14, y, 340, ROW_H, 26, today ? RGB(255, 209, 102) : 0xFFFF, today ? 255 : 28);
    uint16_t fg = today ? RGB(42, 30, 0) : 0xFFFF;
    const char *dl = today ? "วันนี้" : !strcmp(e.d, tm2) ? "พรุ่งนี้" : e.d + 5;
    snprintf(b, sizeof b, "%s %s", dl, e.tm[0] ? e.tm : "ทั้งวัน"); text(F20, b, 30, y + 12, today ? RGB(90, 60, 0) : RGB(174, 183, 245));
    text(F26, e.t, 30, y + 50, fg);
  }
  panelHeader("ตารางนัด", true);
  scrollBar(schedMax());
}

// ---- settings / setup
static bool showDiag = false;
uint8_t cloudHaveDbg = 0; uint64_t cloudTsDbg = 0;
static void drawDiag() {
  rect(4, 11, 360, 426, NAVY, 250);
  panelHeader("ตรวจระบบ", true);
  static const char *RR[] = {"?", "เปิดเครื่อง", "ภายนอก", "สั่งรีสตาร์ท", "แครช(panic)", "watchdog", "watchdog", "watchdog", "หลับลึก", "ไฟตก", "SDIO", "USB", "JTAG"};
  char b[96]; int y = 80, L = 30;
  auto ln = [&](const char *s, uint16_t c) { text(F20, s, 22, y, c); y += L; };
  snprintf(b, sizeof b, "เฟิร์มแวร์ %s  บูตครั้งที่ %u", FW_VER, (unsigned)NV.dBootN); ln(b, PINK);
  snprintf(b, sizeof b, "รีบูตเพราะ: %s", RR[NV.dReason < 13 ? NV.dReason : 0]); ln(b, NV.dReason == 4 || (NV.dReason >= 5 && NV.dReason <= 7) ? RGB(255, 125, 99) : 0xFFFF);
  snprintf(b, sizeof b, "ค้างที่: %s", NV.dPrev[0] ? NV.dPrev : "-"); ln(b, RGB(174, 183, 245));
  snprintf(b, sizeof b, "Wi-Fi: %s", NV.wifi == 2 ? "ต่อแล้ว" : NV.wifi == 1 ? "กำลังต่อ" : NV.wifi == 3 ? "ต่อไม่ได้" : "ไม่ได้ตั้ง"); ln(b, 0xFFFF);
  snprintf(b, sizeof b, "  %s  %d dBm", NV.dIp[0] ? NV.dIp : "-", NV.dRssi); ln(b, RGB(174, 183, 245));
  snprintf(b, sizeof b, "บัญชี: %s (%s)", NV.user[0] ? NV.user : "-", NV.acct == 1 ? "ok" : NV.acct == 2 ? "ผิด" : "ไม่มี"); ln(b, 0xFFFF);
  snprintf(b, sizeof b, "เรียกล่าสุด: %s = %d", NV.dFn[0] ? NV.dFn : "-", NV.dCode); ln(b, NV.dCode == 200 ? RGB(143, 224, 168) : RGB(255, 209, 102));
  snprintf(b, sizeof b, "สำเร็จ %u  พลาด %u", NV.dOk, NV.dFail); ln(b, RGB(174, 183, 245));
  snprintf(b, sizeof b, "ซิงก์: %s", NV.dSync[0] ? NV.dSync : "-"); ln(b, 0xFFFF);
  snprintf(b, sizeof b, "สัตว์จากบัญชี: %s", cloudHaveDbg ? (cloudTsDbg ? "โหลดแล้ว" : "ได้แล้ว(ว่าง)") : "ยังไม่ได้"); ln(b, cloudHaveDbg ? RGB(143, 224, 168) : RGB(255, 209, 102));
  snprintf(b, sizeof b, "RAM %uk ต่ำสุด %uk stk %u", (unsigned)(NV.dHeap / 1024), (unsigned)(NV.dHeapMin / 1024), (unsigned)NV.dStackMin); ln(b, RGB(174, 183, 245));
  textC(F16, "แตะเพื่อกลับ", 184, 412, RGB(174, 183, 245));
}
static void drawSettings() {
  if (showDiag) { drawDiag(); return; }
  rect(4, 11, 360, 426, NAVY, 240);
  panelHeader("ตั้งค่า", true);
  char b[96]; int y = 86;
  const char *ws = NV.wifi == 2 ? "เชื่อมต่อแล้ว" : NV.wifi == 1 ? "กำลังเชื่อมต่อ…" : NV.wifi == 3 ? "เชื่อมต่อไม่ได้" : "ยังไม่ได้ตั้งค่า";
  rrect(14, y, 340, 92, 22, 0xFFFF, 26);
  text(F20, "Wi-Fi", 30, y + 8, RGB(174, 183, 245));
  snprintf(b, sizeof b, "%s %s", NV.ssid[0] ? NV.ssid : "", ws); text(F26, b, 30, y + 42, NV.wifi == 2 ? RGB(143, 224, 168) : 0xFFFF);
  textR(F16, "v" FW_VER " · แตะดูรายละเอียด", 340, y + 12, RGB(174, 183, 245));
  y += 102;
  rrect(14, y, 340, 92, 22, 0xFFFF, 26);
  text(F20, "บัญชี Pocket Tuna", 30, y + 8, RGB(174, 183, 245));
  if (NV.acct == 1) {
    snprintf(b, sizeof b, "%s", NV.user); text(F26, b, 30, y + 42, RGB(143, 224, 168));
    if (NV.syncAt) { uint32_t ago = (pt_now() - NV.syncAt) / 60; snprintf(b, sizeof b, NV.syncing ? "กำลังซิงก์…" : "ซิงก์ %u นาทีก่อน", (unsigned)ago); textR(F16, b, 340, y + 12, RGB(174, 183, 245)); }
  } else text(F26, NV.acct == 2 ? "เข้าสู่ระบบไม่สำเร็จ" : "ยังไม่ได้เข้าสู่ระบบ", 30, y + 42, 0xFFFF);
  y += 104;
  rrect(14, y, 340, 64, 22, PINK); textC(F26, "ตั้งค่า Wi-Fi และบัญชี", 184, y + 14, RGB(42, 16, 32));
  y += 74;
  rrect(14, y, 166, 60, 20, 0xFFFF, 40); textC(F20, "ซิงก์ตอนนี้", 97, y + 16, 0xFFFF);
  rrect(188, y, 166, 60, 20, RGB(255, 125, 99), 60); textC(F20, "ออกจากบัญชี", 271, y + 16, RGB(255, 180, 164));
}
static void tapSettings(int x, int y) {
  if (showDiag) { if (y > 80) showDiag = false; return; }
  if (y >= 86 && y < 178) { showDiag = true; return; }
  if (y >= 292 && y < 356) { pt_netCmd(NC_PORTAL, 0); scr = SC_PORTAL; return; }
  if (y >= 366 && y < 426) {
    if (x < 184) { pt_netCmd(NC_SYNC, 0); toast("กำลังซิงก์…"); }
    else if (NV.acct == 1) { pt_netCmd(NC_LOGOUT, 0); toast("ออกจากบัญชีแล้ว"); }
  }
}
static void drawPortal() {
  rect(4, 11, 360, 426, NAVY, 245);
  panelHeader("ตั้งค่า Wi-Fi", true);
  int y = 86;
  text(F20, "1. เปิด Wi-Fi ในมือถือ แล้วเลือก", 20, y, 0xFFFF); y += 34;
  rrect(20, y, 328, 52, 16, GOLD); textC(F26, NV.apName[0] ? NV.apName : "…", 184, y + 8, RGB(42, 30, 0)); y += 64;
  text(F20, "2. หน้าตั้งค่าจะเด้งขึ้นมาเอง", 20, y, 0xFFFF); y += 30;
  text(F20, "   ถ้าไม่ขึ้น เปิดเว็บ 192.168.4.1", 20, y, RGB(174, 183, 245)); y += 36;
  text(F20, "3. เลือก Wi-Fi บ้าน ใส่รหัส", 20, y, 0xFFFF); y += 30;
  text(F20, "   และชื่อผู้ใช้ + PIN 8 หลัก", 20, y, 0xFFFF); y += 40;
  if (NV.portalMsg[0]) { rrect(14, y, 340, 60, 18, 0xFFFF, 30); textC(F20, NV.portalMsg, 184, y + 16, NV.acct == 1 ? RGB(143, 224, 168) : 0xFFFF); }
}

// ---------- Round 4: friends + walkie-talkie (same server data as the web)
void pt_rec(bool on);
extern volatile bool audioKeep;          // start/stop microphone recording (device)
int pt_recLevel();             // 0..100 mic level while recording
uint32_t pt_recMs();           // recorded length in ms
static const char *STKEY[13] = {"happy", "hungry", "sleep", "sick", "sad", "dirty", "tired", "angry", "sulk", "sorrow", "cry", "coax", "dead"};
static int stFromKey(const char *k) { for (int i = 0; i < 13; i++) if (!strcmp(k, STKEY[i])) return i; return 0; }
static void composeAny(int si, int st, const char *ws, const char *wa, const char *wh) {
  memset(compM, 0, sizeof(compM));
  rdraw(*RBASE[si][st]);
  const char *w3[3] = {ws, wa, wh};
  for (int k = 0; k < 3; k++) { int wi = wearIdx(w3[k]); if (wi >= 0) rdraw(*RWEAR[si][wi]); }
}

// ---- friends
static void drawFriends() {
  rect(4, 11, 360, 426, NAVY, 240);
  char b[96];
  if (NV.acct != 1) { textC(F26, "ต้องเข้าบัญชีก่อน", 184, 170, 0xFFFF); textC(F20, "หน้าหลัก → ตั้งค่า", 184, 212, RGB(174, 183, 245)); }
  else if (!NV.nfr) textC(F26, NV.socBusy ? "กำลังโหลด…" : "ยังไม่มีเพื่อน", 184, 190, 0xFFFF);
  for (int i = 0; i < NV.nfr; i++) {
    int y = LIST_Y0 + i * (ROW_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + ROW_H < 70) continue;
    Friend &f = NV.fr[i]; bool me = !strcmp(f.k, NV.user);
    rrect(14, y, 340, ROW_H, 26, me ? RGB(255, 159, 189) : 0xFFFF, me ? 60 : 28);
    int si = spIdx(f.sp);
    if (si == 6) sprite(BEAR_S, SPR_W, SPR_H, 20, y + 18, false);
    else { composeAny(si, f.dead ? 12 : stFromKey(f.mood), f.s, f.a, f.h); drawComposite(60, y + ROW_H - 4, 86, 100, false, 0, f.dead ? 120 : 0); }
    snprintf(b, sizeof b, "%s", f.n[0] ? f.n : "-"); text(F26, b, 112, y + 10, 0xFFFF);
    snprintf(b, sizeof b, "ของ %s", f.u); text(F16, b, 114, y + 48, RGB(174, 183, 245));
    snprintf(b, sizeof b, "%s", f.dead ? STMSG[12] : STMSG[stFromKey(f.mood)]); text(F16, b, 114, y + 72, RGB(255, 209, 102));
    // like button
    rrect(276, y + 22, 66, 60, 18, f.liked ? RGB(255, 107, 154) : 0xFFFF, f.liked ? 255 : 40);
    static const char *H[6] = {".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
    for (int j = 0; j < 6; j++) for (int k = 0; k < 7; k++) if (H[j][k] == 'X') rect(288 + k * 3, y + 32 + j * 3, 3, 3, f.liked ? 0xFFFF : RGB(255, 107, 154));
    snprintf(b, sizeof b, "%d", f.likes); text(F16, b, 314, y + 30, f.liked ? 0xFFFF : RGB(255, 159, 189));
  }
  panelHeader("เพื่อน", true);
  scrollBar(listMax(NV.nfr, ROW_H));
}
static void tapFriends(int x, int y) {
  int r = rowAt(y);
  if (r < 0 || r >= NV.nfr) return;
  Friend &f = NV.fr[r];
  if (x > 270 && !strcmp(f.k, NV.user)) { toast("กดถูกใจตัวเองไม่ได้นะ"); return; }
  if (x > 270 && !f.liked) { f.liked = 1; f.likes++; pt_netCmd(NC_LIKE, f.k); pt_beep(1047, 60); pt_beep(1568, 90); toast("ส่งหัวใจแล้ว!"); }
}

// ---- walkie-talkie
static char wtWith[17], wtWithName[40];
static bool recHeld = false;
static void drawWalkie() {
  rect(4, 11, 360, 426, NAVY, 240);
  char b[80];
  if (NV.acct != 1) { textC(F26, "ต้องเข้าบัญชีก่อน", 184, 170, 0xFFFF); textC(F20, "หน้าหลัก → ตั้งค่า", 184, 212, RGB(174, 183, 245)); }
  else if (!NV.ncon) { textC(F26, NV.socBusy ? "กำลังโหลด…" : "ยังไม่มีรายชื่อ", 184, 160, 0xFFFF); textC(F20, "เพิ่มรายชื่อในแอปวอบนมือถือ", 184, 204, RGB(174, 183, 245)); }
  for (int i = 0; i < NV.ncon; i++) {
    int y = LIST_Y0 + i * (ROW_H + ROW_GAP) - (int)listScroll;
    if (y > 437 || y + ROW_H < 70) continue;
    Contact &c = NV.con[i]; bool ok = c.st == 'a';
    rrect(14, y, 340, ROW_H, 26, 0xFFFF, ok ? 30 : 14);
    int si = spIdx(c.sp);
    if (si == 6) sprite(BEAR_S, SPR_W, SPR_H, 20, y + 18, false); else { composeAny(si, 0, "", "", ""); drawComposite(60, y + ROW_H - 4, 86, 100, false, 0, ok ? 0 : 120); }
    text(F26, c.name, 112, y + 18, ok ? 0xFFFF : RGB(143, 152, 214));
    text(F16, ok ? "แตะเพื่อคุย" : c.st == 'b' ? "รออีกฝั่งตอบรับ" : "รอตอบรับในมือถือ", 114, y + 60, RGB(174, 183, 245));
    if (c.unread) { snprintf(b, sizeof b, "%d", c.unread); disc(318, y + ROW_H / 2, 22, RGB(255, 93, 122)); textC(F26, b, 318, y + ROW_H / 2 - 18, 0xFFFF); }
  }
  panelHeader("วอ", true);
  scrollBar(listMax(NV.ncon, ROW_H));
}
static void tapWalkie(int y) {
  int r = rowAt(y);
  if (r < 0 || r >= NV.ncon) return;
  Contact &c = NV.con[r];
  if (c.st != 'a') { toast("ยังไม่ได้เป็นรายชื่อกันทั้งสองฝั่ง"); return; }
  strcpy(wtWith, c.u); strncpy(wtWithName, c.name, sizeof(wtWithName) - 1);
  c.unread = 0; NV.nth = 0; pt_netCmd(NC_WT_THREAD, c.u);
  scr = SC_WTCHAT; listScroll = 0;
}
#define REC_Y 340
static void drawWtChat() {
  rect(4, 11, 360, 426, NAVY, 240);
  char b[120];
  // messages: newest at the bottom, above the talk button
  int n = NV.nth, y = REC_Y - 14;
  for (int i = n - 1; i >= 0 && y > 80; i--) {
    WtMsg &m = NV.th[i];
    int w = 150, x = m.me ? 354 - w : 14; y -= 58;
    bool playing = NV.playId == m.id;
    rrect(x, y, w, 50, 18, m.me ? RGB(124, 224, 195) : 0xFFFF, playing ? 255 : (m.me ? 90 : 40));
    // play triangle
    for (int r = 0; r <= 18; r++) { int len = (r <= 9 ? r : 18 - r) * 14 / 10 + 1; rect(x + 16, y + 16 + r, len, 1, playing ? RGB(20, 40, 40) : 0xFFFF); }
    snprintf(b, sizeof b, "%.0f วิ%s", m.secs, (!m.me && !m.heard) ? " ใหม่!" : ""); text(F20, b, x + 44, y + 10, playing ? RGB(20, 40, 40) : 0xFFFF);
  }
  if (!n) textC(F20, NV.socBusy ? "กำลังโหลด…" : "ยังไม่มีข้อความ", 184, 190, RGB(174, 183, 245));
  // talk button
  int lv = recHeld ? pt_recLevel() : 0;
  if (recHeld) for (int r = 0; r < 3; r++) rrect(14 - lv / 10 - r * 3, REC_Y - lv / 10 - r * 3, 340 + lv / 5 + r * 6, 90 + lv / 5 + r * 6, 32, RGB(255, 93, 122), 40);
  rrect(14, REC_Y, 340, 90, 32, recHeld ? RGB(255, 93, 122) : NV.wtSending ? RGB(90, 90, 120) : RGB(124, 224, 195));
  if (recHeld) { snprintf(b, sizeof b, "พูดอยู่ %u วิ · ปล่อยเพื่อส่ง", (unsigned)(pt_recMs() / 1000)); textC(F20, b, 184, REC_Y + 30, 0xFFFF); }
  else textC(F26, NV.wtSending ? "กำลังส่ง…" : "กดค้างแล้วพูด", 184, REC_Y + 26, RGB(20, 40, 40));
  rect(4, 11, 360, 66, NAVY, 255);
  rrect(12, 18, 110, 52, 16, 0xFFFF, 30); text(F26, "‹ กลับ", 26, 22, 0xFFFF);
  textC(F32, wtWithName, 240, 20, PINK);
}
static void tapWtChat(int x, int y) {
  int n = NV.nth, yy = REC_Y - 14;
  for (int i = n - 1; i >= 0 && yy > 80; i--) {
    WtMsg &m = NV.th[i]; int w = 150, bx = m.me ? 354 - w : 14; yy -= 58;
    if (x >= bx && x < bx + w && y >= yy && y < yy + 50) { char a[16]; snprintf(a, sizeof a, "%ld", (long)m.id); m.heard = 1; pt_netCmd(NC_WT_PLAY, a); return; }
  }
}

static void go(int s);
// ---- new pet: pick the kind of animal, then a name (same choices as the web)
static uint8_t hSp = 0, hStep = 0; static char hName[40] = "", hCause[64] = ""; static uint32_t hNameSeq = 0; static bool hFromInfo = false;
static void openHatch(const char *cause, bool fromInfo) {
  strlcpy(hCause, cause, sizeof hCause); hFromInfo = fromInfo; hSp = spIdx(P.species); hStep = 0;
  strlcpy(hName, NAMES[pt_rand(12)], sizeof hName); hNameSeq = NV.vNameSeq; go(SC_HATCH);
}
#define HB_Y 300   // name step: buttons row
static void hatchPet(int cx, int bottom, int size) { memset(compM, 0, sizeof(compM)); rdraw(*RBASE[hSp][0]); drawComposite(cx, bottom, size, 100, false, 0, 0); }
static void drawHatch() {
  if (NV.vNameSeq != hNameSeq) { hNameSeq = NV.vNameSeq; if (NV.vName[0]) strlcpy(hName, NV.vName, sizeof hName); }
  rect(4, 11, 360, 426, RGB(10, 12, 34));
  rect(4, 11, 360, 66, NAVY, 255);
  rrect(12, 18, 110, 52, 16, 0xFFFF, 30); text(F26, hStep ? "‹ กลับ" : "‹ ยกเลิก", 22, 22, 0xFFFF);
  text(F32, hStep ? "ตั้งชื่อ" : "เลือกตัวใหม่", 134, 20, PINK);
  if (hStep == 0) {
    rrect(72, 88, 224, 214, 30, 0xFFFF, 16);
    hatchPet(184, 292, 200);
    rrect(10, 140, 56, 110, 18, 0xFFFF, 34); textC(F32, "<", 38, 172, 0xFFFF);
    rrect(302, 140, 56, 110, 18, 0xFFFF, 34); textC(F32, ">", 330, 172, 0xFFFF);
    textC(F32, SPTH[hSp], 184, 306, 0xFFFF);
    for (int i = 0; i < 10; i++) rrect(184 - 5 * 16 + i * 16 + 4, 354, 8, 8, 4, i == hSp ? PINK : 0xFFFF, i == hSp ? 255 : 70);
    char b[48]; snprintf(b, sizeof b, "เลือก%s", SPTH[hSp]);
    rrect(24, 372, 320, 58, 20, PINK); textC(F26, b, 184, 381, RGB(42, 16, 32));
  } else {
    hatchPet(184, 188, 104);
    rrect(24, 198, 320, 90, 22, 0xFFFF, 26);
    textC(F20, "ชื่อ", 184, 204, RGB(174, 183, 245));
    char nm[40]; strlcpy(nm, hName, sizeof nm);
    while (textW(F32, nm) > 300) { int L = strlen(nm); do L--; while (L > 0 && ((uint8_t)nm[L] & 0xC0) == 0x80); nm[L] = 0; }
    textC(F32, nm, 184, 234, 0xFFFF);
    rrect(24, HB_Y, 152, 62, 20, 0xFFFF, 34); textC(F26, "สุ่มชื่อ", 100, HB_Y + 13, 0xFFFF);
    bool canVoice = NV.acct == 1;
    uint16_t vc = recHeld ? RGB(255, 93, 122) : NV.vBusy ? RGB(90, 90, 120) : RGB(124, 224, 195);
    rrect(192, HB_Y, 152, 62, 20, canVoice ? vc : RGB(60, 64, 90));
    textC(F20, !canVoice ? "พูดชื่อ (ต้องมีบัญชี)" : recHeld ? "พูดเลย…ปล่อย" : NV.vBusy ? "กำลังฟัง…" : "กดค้าง พูดชื่อ", 268, HB_Y + 18, canVoice ? RGB(20, 30, 40) : RGB(150, 156, 190));
    rrect(24, 372, 320, 58, 20, PINK); textC(F26, "ฟักไข่เลย!", 184, 381, RGB(42, 16, 32));
  }
}
static void tapHatch(int x, int y) {
  if (y < 74 && x < 130) { if (hStep) hStep = 0; else go(hFromInfo ? SC_INFO : SC_PET); return; }
  if (hStep == 0) {
    if (y >= 130 && y < 262 && x < 72) { hSp = (hSp + 9) % 10; return; }
    if ((y >= 130 && y < 262 && x > 296) || (y >= 88 && y < 302 && x >= 72 && x <= 296)) { hSp = (hSp + 1) % 10; return; }
    if (y >= 366) hStep = 1;
    return;
  }
  if (y >= HB_Y && y < HB_Y + 62 && x < 184) { int k; do k = pt_rand(12); while (!strcmp(NAMES[k], hName)); strlcpy(hName, NAMES[k], sizeof hName); return; }
  if (y >= 366) {
    startNewPet(hCause, SPN[hSp], hName); placePet(); dirtyFlag = true; pt_save(&P, sizeof(P));
    char b[96]; snprintf(b, sizeof b, "ฟักไข่แล้ว! สวัสดี %s", P.name); toast(b); pt_beep(1047, 80); pt_beep(1319, 120);
    go(SC_PET);
  }
}

static int widIdx(const char *id) { for (int i = 0; i < NWID; i++) if (!strcmp(WID[i], id)) return i; return -1; }
static bool spendCoins(int n) {
  if (coinBal < 0) { toast("เข้าบัญชีก่อน ถึงจะใช้เหรียญได้"); return false; }
  if (coinBal < n) { char b[64]; snprintf(b, sizeof b, "เหรียญไม่พอ ขาดอีก %d", (int)(n - coinBal)); toast(b); return false; }
  coinBal -= n; coinDirty = true; dirtyFlag = true; return true;
}
static void coinHeader(const char *title) {
  rect(4, 11, 360, 66, NAVY, 255);
  rrect(12, 18, 110, 52, 16, 0xFFFF, 30); text(F26, "‹ กลับ", 22, 22, 0xFFFF);
  text(F32, title, 134, 20, PINK);
  coinPill(354, 21);
}
struct ShopIt { const char *n, *d; uint8_t emo; uint8_t price; };
static const ShopIt SHOP[5] = {{"เค้กสตรอว์เบอร์รี", "อิ่ม +30 สุข +20", 8, 15}, {"ซูชิปลาทูน่า", "อิ่ม +50", 7, 20}, {"นมชมพูพลังงาน", "พลัง +40", 2, 15},
                               {"สบู่ฟองนุ่ม", "สะอาด 100 สุข +10", 23, 10}, {"ยาวิเศษ", "หายป่วยทันที", 24, 30}};
static int shopArm = -1; static uint32_t shopArmAt = 0;
#define SH_Y0 88
#define SH_H 96
static void drawShop() {
  rect(4, 11, 360, 426, PANEL_BG);
  if (shopArm >= 0 && pt_ms() - shopArmAt > 3000) shopArm = -1;
  for (int i = 0; i < 5; i++) {
    int y = SH_Y0 + i * (SH_H + 10) - (int)listScroll; if (y > 437 || y + SH_H < 70) continue;
    const ShopIt &it = SHOP[i]; bool arm = shopArm == i, shortC = coinBal >= 0 && coinBal < it.price;
    rrect(14, y, 340, SH_H, 24, arm ? PINK : 0xFFFF, arm ? 56 : 28);
    if (arm) rrectLine(14, y, 340, SH_H, 24, 3, PINK);
    iconS(*EMOJI[it.emo], 24, y + 18, 60);
    text(F26, it.n, 96, y + 10, 0xFFFF);
    text(F20, arm ? "แตะอีกครั้ง" : it.d, 98, y + 54, arm ? RGB(255, 210, 224) : RGB(174, 183, 245));
    char b[24]; uint16_t bg, fg; uint8_t ba;
    if (arm) { strcpy(b, "ซื้อเลย"); bg = PINK; fg = RGB(42, 16, 32); ba = 255; }
    else if (shortC) { snprintf(b, sizeof b, "ขาด %d", (int)(it.price - coinBal)); bg = 0xFFFF; fg = RGB(138, 144, 184); ba = 26; }
    else { snprintf(b, sizeof b, "%d", it.price); bg = RGB(255, 209, 102); fg = RGB(255, 209, 102); ba = 46; }
    int tw = textW(F26, b), cw = tw + (arm || shortC ? 24 : 50), cx = 342 - cw;
    rrect(cx, y + 48, cw, 40, 14, bg, ba);
    if (!arm && !shortC) { rrect(cx + 10, y + 56, 24, 24, 12, RGB(255, 209, 102)); rrect(cx + 15, y + 61, 14, 14, 7, RGB(230, 170, 40)); text(F26, b, cx + 40, y + 49, fg); }
    else text(F26, b, cx + 12, y + 49, fg);
  }
  coinHeader("ร้านค้า");
  scrollBar(listMax(5, SH_H));
}
static void tapShop(int x, int y) {
  (void)x; if (y < SH_Y0) return;
  int r = (y - SH_Y0 + (int)listScroll); if (r % (SH_H + 10) >= SH_H) return; r /= SH_H + 10; if (r < 0 || r >= 5) return;
  const ShopIt &it = SHOP[r];
  if (P.dead) { toast("ยังไม่มีสัตว์ให้ใช้ของ"); return; }
  if (coinBal < 0) { toast("เข้าบัญชีก่อน ถึงจะใช้เหรียญได้"); return; }
  if (coinBal < it.price) { char b[64]; snprintf(b, sizeof b, "เหรียญไม่พอ ขาดอีก %d", (int)(it.price - coinBal)); toast(b); shopArm = -1; return; }
  if (shopArm != r || pt_ms() - shopArmAt > 3000) { shopArm = r; shopArmAt = pt_ms(); pt_beep(990, 30); return; }
  shopArm = -1; if (!spendCoins(it.price)) return;
  switch (r) {
    case 0: P.food = clampf(P.food + 30); P.fun = clampf(P.fun + 20); break;
    case 1: P.food = clampf(P.food + 50); break;
    case 2: P.energy = clampf(P.energy + 40); break;
    case 3: P.clean = 100; P.fun = clampf(P.fun + 10); break;
    case 4: P.sick = 0; P.sickH = 0; break;
  }
  if (r <= 1) { P.cntFeed++; eatT = 60; fxEmo = it.emo; } else if (r == 3) { P.cntBath++; bathT = 90; } else if (r == 4) P.cntMed++;
  P.sleeping = 0; addFloat(petX + 22, petY - 60, 1, it.emo); pt_beep(1175, 80);
  pt_save(&P, sizeof(P));
  char b[96]; snprintf(b, sizeof b, "ให้%sแล้ว · %s", it.n, it.d); toast(b);
  go(SC_PET);
}
// wardrobe (same catalogue as the web: 3 per stage + extras, the first of each stage is free)
struct WItem { const char *id, *n; };
static const WItem WH[5][3] = {{{"hb1", "หมวกปอมปอม"}, {"hb2", "หมวกบอนเน็ต"}, {"hb3", "หมวกเป็ด"}}, {{"hc1", "หมวกแก๊ป"}, {"hc2", "หมวกใบพัด"}, {"hc3", "หมวกฟาง"}},
  {{"ht1", "ผ้าคาดหัว"}, {"ht2", "หมวกบีนนี่"}, {"ht3", "หูฟัง"}}, {{"ha1", "หมวกทรงสูง"}, {"ha2", "หมวกเชฟ"}, {"ha3", "หมวกคาวบอย"}}, {{"he1", "หมวกแก๊ปคุณปู่"}, {"he2", "หมวกปีกกว้าง"}, {"he3", "หมวกไหมพรม"}}};
static const WItem WS_[5][3] = {{{"sb1", "ชุดหมีเหลือง"}, {"sb2", "เสื้อลายจุด"}, {"sb3", "เสื้อลายทางฟ้า"}}, {{"sc1", "เสื้อยืดลายทาง"}, {"sc2", "เอี๊ยมยีนส์"}, {"sc3", "เสื้อกะลาสี"}},
  {{"st1", "ฮู้ดดี้"}, {"st2", "เสื้อบาส"}, {"st3", "แจ็กเก็ตยีนส์"}}, {{"sa1", "เชิ้ตขาว"}, {"sa2", "สูท"}, {"sa3", "เสื้อฮาวาย"}}, {{"se1", "คาร์ดิแกน"}, {"se2", "เสื้อกั๊กไหมพรม"}, {"se3", "ชุดนอนลายทาง"}}};
static const WItem WA[5][3] = {{{"ab1", "ผ้ากันเปื้อน"}, {"ab2", "จุกนม"}, {"ab3", "กระดิ่ง"}}, {{"ac1", "โบว์ติดหัว"}, {"ac2", "ผ้าพันคอ"}, {"ac3", "เหรียญรางวัล"}},
  {{"at1", "แว่นกันแดด"}, {"at2", "สร้อยทอง"}, {"at3", "ผ้าบันดานา"}}, {{"aa1", "หูกระต่าย"}, {"aa2", "เน็กไท"}, {"aa3", "หนวด"}}, {{"ae1", "แว่นตา"}, {"ae2", "ผ้าพันคอไหมพรม"}, {"ae3", "สร้อยมุก"}}};
static const WItem WXH[5] = {{"hx4", "มงกุฎ"}, {"hx5", "หูกระต่าย"}, {"hx6", "ฮู้ดไดโนเสาร์"}, {"hx7", "หมวกซานต้า"}, {"hx8", "หมวกพ่อมด"}};
static const WItem WXS[6] = {{"sx4", "ชุดซูเปอร์ฮีโร่"}, {"sx5", "ชุดไดโนเสาร์"}, {"sx6", "ชุดนักบินอวกาศ"}, {"sx7", "ชุดเจ้าหญิง"}, {"sx8", "ชุดนอนลายดาว"}, {"sx9", "เสื้อฟุตบอล"}};
static const WItem WXA[6] = {{"ax4", "ปีกนางฟ้า"}, {"ax5", "แว่นหัวใจ"}, {"ax6", "ผ้าพันคอลายทาง"}, {"ax7", "สร้อยดอกไม้"}, {"ax8", "ไม้กายสิทธิ์"}, {"ax9", "ผ้าปิดตาโจรสลัด"}};
static uint8_t wCat = 0;   // 0 หมวก (slot h=2), 1 เสื้อ (s=0), 2 ของตกแต่ง (a=1)
static const uint8_t WSLOT[3] = {2, 0, 1};
static int wearCount() { return 3 + (wCat == 0 ? 5 : 6); }
static const WItem &wearItem(int k) {   // k: 0..count-1 within the current stage + category
  int sg = P.stage > 4 ? 4 : P.stage;
  if (k < 3) return wCat == 0 ? WH[sg][k] : wCat == 1 ? WS_[sg][k] : WA[sg][k];
  return wCat == 0 ? WXH[k - 3] : wCat == 1 ? WXS[k - 3] : WXA[k - 3];
}
static int wearPrice(const char *id) { int k = id[strlen(id) - 1] - '0'; return 30 + k * 10; }
static bool wearOwned(int k) { if (k == 0) return true; int wi = widIdx(wearItem(k).id); return wi >= 0 && ((wOwn | wBought) >> wi & 1); }
static int wArm = -1; static uint32_t wArmAt = 0;
#define WR_Y0 146
#define WR_H 150
static void drawWear() {
  rect(4, 11, 360, 426, PANEL_BG);
  if (wArm >= 0 && pt_ms() - wArmAt > 3000) wArm = -1;
  int sg = P.stage > 4 ? 4 : P.stage, slot = WSLOT[wCat], si = spIdx(P.species);
  char keep[6]; strlcpy(keep, P.wear[sg][slot], sizeof keep);
  int n = wearCount() + 1;   // +1: "ไม่ใส่"
  for (int c = 0; c < n; c++) {
    int col = c & 1, row = c >> 1, x = 14 + col * 174, y = WR_Y0 + row * (WR_H + 10) - (int)listScroll;
    if (y > 437 || y + WR_H < 140) continue;
    const char *id = c ? wearItem(c - 1).id : ""; bool own = !c || wearOwned(c - 1), on = !strcmp(keep, id), arm = wArm == c;
    rrect(x, y, 166, WR_H, 24, on ? PINK : 0xFFFF, on ? 60 : 28);
    if (on) rrectLine(x, y, 166, WR_H, 24, 3, PINK); else if (arm) rrectLine(x, y, 166, WR_H, 24, 3, GOLD);
    strlcpy(P.wear[sg][slot], id, sizeof P.wear[sg][slot]);
    composePet(si, 0); drawComposite(x + 83, y + 104, 92, 100, false, 0, 0);
    if (!own && !arm) rrect(x + 2, y + 2, 162, 106, 22, PANEL_BG, 110);
    char b[64];
    if (!c) strcpy(b, "ไม่ใส่"); else if (arm) snprintf(b, sizeof b, "ซื้อ %d? แตะอีกครั้ง", wearPrice(id)); else strlcpy(b, wearItem(c - 1).n, sizeof b);
    char e[64]; strlcpy(e, b, sizeof e); while (textW(F20, e) > 160) { int L = strlen(e); do L--; while (L > 0 && ((uint8_t)e[L] & 0xC0) == 0x80); e[L] = 0; }
    textC(F20, e, x + 83, y + 110, arm ? GOLD : own ? 0xFFFF : RGB(174, 183, 245));
    if (!own && !arm) { snprintf(b, sizeof b, "%d", wearPrice(id)); int w = textW(F20, b) + 40; rrect(x + 83 - w / 2, y + 8, w, 30, 15, RGB(255, 209, 102), 60);
      rrect(x + 83 - w / 2 + 8, y + 13, 20, 20, 10, RGB(255, 209, 102)); text(F20, b, x + 83 - w / 2 + 32, y + 9, RGB(255, 209, 102)); }
  }
  strlcpy(P.wear[sg][slot], keep, sizeof P.wear[sg][slot]);
  // tabs
  rect(4, 77, 360, 66, PANEL_BG);
  static const char *TL[3] = {"หมวก", "เสื้อ", "ของตกแต่ง"};
  for (int i = 0; i < 3; i++) { int x = 14 + i * 114; rrect(x, 86, 108, 50, 16, i == wCat ? PINK : 0xFFFF, i == wCat ? 255 : 30); textC(i == 2 ? F20 : F26, TL[i], x + 54, i == 2 ? 97 : 92, i == wCat ? RGB(42, 16, 32) : 0xFFFF); }
  coinHeader("แต่งตัว");
  int rows = (n + 1) / 2; float mx = rows * (WR_H + 10) - (437 - WR_Y0); scrollBar(mx > 0 ? mx : 0);
}
static float wearMax() { int rows = (wearCount() + 2) / 2; float mx = rows * (WR_H + 10) - (437 - WR_Y0); return mx > 0 ? mx : 0; }
static void tapWear(int x, int y) {
  if (P.dead) { toast("ยังไม่มีสัตว์ให้แต่งตัว"); return; }
  if (y >= 80 && y < 140) { int t = (x - 14) / 114; if (t >= 0 && t < 3 && t != wCat) { wCat = t; listScroll = 0; wArm = -1; } return; }
  if (y < WR_Y0) return;
  int col = x >= 184 ? 1 : 0, r = y - WR_Y0 + (int)listScroll; if (r % (WR_H + 10) >= WR_H) return;
  int c = (r / (WR_H + 10)) * 2 + col; if (c > wearCount()) return;
  int sg = P.stage > 4 ? 4 : P.stage, slot = WSLOT[wCat];
  const char *id = c ? wearItem(c - 1).id : "";
  if (c && !wearOwned(c - 1)) {
    int pr = wearPrice(id);
    if (wArm != c || pt_ms() - wArmAt > 3000) { if (coinBal >= 0 && coinBal < pr) { char b[64]; snprintf(b, sizeof b, "เหรียญไม่พอ ขาดอีก %d", (int)(pr - coinBal)); toast(b); return; } wArm = c; wArmAt = pt_ms(); pt_beep(990, 30); return; }
    wArm = -1; if (!spendCoins(pr)) return;
    int wi = widIdx(id); if (wi >= 0) wBought |= (uint64_t)1 << wi;
    char b[80]; snprintf(b, sizeof b, "ซื้อ%sแล้ว", wearItem(c - 1).n); toast(b); pt_beep(1175, 80);
  }
  strlcpy(P.wear[sg][slot], id, sizeof P.wear[sg][slot]); wearDirty = 1; dirtyFlag = true; pt_save(&P, sizeof(P));
}
#include "webapps.h"
// ---------- frame
static void ptFrame() {
  audioKeep = ptScreenOn && (scr == SC_TODO || scr == SC_SCHED || scr == SC_WTCHAT || (scr == SC_HATCH && hStep == 1));
  const Scene &s = SCENES[P.scene];
  if (frameN % 30 == 0) decay();
  ptBackground();
  if (P.napUntil && pt_now() >= P.napUntil) { P.napUntil = 0; if (P.sleeping) { P.sleeping = 0; P.energy = clampf(P.energy + 15); toast("ตื่นจากงีบแล้ว!"); } }
  bool busy = P.sleeping || P.dead || eatT > 0 || bathT > 0;
  if (!busy) {
    if (walking) {
      float dx = tgtX - petX, dy = tgtY - petY, d = sqrtf(dx * dx + dy * dy);
      if (d < 1.2f) { walking = false; dir = 0; idleUntil = pt_ms() + 1500 + pt_rand(3500); }
      else { float sp = playT > 0 ? 1.4f : 1.0f; petX += dx / d * sp; petY += dy / d * sp; if (fabsf(dx) > .5f) dir = dx > 0 ? 1 : -1; }
    } else if (pt_ms() > idleUntil && hop == 0) {
      if (playT > 0) { tgtX = toyX; tgtY = s.wy0 + pt_rand(s.wy1 - s.wy0 + 1); walking = true; } else pickTarget();
    }
  } else { walking = false; dir = 0; }
  if (hopV != 0 || hop < 0) { hop += hopV; hopV += .9f; if (hop >= 0) { hop = 0; hopV = 0; } }
  if (eatT > 0) eatT--; if (bathT > 0) bathT--; if (danceT > 0) danceT--; if (medT > 0) medT--;
  if (playT > 0) { playT--; if (playT % 40 == 0) hearts(1); } if (toyT > 0) toyT--;

  memset(fb, 0, SW * SH * 2);
  if (wOwns(scr)) wDraw();
  else if (scr == SC_PET) {
    { const uint16_t *bg = bgPtr(s.bgi); if (bg) for (int y = 0; y < BG_H; y++) memcpy(fb + (y + 11) * SW + 4, bg + y * BG_W, BG_W * 2); }
    if (P.clean < 40 && !P.sleeping) { const Icon &pp = *EMOJI[EMO_POOP]; iconHalf(pp, DX(s.fp[0].x1 + 18), DY(s.wy1) - pp.h / 2); }
    drawPet(); drawEffects(); drawOverlays(); drawHUD();
    if (P.dead) drawDead(); else { drawStrip(); drawFAB(); }
  } else if (scr == SC_MENU) drawMenu();
  else if (scr == SC_HOME) drawHome();
  else if (scr == SC_TODO) drawTodo();
  else if (scr == SC_WATER) drawWater();
  else if (scr == SC_ALARM) drawAlarms();
  else if (scr == SC_ALEDIT) drawAlEdit();
  else if (scr == SC_TIMER) drawTimer();
  else if (scr == SC_GAMES) drawGames();
  else if (scr == SC_GAME) drawGame();
  else if (scr == SC_RING) drawRing();
  else if (scr == SC_SCHED) drawSched();
  else if (scr == SC_SETTINGS) drawSettings();
  else if (scr == SC_PORTAL) drawPortal();
  else if (scr == SC_FRIENDS) drawFriends();
  else if (scr == SC_WALKIE) drawWalkie();
  else if (scr == SC_WTCHAT) drawWtChat();
  else if (scr == SC_CATS) drawCats();
  else if (scr == SC_ITEMS) drawItems();
  else if (scr == SC_SCENE) drawScenes();
  else if (scr == SC_INFO) drawInfo();
  else if (scr == SC_HATCH) drawHatch();
  else if (scr == SC_SHOP) drawShop();
  else if (scr == SC_WEAR) drawWear();
  drawToast();
  // fill the panel's margins (rounded corners show them) with the nearest drawn pixels; the renders' last row is a light border line
  memcpy(fb + 436 * SW, fb + 435 * SW, SW * 2);
  for (int y = 11; y < 437; y++) { uint16_t *r = fb + y * SW; uint16_t L = r[4], R = r[363]; r[0] = r[1] = r[2] = r[3] = L; r[364] = r[365] = r[366] = r[367] = R; }
  for (int y = 0; y < 11; y++) memcpy(fb + y * SW, fb + 11 * SW, SW * 2);
  for (int y = 437; y < SH; y++) memcpy(fb + y * SW, fb + 436 * SW, SW * 2);
  frameN++;
  if (dirtyFlag && frameN % 60 == 0) { pt_save(&P, sizeof(P)); dirtyFlag = false; }
}

// ---------- input
static int downX, downY, lastY; static uint32_t downAt; static bool dragging = false, holdFired = false;
static bool hitBack(int x, int y) { return y < 74 && x < 130; }
static bool hitClose(int x, int y) { return y < 74 && x > 290; }
static float curMax() {
  if (wOwns(scr)) return wMax();
  if (scr == SC_ITEMS) return itemsMax();
  if (scr == SC_CATS) return listMax(5, ROW_H);
  if (scr == SC_SCENE) return listMax(NSCENE, ROW_H);
  if (scr == SC_MENU) return listMax(8, ROW_H);
  if (scr == SC_INFO) return infoMax();
  if (scr == SC_SHOP) return listMax(5, SH_H);
  if (scr == SC_WEAR) return wearMax();
  if (scr == SC_TODO) { int ix[24]; return listMax(TODO_N + todoVisible(ix), ROW_H); }
  if (scr == SC_SCHED) return schedMax();
  if (scr == SC_FRIENDS) return listMax(NV.nfr, ROW_H);
  if (scr == SC_WALKIE) return listMax(NV.ncon, ROW_H);
  if (scr == SC_GAMES) return listMax(4, ROW_H);
  if (scr == SC_HOME) return homeMax();
  return 0;
}
static void go(int s) { scr = s; listScroll = 0; careArm = -1; }
static void ptTap(int x, int y) {
  if (scr == SC_HATCH) { tapHatch(x, y); return; }
  if (scr == SC_INFO) { if (hitBack(x, y)) go(SC_MENU); else tapInfo(x, y); return; }
  if (scr == SC_SHOP) { if (hitBack(x, y)) go(SC_MENU); else tapShop(x, y); return; }
  if (scr == SC_WEAR) { if (hitBack(x, y)) go(SC_MENU); else tapWear(x, y); return; }
  if (CFG.tap) pt_beep(1400, 12);
  if (scr == SC_PET) {
    if (P.dead) {
      static uint32_t askAt = 0;
      if (y >= 356 && y <= 410) { if (askAt && pt_ms() - askAt < 3000) { askAt = 0; openHatch(DEATH[P.deadCause < 4 ? P.deadCause : 0], false); } else { askAt = pt_ms(); toast("แตะอีกครั้งเพื่อเริ่มตัวใหม่"); } }
      return;
    }
    if (x >= FAB_X - 8 && y >= FAB_Y - 8) { go(SC_MENU); return; }
    float lx = (x - 4) / 1.5f, ly = (y - 11) / 1.5f;
    if (fabsf(lx - petX) < 32 && ly > petY - 54 && ly < petY + 8) {
      if (P.sleeping) { toast("ชู่ว… หลับอยู่"); return; }
      if (hop == 0) hopV = -7.5f;
      dir = 0; walking = false; idleUntil = pt_ms() + 1500; hearts(3); danceT = 25;
      P.fun = clampf(P.fun + 2); dirtyFlag = true; pt_beep(1047, 50);
      return;
    }
    const Scene &s = SCENES[P.scene];
    if (!P.sleeping && ly > s.wy0 - 20) { tgtX = lx < 20 ? 20 : lx > 220 ? 220 : lx; tgtY = ly < s.wy0 ? s.wy0 : ly > s.wy1 ? s.wy1 : ly; walking = true; }
    return;
  }
  if (scr == SC_MENU) {
    if (hitClose(x, y)) { go(SC_PET); return; }
    int r = rowAt(y);
    if (r == 0) { shopArm = -1; go(SC_SHOP); } else if (r == 1) go(SC_CATS); else if (r == 2) go(SC_SCENE); else if (r == 3) { wArm = -1; go(SC_WEAR); } else if (r == 4) go(SC_INFO);
    else if (r == 5) go(SC_GAMES); else if (r == 6) { pt_netCmd(NC_FRIENDS, 0); go(SC_FRIENDS); } else if (r == 7) go(SC_HOME);
    return;
  }
  if (scr == SC_RING) { tapRing(x, y); return; }
  if (scr == SC_GAME) { tapGame(x, y); return; }
  if (wOwns(scr)) { wTap(x, y); return; }
  if (scr == SC_HOME) {
    int yy = y + (int)listScroll - 132;
    if (yy < 0 || yy % (HT_H + 10) >= HT_H) return;
    int i = (yy / (HT_H + 10)) * 2 + ((x - 14) / 174);
    if ((x - 14) % 174 >= HT_W || i < 0 || i >= HOME_N) return;
    int to[HOME_N] = {SC_PET, SC_WALKIE, SC_TODO, SC_SCHED, SC_WATER, SC_ALARM, SC_TIMER, SC_GAMES, SC_FRIENDS, SC_SETTINGS};
    if (to[i] == SC_SCHED || to[i] == SC_TODO) pt_netCmd(NC_SYNC, 0);
    if (to[i] == SC_FRIENDS) pt_netCmd(NC_FRIENDS, 0);
    if (to[i] == SC_WALKIE) pt_netCmd(NC_WT_CONTACTS, 0);
    go(to[i]); return;
  }
  if (hitBack(x, y)) { if (scr == SC_PORTAL) { pt_netCmd(NC_PORTAL_STOP, 0); go(SC_SETTINGS); return; } go(scr == SC_ITEMS ? SC_CATS : scr == SC_WTCHAT ? SC_WALKIE : (scr == SC_GAMES || scr == SC_FRIENDS) ? SC_APPS : scr == SC_PORTAL ? SC_SETTINGS : (scr >= SC_HOME) ? SC_HOME : SC_MENU); return; }
  if (scr == SC_SETTINGS) { tapSettings(x, y); return; }
  if (scr == SC_PORTAL || scr == SC_SCHED) return;
  if (scr == SC_FRIENDS) { tapFriends(x, y); return; }
  if (scr == SC_WALKIE) { tapWalkie(y); return; }
  if (scr == SC_WTCHAT) { tapWtChat(x, y); return; }
  if (scr == SC_TODO) { tapTodo(y); return; }
  if (scr == SC_WATER) { tapWater(x, y); return; }
  if (scr == SC_ALARM) { tapAlarms(x, y); return; }
  if (scr == SC_ALEDIT) { tapAlEdit(x, y); return; }
  if (scr == SC_TIMER) { tapTimer(x, y); return; }
  if (scr == SC_GAMES) { int r = rowAt(y); if (r >= 0 && r < 4) gStart(r); return; }
  if (scr == SC_CATS) {
    int r = rowAt(y);
    if (r < 0 || r > 4) return;
    if (r == K_SLEEP && P.sleeping) { P.sleeping = 0; P.pillow = 0; P.napUntil = 0; toast("ตื่นแล้ว!"); dirtyFlag = true; go(SC_PET); return; }
    careCat = r; go(SC_ITEMS); return;
  }
  if (scr == SC_ITEMS) {
    if (y < LIST_Y0) return;
    int cx = (x - 14) / 174, ry = y - LIST_Y0 + (int)listScroll, r = ry / (IT_H + ROW_GAP);
    if (cx < 0 || cx > 1 || (x - 14) % 174 >= IT_W || ry % (IT_H + ROW_GAP) >= IT_H) return;
    int i = r * 2 + cx;
    if (i >= CATS[careCat].count) return;
    bool wasOwned = owned(careCat, i);
    tapItem(careCat, i);
    if (wasOwned) go(SC_PET);
    return;
  }
  if (scr == SC_SCENE) {
    int r = rowAt(y);
    if (r >= 0 && r < NSCENE) { P.scene = r; placePet(); dirtyFlag = true; char b[64]; snprintf(b, sizeof b, "ฉาก: %s", SCENES[r].name); toast(b); go(SC_PET); }
    return;
  }
}
static void ptTouch(bool down, int x, int y) {
  static bool was = false;
  if (scr == SC_WTCHAT && NV.acct == 1 && !NV.wtSending) {
    if (down && !was && y >= REC_Y) { recHeld = true; pt_rec(true); was = true; return; }
    if (!down && recHeld) { recHeld = false; pt_rec(false); was = false; if (pt_recMs() >= 700) pt_netCmd(NC_WT_SEND, wtWith); else toast("กดค้างแล้วพูดนะ"); return; }
    if (recHeld) return;
  }
  if (scr == SC_HATCH && hStep == 1 && NV.acct == 1 && !NV.vBusy) {   // hold the button to say the new pet's name
    if (down && !was && x >= 184 && y >= HB_Y && y < HB_Y + 62) { recHeld = true; pt_rec(true); pt_beep(1320, 25); was = true; return; }
    if (!down && recHeld) {
      recHeld = false; pt_rec(false); was = false;
      if (pt_recMs() >= 500) { NV.vBusy = 1; pt_netCmd(NC_VOICE_ADD, "name"); pt_beep(990, 25); } else toast("กดค้างไว้ พูดชื่อ แล้วค่อยปล่อย");
      return;
    }
    if (recHeld) return;
  }
  if ((scr == SC_TODO || scr == SC_SCHED) && NV.acct == 1 && !NV.vBusy) {   // hold the mic bar to add by voice
    if (down && !was && inVoiceBar(x, y)) { recHeld = true; pt_rec(true); pt_beep(1320, 25); was = true; return; }
    if (!down && recHeld) {
      recHeld = false; pt_rec(false); was = false;
      if (pt_recMs() >= 500) {
        char a[24]; if (scr == SC_SCHED) { char k[12]; dkeyOff(schedOff, k); snprintf(a, sizeof a, "ev|%s", k); } else strcpy(a, "todo");
        NV.vBusy = 1; pt_netCmd(NC_VOICE_ADD, a); pt_beep(990, 25);
      } else toast("กดค้างไว้ พูด แล้วค่อยปล่อย");
      return;
    }
    if (recHeld) return;
  }
  if (down && !was) { downX = x; downY = lastY = y; downAt = pt_ms(); dragging = false; holdFired = false; }
  if (down && was) {
    if (curMax() > 0 && abs(y - downY) > 14 && (downY > LIST_Y0 || scr == SC_HOME)) dragging = true;
    if (dragging) { listScroll -= (y - lastY); if (listScroll < 0) listScroll = 0; if (listScroll > curMax()) listScroll = curMax(); }
    lastY = y;
  }
  static int lastX = 0; if (down) lastX = x;
  if (!down && was && !dragging && !holdFired && (scr == SC_HOME || scr == SC_APPS)) {
    int dx = lastX - downX, dy = lastY - downY;
    if (abs(dx) > 50 && abs(dx) > abs(dy) * 2) {
      if (scr == SC_HOME) { if (dx < 0) { mPage = 0; go(SC_APPS); } }
      else menuGo(dx < 0 ? 1 : -1);   // carousel: swipe between pages
      was = down; return;
    }
  }
  if (!down && was && !dragging && !holdFired) ptTap(downX, downY);
  was = down;
}

// how often the screen needs redrawing (ms): fast only while something moves
static uint32_t ptFrameMs() {
  if (ringing || scr == SC_RING) return 33;
  if (ptDimmed) return 500;   // dimmed: nobody is looking closely
  if (scr == SC_PET || scr == SC_GAME || pt_ms() < toastUntil) return 33;
  if (scr == SC_WTCHAT || scr == SC_TIMER || scr == SC_KB || recHeld || NV.vBusy) return 50;
  return 250;   // home, menus, lists: only the clock changes
}
static void ptInit() {
  cfgLoad();
  if (!pt_load(&P, sizeof(P)) || P.magic != PET_MAGIC) newPet();
  if (P.scene >= NSCENE) P.scene = 0;
  decay();
  placePet();
  makeThumbs();
  appsInit();
  idleUntil = pt_ms() + 1000;
}
