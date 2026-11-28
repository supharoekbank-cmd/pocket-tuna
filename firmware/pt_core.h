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
void pt_beep(int f, int ms);

#define SW 368
#define SH 448
static uint16_t *fb;

// ---------- colour helpers
static inline uint16_t RGB(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline uint16_t blend(uint16_t d, uint16_t s, uint8_t a) {
  if (a >= 250) return s;
  if (a < 4) return d;
  uint32_t dr = d >> 11, dg = (d >> 5) & 63, db = d & 31, sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
  dr = (sr * a + dr * (255 - a)) / 255; dg = (sg * a + dg * (255 - a)) / 255; db = (sb * a + db * (255 - a)) / 255;
  return (dr << 11) | (dg << 5) | db;
}
static inline void px(int x, int y, uint16_t c, uint8_t a = 255) {
  if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = blend(fb[y * SW + x], c, a);
}
static void rect(int x, int y, int w, int h, uint16_t c, uint8_t a = 255) {
  int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > SW ? SW : x + w, y1 = y + h > SH ? SH : y + h;
  for (int j = y0; j < y1; j++) { uint16_t *r = fb + j * SW; for (int i = x0; i < x1; i++) r[i] = a >= 250 ? c : blend(r[i], c, a); }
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
    for (int i = x + inset; i < x + w - inset; i++) if ((unsigned)i < SW) fb[yy * SW + i] = a >= 250 ? c : blend(fb[yy * SW + i], c, a);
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
struct Scene { const char *name; const uint16_t *bg; int16_t wy0, wy1; Rect4 fp[6]; uint8_t nfp; Rect4 win; int16_t lampX, lampY; };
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
};
#define PET_MAGIC 0x50540002
static Pet P;
static const char *DEATH[] = {"แก่ชรา (จากไปอย่างสงบ)", "อดอาหาร", "ป่วยหนักไม่ได้รักษา", "ถูกปล่อยปละละเลย"};

static float clampf(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
static void newPet() {
  memset(&P, 0, sizeof(P));
  P.magic = PET_MAGIC; P.born = P.ts = pt_now();
  P.food = 80; P.fun = 80; P.energy = 90; P.clean = 100;
  P.lifespan = 30 + pt_rand(7); P.stars = 3; P.scene = 0;
  strncpy(P.name, NAMES[pt_rand(12)], sizeof(P.name) - 1);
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
static char toastMsg[96]; static uint32_t toastUntil = 0;
static bool panelOpen = false;   // scene / info overlay
static uint16_t *thumbs[NSCENE];

static void toast(const char *m) { strncpy(toastMsg, m, sizeof(toastMsg) - 1); toastUntil = pt_ms() + 2200; }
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

// ---------- layout
#define TAB_Y 365
#define TAB_H 72
#define SHEET_Y 284
#define SHEET_H 81
#define FAB_X 289
#define FAB_Y 362
#define FAB_S 66
static const Icon *TABI[] = {&TAB_HOME, &TAB_CARE, &TAB_WEAR, &TAB_SCENE, &TAB_INFO, &TAB_MENU};
static const Icon *TABP[] = {&TABP_HOME, &TABP_CARE, &TABP_WEAR, &TABP_SCENE, &TABP_INFO, &TABP_MENU};
static const uint16_t NAVY = 0x0866;   // rgb(10,12,34)
static const uint16_t PINK = 0xFCF7;   // #ff9fbd

static void drawHUD() {
  char b[48];
  // top bar: clock · name · stage
  snprintf(b, sizeof b, "%02d:%02d", pt_hour(), pt_min());
  text(F20, b, 17, 14, 0x0000, 140); text(F20, b, 16, 13, 0xFFFF);
  textC(F20, P.name, 184 + 1, 14, 0x0000, 140); textC(F20, P.name, 184, 13, 0xFFFF);
  float ad = ageDays();
  if (ad < 1) snprintf(b, sizeof b, "%s · %dชม.", STAGES[P.stage].n, (int)fmaxf(1, ad * 24)); else snprintf(b, sizeof b, "%s · %dวัน", STAGES[P.stage].n, (int)ad);
  textR(F16, b, 353, 18, 0x0000, 140); textR(F16, b, 352, 17, 0xFFFF);
  // stat pills
  const Icon *ic[4] = {&HUD_FOOD, &HUD_FUN, &HUD_EN, &HUD_CLEAN};
  uint16_t col[4] = {RGB(255, 159, 67), RGB(255, 107, 154), RGB(255, 212, 71), RGB(95, 211, 255)};
  float v[4] = {P.food, P.fun, P.energy, P.clean};
  for (int i = 0; i < 4; i++) {
    int x = 13 + i * 87, y = 47, w = 81;
    bool low = v[i] < 20;
    uint8_t fade = (low && (frameN / 15) % 2) ? 110 : 255;
    rrect(x, y, w, 24, 9, NAVY, 128 * fade / 255);
    if (low) rrectLine(x, y, w, 24, 9, 2, col[i], fade);
    icon(*ic[i], x + 5, y + 3, fade);
    rrect(x + 27, y + 8, w - 33, 9, 4, 0xFFFF, 56 * fade / 255);
    int fw = (int)((w - 33) * v[i] / 100);
    if (fw > 0) rrect(x + 27, y + 8, fw, 9, 4, col[i], fade);
  }
}

static void drawPet() {
  int st = petState();
  int sx = DX(petX), sy = DY(petY) + (int)hop;
  // shadow
  for (int j = -5; j <= 5; j++) { int hw = (int)(26 * sqrtf(1 - j * j / 25.0f)); rect(sx - hw, DY(petY) + j, hw * 2, 1, 0, 70); }
  int bob = (walking && (frameN / 5) % 2) ? -2 : 0;
  if (danceT > 0) bob = -(int)(fabsf(sinf(frameN * .45f)) * 7);
  uint16_t tint = 0; uint8_t ta = 0;
  if (st == ST_SICK) { tint = RGB(120, 200, 90); ta = 70; }
  if (st == ST_DEAD) { tint = RGB(200, 200, 210); ta = 150; }
  if (walking && dir) sprite(BEAR_W, SPR_W, SPR_H, sx - SPR_W / 2, sy - SPR_H + bob, dir > 0, tint, ta);
  else sprite(BEAR_S, SPR_W, SPR_H, sx - SPR_W / 2, sy - SPR_H + bob, false, tint, ta);
  if (st == ST_SLEEP) {
    for (int k = 0; k < 3; k++) {
      int t = (frameN + k * 20) % 60;
      text(F20, "z", sx + 22 + k * 8 + t / 6, sy - SPR_H - t / 2 + 8, 0xFFFF, 255 - t * 4);
    }
  }
  if (eatT > 0) {   // bowl in front
    disc(sx - 2, sy - 6, 15, RGB(90, 169, 230)); rect(sx - 17, sy - 21, 31, 12, 0, 0);
    rrect(sx - 16, sy - 14, 30, 10, 4, RGB(191, 230, 255));
    icon(*EMOJI[fxEmo], sx - 2 - EMOJI[fxEmo]->w / 2, sy - 30);
  }
}

static void drawEffects() {
  // toy bouncing
  if (toyT > 0) {
    toyY += toyVY; toyVY += .35f;
    float floorY = petY - 2;
    if (toyY > floorY) { toyY = floorY; toyVY = -3.2f; pt_beep(660, 20); }
    if (frameN % 40 == 0) { tgtX = 40 + pt_rand(160); }
    toyX += (tgtX - toyX) * .03f;
    const Icon &ic = *EMOJI[toyEmo];
    icon(ic, DX(toyX) - ic.w / 2, DY(toyY) - ic.h);
  }
  if (bathT > 0 && frameN % 3 == 0) addFloat(petX - 18 + pt_rand(36), petY - 10, 2);
  if (medT > 0 && frameN % 6 == 0) addFloat(petX - 12 + pt_rand(24), petY - 20, 0);
  for (int i = 0; i < nfl;) {
    Floaty &f = fl[i];
    f.y += f.vy * (f.kind == 2 ? .7f : 1); f.t--;
    if (f.t <= 0) { fl[i] = fl[--nfl]; continue; }
    uint8_t a = f.t > 15 ? 255 : f.t * 17;
    if (f.kind == 0) {   // pixel heart
      static const char *H[6] = {".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
      for (int j = 0; j < 6; j++) for (int k = 0; k < 7; k++) if (H[j][k] == 'X') rect(DX(f.x) + k * 3, DY(f.y) + j * 3, 3, 3, RGB(255, 107, 154), a);
    } else if (f.kind == 1) {
      const Icon &ic = *EMOJI[f.emo]; icon(ic, DX(f.x) - ic.w / 2, DY(f.y), a);
    } else {
      int r = 5 + (i % 3); disc(DX(f.x), DY(f.y), r, RGB(207, 232, 245), a / 2); px(DX(f.x) - 2, DY(f.y) - 2, 0xFFFF, a);
    }
    i++;
  }
}

static void drawSheet() {
  rect(4, SHEET_Y, 360, SHEET_H, NAVY, 220);
  rect(4, SHEET_Y, 360, 3, RGB(42, 49, 112));
  if (careCat < 0) {
    int w = (360 - 12 - 4 * 7) / 5;
    for (int i = 0; i < 5; i++) {
      int x = 10 + i * (w + 7), y = SHEET_Y + 7;
      bool on = (i == K_SLEEP && P.sleeping);
      rrect(x, y, w, SHEET_H - 13, 16, on ? RGB(58, 63, 138) : 0xFFFF, on ? 255 : 23);
      icon(*CATS[i].ic, x + w / 2 - 16, y + 6);
      textC(F16, on ? "ตื่น" : CATS[i].n, x + w / 2, y + 40, 0xFFFF);
    }
    return;
  }
  const Cat &c = CATS[careCat];
  int x0 = 10 - (int)careScroll;
  // back button
  {
    int x = x0, y = SHEET_Y + 7;
    rrect(x, y, 50, SHEET_H - 13, 16, 0xFFFF, 23);
    textC(F26, "‹", x + 25, y + 4, 0xFFFF);
    char b[16]; snprintf(b, sizeof b, "⭐%d", (int)P.stars); textC(F16, b, x + 25, y + 40, RGB(255, 209, 102));
  }
  for (int i = 0; i < c.count; i++) {
    int x = x0 + 57 + i * 88, y = SHEET_Y + 7;
    if (x > SW || x + 81 < 0) continue;
    bool own = owned(careCat, i);
    rrect(x, y, 81, SHEET_H - 13, 16, 0xFFFF, 23);
    if (careArm == i) rrectLine(x, y, 81, SHEET_H - 13, 16, 2, RGB(255, 209, 102));
    const Icon &ic = *EMOJI[c.items[i].emo];
    icon(ic, x + 40 - ic.w / 2, y + 4, own ? 255 : 100);
    const char *lab = c.items[i].n;
    char b[24];
    if (careCat == K_SLEEP && i == 0 && P.sleeping) lab = "ตื่น";
    if (!own) { snprintf(b, sizeof b, careArm == i ? "แลก?" : "⭐%d", c.items[i].stars); lab = b; }
    int tw = textW(F16, lab);
    if (tw > 77) text(F16, lab, x + 2, y + 44, own ? 0xFFFF : RGB(255, 209, 102)); else textC(F16, lab, x + 40, y + 44, own ? 0xFFFF : RGB(255, 209, 102));
  }
}
static float sheetMax() { if (careCat < 0) return 0; float w = 57 + CATS[careCat].count * 88 + 10 - 360; return w > 0 ? w : 0; }

static void drawTabs() {
  rect(4, TAB_Y, 360, TAB_H, NAVY, 235);
  rect(4, TAB_Y, 360, 3, RGB(42, 49, 112));
  for (int i = 0; i < 6; i++) {
    int x = 4 + i * 60;
    bool on = tab == i;
    if (on) rect(x, TAB_Y, 60, 4, PINK);
    icon(on ? *TABP[i] : *TABI[i], x + 10, TAB_Y + 16, on ? 255 : 200);
  }
}
static void drawFAB() {
  rrect(FAB_X, FAB_Y, FAB_S, FAB_S, 21, NAVY, 158);
  rrectLine(FAB_X, FAB_Y, FAB_S, FAB_S, 21, 3, PINK, 190);
  icon(FAB, FAB_X + 15, FAB_Y + 15);
}

static void makeThumbs() {
  for (int s = 0; s < NSCENE; s++) {
    if (!thumbs[s]) thumbs[s] = (uint16_t *)malloc(160 * 189 * 2);
    if (!thumbs[s]) continue;
    for (int y = 0; y < 189; y++) for (int x = 0; x < 160; x++) thumbs[s][y * 160 + x] = SCENES[s].bg[(y * BG_H / 189) * BG_W + x * BG_W / 160];
  }
}
static void drawPanel() {
  rect(4, 11, 360, TAB_Y - 11, NAVY, 245);
  textC(F20, tab == 3 ? "ฉาก" : "ข้อมูล", 184, 22, PINK);
  rrect(318, 16, 40, 34, 10, 0xFFFF, 30); textC(F20, "×", 338, 18, 0xFFFF);
  if (tab == 3) {
    for (int s = 0; s < NSCENE; s++) {
      int cx = s % 2, cy = s / 2, x = 16 + cx * 172, y = 62 + cy * 100;
      bool on = P.scene == s;
      rrect(x - 4, y - 4, 168, 96, 12, on ? PINK : 0xFFFF, on ? 255 : 20);
      if (thumbs[s]) for (int j = 0; j < 62; j++) memcpy(fb + (y + j) * SW + x, thumbs[s] + (j * 3 + 30) * 160, 160 * 2);
      textC(F16, SCENES[s].name, x + 80, y + 64, on ? RGB(42, 16, 32) : 0xFFFF);
    }
  } else {
    char b[80]; int y = 64;
    snprintf(b, sizeof b, "%s · หมี · %s", P.name, STAGES[P.stage].n); text(F20, b, 24, y, 0xFFFF); y += 34;
    float ad = ageDays();
    snprintf(b, sizeof b, "อายุ %d วัน %d ชม.", (int)ad, (int)((ad - (int)ad) * 24)); text(F16, b, 24, y, RGB(174, 183, 245)); y += 28;
    snprintf(b, sizeof b, "อารมณ์: %s", STMSG[petState()]); text(F16, b, 24, y, RGB(174, 183, 245)); y += 34;
    const char *lb[4] = {"อิ่ม", "สุข", "พลัง", "สะอาด"};
    float v[4] = {P.food, P.fun, P.energy, P.clean};
    uint16_t col[4] = {RGB(255, 159, 67), RGB(255, 107, 154), RGB(255, 212, 71), RGB(95, 211, 255)};
    for (int i = 0; i < 4; i++) {
      text(F16, lb[i], 24, y, 0xFFFF);
      rrect(100, y + 6, 200, 12, 6, 0xFFFF, 40); rrect(100, y + 6, (int)(200 * v[i] / 100), 12, 6, col[i]);
      snprintf(b, sizeof b, "%d", (int)v[i]); textR(F16, b, 344, y, 0xFFFF); y += 30;
    }
    y += 8;
    snprintf(b, sizeof b, "กิน %u · เล่น %u · อาบ %u · ยา %u", (unsigned)P.cntFeed, (unsigned)P.cntPlay, (unsigned)P.cntBath, (unsigned)P.cntMed); text(F16, b, 24, y, RGB(174, 183, 245)); y += 28;
    snprintf(b, sizeof b, "ดาวภารกิจ ⭐%d", (int)P.stars); text(F16, b, 24, y, RGB(255, 209, 102)); y += 40;
    rrect(24, y, 320, 40, 12, RGB(255, 125, 99), 50); textC(F16, "เริ่มเลี้ยงตัวใหม่ (แตะค้าง 2 วิ)", 184, y + 10, RGB(255, 180, 164));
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
  snprintf(b, sizeof b, "%s · %s", P.name, eatT > 0 ? "อร่อย!" : bathT > 0 ? "ฟอง ๆ สะอาดแล้ว" : playT > 0 ? "กำลังเล่น" : danceT > 0 ? "ดีใจ!" : STMSG[petState()]);
  int w = textW(F20, b) + 24, x = 16 + (264 - w) / 2;
  if (x < 16) x = 16;
  rrect(x, 386, w, 34, 12, NAVY, 140);
  text(F20, b, x + 12, 390, 0xFFFF);
}

static void drawDead() {
  rrect(16, 300, 336, 120, 18, NAVY, 240); rrectLine(16, 300, 336, 120, 18, 3, RGB(74, 81, 112));
  textC(F26, "RIP", 184, 306, RGB(207, 214, 255));
  char b[96]; snprintf(b, sizeof b, "%s · %s", P.name, DEATH[P.deadCause]); textC(F16, b, 184, 342, 0xFFFF);
  rrect(40, 372, 288, 40, 12, PINK); textC(F20, "เลี้ยงตัวใหม่", 184, 378, RGB(42, 16, 32));
}

static void drawToast() {
  if (pt_ms() > toastUntil) return;
  int w = textW(F20, toastMsg) + 28; if (w > 352) w = 352;
  int x = 184 - w / 2;
  rrect(x, 82, w, 38, 14, RGB(236, 232, 216), 245);
  text(F20, toastMsg, x + 14, 87, RGB(35, 33, 28));
}

// ---------- frame
static void ptFrame() {
  const Scene &s = SCENES[P.scene];
  // simulation
  if (frameN % 30 == 0) { decay(); }
  if (P.napUntil && pt_now() >= P.napUntil) { P.napUntil = 0; if (P.sleeping) { P.sleeping = 0; P.energy = clampf(P.energy + 15); toast("ตื่นจากงีบแล้ว สดชื่น!"); } }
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

  // render
  memset(fb, 0, SW * SH * 2);
  for (int y = 0; y < BG_H; y++) memcpy(fb + (y + 11) * SW + 4, s.bg + y * BG_W, BG_W * 2);
  if (P.clean < 40 && !P.sleeping) { const Icon &pp = *EMOJI[EMO_POOP]; icon(pp, DX(s.fp[0].x1 + 18) , DY(s.wy1) - pp.h); }
  drawPet();
  drawEffects();
  drawOverlays();
  drawHUD();
  if (P.dead) drawDead();
  else if (tabsOpen) {
    if (panelOpen) drawPanel();
    else if (tab == 1) drawSheet();
    drawTabs();
  } else { drawStrip(); drawFAB(); }
  drawToast();
  frameN++;
  if (dirtyFlag && frameN % 60 == 0) { pt_save(&P, sizeof(P)); dirtyFlag = false; }
}

// ---------- input
static int downX, downY, lastX; static uint32_t downAt; static bool dragging = false, holdFired = false;
static void ptTap(int x, int y) {
  if (P.dead) { if (y >= 372 && y <= 412) { newPet(); placePet(); dirtyFlag = true; pt_save(&P, sizeof(P)); toast("ฟักไข่แล้ว!"); } return; }
  if (!tabsOpen) {
    if (x >= FAB_X && y >= FAB_Y) { tabsOpen = true; tab = -1; panelOpen = false; return; }
    float lx = (x - 4) / 1.5f, ly = (y - 11) / 1.5f;
    if (fabsf(lx - petX) < 30 && ly > petY - 50 && ly < petY + 6) {
      if (P.sleeping) { toast("ชู่ว… หลับอยู่"); return; }
      if (hop == 0) hopV = -7.5f;
      dir = 0; walking = false; idleUntil = pt_ms() + 1500; hearts(3); danceT = 25;
      P.fun = clampf(P.fun + 2); dirtyFlag = true; pt_beep(1047, 50);
      return;
    }
    if (!P.sleeping && ly > SCENES[P.scene].wy0 - 20) { tgtX = lx < 20 ? 20 : lx > 220 ? 220 : lx; tgtY = ly < SCENES[P.scene].wy0 ? SCENES[P.scene].wy0 : ly > SCENES[P.scene].wy1 ? SCENES[P.scene].wy1 : ly; walking = true; }
    return;
  }
  // tabs open
  if (y >= TAB_Y) {
    int t = (x - 4) / 60; if (t < 0) t = 0; if (t > 5) t = 5;
    if (tab == t) { tab = -1; panelOpen = false; return; }
    tab = t; careCat = -1; careArm = -1; careScroll = 0;
    panelOpen = (t == 3 || t == 4);
    if (t == 0 || t == 2 || t == 5) { toast("เร็ว ๆ นี้ในเวอร์ชันถัดไป"); tab = -1; }
    return;
  }
  if (panelOpen) {
    if (x > 310 && y < 56) { panelOpen = false; tab = -1; return; }
    if (tab == 3) {
      for (int s = 0; s < NSCENE; s++) {
        int cx = s % 2, cy = s / 2, sx = 16 + cx * 172, sy = 62 + cy * 100;
        if (x >= sx - 4 && x < sx + 164 && y >= sy - 4 && y < sy + 92) { P.scene = s; placePet(); dirtyFlag = true; char b[64]; snprintf(b, sizeof b, "ฉาก: %s", SCENES[s].name); toast(b); }
      }
    }
    return;
  }
  if (tab == 1 && y >= SHEET_Y) {
    if (careCat < 0) {
      int w = (360 - 12 - 4 * 7) / 5, i = (x - 10) / (w + 7);
      if (i < 0 || i > 4) return;
      if (i == K_SLEEP && P.sleeping) { P.sleeping = 0; P.pillow = 0; P.napUntil = 0; toast("ตื่นแล้ว!"); dirtyFlag = true; return; }
      careCat = i; careArm = -1; careScroll = 0; return;
    }
    int rx = x + (int)careScroll - 10;
    if (rx < 50) { careCat = -1; careArm = -1; return; }
    int i = (rx - 57) / 88;
    if (i >= 0 && i < CATS[careCat].count && (rx - 57) % 88 < 81) tapItem(careCat, i);
    return;
  }
  // tap on the scene closes the tab bar
  tabsOpen = false; tab = -1; panelOpen = false;
}
static void ptTouch(bool down, int x, int y) {
  static bool was = false;
  if (down && !was) { downX = lastX = x; downY = y; downAt = pt_ms(); dragging = false; holdFired = false; }
  if (down && was) {
    if (abs(x - downX) > 12 && tabsOpen && tab == 1 && careCat >= 0 && downY >= SHEET_Y && downY < TAB_Y) dragging = true;
    if (dragging) { careScroll -= (x - lastX); if (careScroll < 0) careScroll = 0; if (careScroll > sheetMax()) careScroll = sheetMax(); }
    // long press on "new pet" in info panel
    if (!holdFired && panelOpen && tab == 4 && downY > 380 && downY < 420 && pt_ms() - downAt > 2000) {
      holdFired = true; newPet(); placePet(); dirtyFlag = true; pt_save(&P, sizeof(P)); toast("เริ่มเลี้ยงตัวใหม่แล้ว"); panelOpen = false; tabsOpen = false; tab = -1;
    }
    lastX = x;
  }
  if (!down && was && !dragging && !holdFired) ptTap(downX, downY);
  was = down;
}

static void ptInit() {
  if (!pt_load(&P, sizeof(P)) || P.magic != PET_MAGIC) newPet();
  if (P.scene >= NSCENE) P.scene = 0;
  decay();
  placePet();
  makeThumbs();
  idleUntil = pt_ms() + 1000;
}
