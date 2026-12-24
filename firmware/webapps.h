// Home + apps drawn exactly like the web (index.html "หน้าหลัก + แอป", designed at 240x284 css px).
// Static parts come from Chromium renders of the real page (webui.h, 1.5x); this file only draws the data
// on top, at the positions/sizes measured from the same page.
#pragma once
#include "webui.h"
#include "ui2.h"   // native header / home / carousel: WD105, WB34, WB40 + stroke icons

// css px -> device px
static inline int WX(float x) { return 4 + (int)lroundf(x * 1.5f); }
static inline int WY(float y) { return 11 + (int)lroundf(y * 1.5f); }
static inline int WS(float v) { return (int)lroundf(v * 1.5f); }
#define C_TX RGB(238, 240, 255)
#define C_MU RGB(174, 183, 245)
#define C_DIM RGB(143, 152, 214)
#define C_SOFT RGB(207, 214, 255)
#define C_DARK RGB(27, 20, 48)
static const uint16_t APPC[8] = {RGB(255, 159, 189), RGB(195, 155, 255), RGB(143, 224, 168), RGB(126, 200, 242), RGB(95, 211, 255), RGB(255, 209, 102), RGB(255, 159, 67), RGB(124, 224, 195)};
enum { AP_TUNA, AP_CHAT, AP_TODO, AP_SCHED, AP_WATER, AP_ALARM, AP_TIMER, AP_WALKIE };
static const char *TH_D[7] = {"อา", "จ", "อ", "พ", "พฤ", "ศ", "ส"};

static void blitShell(const uint16_t *img, int y0 = 0, int y1 = 426) {
  if (!img) return;
  for (int y = y0; y < y1; y++) memcpy(fb + (y + 11) * SW + 4, img + y * 360, 720);
}
// text whose CSS line box (font size fs css px, line-height lh) starts at css y `top`
static int wText(const Font &f, const char *s, float x, float top, float fs, float lh, uint16_t c, uint8_t a = 255) {
  int y = WY(top) + (int)lroundf((lh * fs - 1.511f * fs) * 0.75f);
  return text(f, s, WX(x), y, c, a);
}
// text vertically centred in a css box (flex align-items:center)
static int wTextMid(const Font &f, const char *s, int x, float boxTop, float boxH, uint16_t c, uint8_t a = 255) {
  int y = WY(boxTop + boxH / 2) - (int)lroundf(f.size * 1.511f / 2);
  return text(f, s, x, y, c, a);
}
static void wTextMidC(const Font &f, const char *s, float cx, float boxTop, float boxH, uint16_t c, uint8_t a = 255) {
  wTextMid(f, s, WX(cx) - textW(f, s) / 2, boxTop, boxH, c, a);
}
// clip a string to a pixel width with an ellipsis (like text-overflow:ellipsis)
static void ellip(const Font &f, const char *s, int maxW, char *out, int n) {
  strlcpy(out, s, n);
  { int l = strlen(out); if (l == n - 1) { int k = l; while (k > 0 && ((uint8_t)out[k - 1] & 0xC0) == 0x80) k--;   // never end inside a UTF-8 character
      if (k > 0 && ((uint8_t)out[k - 1] & 0x80)) { uint8_t c = out[k - 1]; int need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; if (l - (k - 1) < need) out[k - 1] = 0; } } }
  if (textW(f, out) <= maxW) return;
  int len = strlen(out);
  while (len > 0) {
    do len--; while (len > 0 && ((uint8_t)out[len] & 0xC0) == 0x80);
    char t[160]; memcpy(t, out, len); strcpy(t + len, "...");
    if (textW(f, t) <= maxW) { strlcpy(out, t, n); return; }
  }
}
static void mask(const Mask &m, int x, int y, uint16_t c, uint8_t a = 255) {
  for (int j = 0; j < m.h; j++) for (int i = 0; i < m.w; i++) { uint8_t v = m.a[j * m.w + i]; if (v) px(x + i, y + j, c, a == 255 ? v : v * a / 255); }
}
static void sicon(const SIcon &s, int x, int y) {
  for (int j = 0; j < s.h; j++) for (int i = 0; i < s.w; i++) { uint8_t v = s.a[j * s.w + i]; if (v) px(x + i, y + j, s.px[j * s.w + i], v); }
}
static int curApp() {
  switch (scr) { case SC_TODO: return AP_TODO; case SC_SCHED: return AP_SCHED; case SC_WATER: return AP_WATER; case SC_ALARM: case SC_ALEDIT: return AP_ALARM;
    case SC_TIMER: return AP_TIMER; case SC_WALKIE: case SC_WTCHAT: return AP_WALKIE; case SC_CHAT: return AP_CHAT; }
  return AP_TUNA;
}
static void headSeg(int xr); static bool segPair(int s, int &a, int &b);
static const char *headTitle() {
  switch (scr) { case SC_WATER: return "ดื่มน้ำ"; case SC_CHAT: return "คุยกัน"; case SC_SETTINGS: case SC_WIFI: case SC_KB: return "ตั้งค่า";
    case SC_APPS: return "เมนู"; case SC_ALEDIT: return "ตั้งปลุก"; }
  return "";
}
#define HEAD_B 67   // header band bottom (device px); the coloured line under it stays from the render
static void apClock() {   // draws the whole header (name kept from the web version)
  uint16_t hb = fb[WY(3) * SW + WX(150)];
  rect(4, 11, 360, HEAD_B - 11, hb);
  rrect(12, 16, 66, 48, 16, 0xFFFF, 26); mask(M2_HOME_32, 29, 24, C_TX);
  int bw = battBadge(356, 40, W21, C_MU);
  int a, b2; bool seg = segPair(scr, a, b2);
  uint32_t ls = localSec(); char t[8]; snprintf(t, sizeof t, "%02d:%02d", (int)(ls / 3600 % 24), (int)(ls / 60 % 60));
  int cw = textW(WB30, t), cx = 356 - bw - (bw ? 12 : 0) - cw;
  if (seg) { headSeg(356 - bw - 12); return; }   // pills need the room: no clock on the switch screens
  text(WB30, t, cx, 40 - (int)lroundf(30 * 1.511f / 2), C_MU);
  const char *ti = headTitle(); char e[64]; ellip(WB34, ti, cx - 12 - 90, e, sizeof e);
  text(WB34, e, 90, 40 - (int)lroundf(34 * 1.511f / 2), RGB(207, 214, 255));
}
// merged apps: two-way switch in the header (งาน | นัด, ปลุก | จับเวลา)
static bool segPair(int s, int &a, int &b) {
  if (s == SC_TODO || s == SC_SCHED) { a = SC_TODO; b = SC_SCHED; return true; }
  if (s == SC_ALARM || s == SC_TIMER) { a = SC_ALARM; b = SC_TIMER; return true; }
  return false;
}
static int segX1 = 0, segX2 = 0, segX3 = 0;   // pill edges (device px) for taps
static void headSeg(int xr) {
  int a, b; if (!segPair(scr, a, b)) return;
  const char *la = a == SC_TODO ? "งาน" : "ปลุก", *lb = a == SC_TODO ? "นัด" : "จับเวลา";
  uint16_t ca = a == SC_TODO ? APPC[AP_TODO] : APPC[AP_ALARM], cb = a == SC_TODO ? APPC[AP_SCHED] : APPC[AP_TIMER];
  bool second = scr == b;
  // pills sit between the home button (ends 42) and the clock (starts 152)
  int w1 = textW(WB24, la) + 28, w2 = textW(WB24, lb) + 28, x0 = 88; if (x0 + w1 + w2 > xr) { int ex = x0 + w1 + w2 - xr; w1 -= ex / 2; w2 -= ex - ex / 2; }
  segX1 = x0; segX2 = x0 + w1; segX3 = x0 + w1 + w2;
  rrect(x0, 16, w1 + w2, 48, 16, 0xFFFF, 20);
  if (second) rrect(segX2, 16, w2, 48, 16, cb); else rrect(x0, 16, w1, 48, 16, ca);
  textC(WB24, la, x0 + w1 / 2, 40 - 18, second ? C_MU : C_DARK);
  textC(WB24, lb, segX2 + w2 / 2, 40 - 18, second ? C_DARK : C_MU);
}
static bool tapSeg(int x, int y) {
  int a, b; if (!segPair(scr, a, b) || y >= HEAD_B + 4 || x < segX1 || x >= segX3) return false;
  int to = x < segX2 ? a : b; if (to != scr) { listScroll = 0; pt_beep(880, 25); go(to); }
  return true;
}
static bool hitHome(int x, int y) { return y < HEAD_B + 4 && x < 84; }
static bool hitTuna(int x, int y) { (void)x; (void)y; return false; }   // the header shortcut was replaced by the battery %
static void linkR(const char *t, float y, uint16_t c) { textR(W21, t, WX(224), WY(y + 25) - 16, c); }
static bool inR(int x, int y, float rx, float ry, float rw, float rh) { return x >= WX(rx) && x < WX(rx + rw) && y >= WY(ry) && y < WY(ry + rh); }
static void dkeyOff(int off, char *o) { dayStr(localDay() + off, o); }
// hold-to-talk mic bar at the bottom of งาน / นัด (the bar itself is in the baked shell)
static bool inVoiceBar(int x, int y) { return inR(x, y, 8, 226, 224, 52); }
static void voiceBar() {
  if (!recHeld && !NV.vBusy) return;
  bool ev = scr == SC_SCHED; char b[64];
  int lv = recHeld ? pt_recLevel() : 0;
  uint16_t c = recHeld ? RGB(255, 93, 122) : RGB(90, 96, 140);
  if (recHeld) rrect(WX(8) - lv / 12, WY(228) - lv / 12, WS(224) + lv / 6, WS(48) + lv / 6, WS(14), c, 60);
  rrect(WX(8), WY(228), WS(224), WS(48), WS(14), c);
  if (recHeld) snprintf(b, sizeof b, "ฟังอยู่ %u วิ · ปล่อยเมื่อพูดจบ", (unsigned)(pt_recMs() / 1000));
  else strcpy(b, ev ? "กำลังเพิ่มนัด…" : "กำลังเพิ่มงาน…");
  wTextMidC(WB24, b, 120, 228, 48, 0xFFFF);
}
static int nowMin() { uint32_t ls = localSec(); return (ls / 60) % 1440; }

// ======================= home =======================
static char nextAlarm(char *o) {   // web nextAlarm(): soonest enabled alarm time (ignores days, like the web)
  int cur = nowMin(), best = -1; o[0] = 0;
  for (int i = 0; i < NV.nal; i++) { if (!NV.al[i].on) continue; int m = atoi(NV.al[i].tm) * 60 + atoi(NV.al[i].tm + 3), d = (m - cur + 1440) % 1440; if (best < 0 || d < best) { best = d; strcpy(o, NV.al[i].tm); } }
  return o[0];
}
struct SItem { const char *t, *tm; int ev; };   // ev >= 0: own appointment (deletable), -1: from the linked calendar
static int schedItems(const char *k, SItem *it, int max) {
  int n = 0;
  for (int i = 0; i < NV.nev && n < max; i++) if (!strcmp(NV.ev[i].d, k)) it[n++] = {NV.ev[i].t, NV.ev[i].tm, i};
  for (int i = 0; i < NV.ncal && n < max; i++) if (!strcmp(NV.cal[i].d, k)) it[n++] = {NV.cal[i].t, NV.cal[i].tm, -1};
  for (int a = 1; a < n; a++) for (int c = a; c > 0 && strcmp(it[c - 1].tm, it[c].tm) > 0; c--) { SItem t = it[c]; it[c] = it[c - 1]; it[c - 1] = t; }
  return n;
}
// home: big clock, date, status line, next appointment, 3 big buttons (drawn on the board, background from the render)
#define HM_TILE_Y 270
#define HM_TILE 96
static const int HM_CX[3] = {72, 184, 296};
static void bgFrom(const uint16_t *shell, int y0, int y1) {   // fill rows with the render's edge colour (its gradient, without the old buttons)
  for (int y = y0; y < y1; y++) { uint16_t c = shell[y * 360 + 2]; uint16_t *r = fb + (y + 11) * SW + 4; for (int x = 0; x < 360; x++) r[x] = c; }
}
static void bigTile(int cx, int y, int sz, uint16_t c, const Mask &m, int rad) {
  uint16_t sh = (uint16_t)(((((c >> 11) & 31) * 3 / 5) << 11) | ((((c >> 5) & 63) * 3 / 5) << 5) | ((c & 31) * 3 / 5));
  rrect(cx - sz / 2, y + sz / 14, sz, sz, rad, sh);
  rrect(cx - sz / 2, y, sz, sz, rad, c);
  mask(m, cx - m.w / 2, y + (sz - m.h) / 2, C_DARK);
}
static void drawWHome() {
  blitShell(WS_HOME, 0, 120); bgFrom(WS_HOME, 120, 426);
  uint32_t ls = localSec(); char b[64];
  snprintf(b, sizeof b, "%02d:%02d", (int)(ls / 3600 % 24), (int)(ls / 60 % 60));
  int w = textW(WD105, b), x = 184 - w / 2, y = -2;
  text(WD105, b, x, y + 5, RGB(255, 159, 189), 85);   // pink drop shadow like the web
  text(WD105, b, x, y, 0xFFFF);
  battBadge(356, 26, W21, C_MU);
  int yy, m, d; civil(localDay(), yy, m, d);
  snprintf(b, sizeof b, "%s %d %s", WD[weekday()], d, MON[m - 1]);
  textC(WB28, b, 184, 140, C_SOFT);
  // status line: ✓open  💧x.xล.  ⏰hh:mm  📻n
  int open = 0; for (int i = 0; i < NV.ntodo; i++) if (!NV.todo[i].done) open++;
  struct Bit { const SIcon *ic; char t[16]; } bits[4]; int nb = 0;
  if (open) { bits[nb].ic = &SE_TICK; snprintf(bits[nb].t, 16, "%d", open); nb++; }
  bits[nb].ic = &SE_DROP; snprintf(bits[nb].t, 16, "%.1fล.", NV.waterToday / 1000.0f); nb++;
  char al[8]; if (nextAlarm(al)) { bits[nb].ic = &SE_CLOCK; snprintf(bits[nb].t, 16, "%s", al); nb++; }
  if (NV.wtUnread) { bits[nb].ic = &SE_RADIO; snprintf(bits[nb].t, 16, "%d", NV.wtUnread); nb++; }
  int tw = 0, gap = textW(W21, "  ");
  for (int i = 0; i < nb; i++) tw += (bits[i].ic ? 22 : 0) + textW(W21, bits[i].t) + (i ? gap : 0);
  int bx = 184 - tw / 2, by = 184;
  for (int i = 0; i < nb; i++) {
    if (i) bx += gap;
    if (bits[i].ic) { sicon(*bits[i].ic, bx, by + 6); bx += 22; }
    bx += text(W21, bits[i].t, bx, by, C_DIM);
  }
  // next appointment (own or from the linked calendar) within 2 days
  { char best[140] = ""; int bestKey = 1 << 30; char td[12]; dkeyOff(0, td); int nowm = nowMin();
    for (int off = 0; off <= 1 && !best[0]; off++) {
      char k[12]; dkeyOff(off, k); SItem it[40]; int n = schedItems(k, it, 40);
      for (int i = 0; i < n; i++) {
        int t = it[i].tm[0] ? atoi(it[i].tm) * 60 + atoi(it[i].tm + 3) : -1;
        if (off == 0 && t >= 0 && t < nowm) continue;
        int key = off * 1440 + (t < 0 ? 0 : t);
        if (key < bestKey) { bestKey = key; snprintf(best, sizeof best, "%s%s%s%s", off ? "พรุ่งนี้ " : "", it[i].tm[0] ? it[i].tm : "ทั้งวัน", " ", it[i].t); }
      }
    }
    if (best[0]) {
      char e[140]; ellip(W24, best, 290, e, sizeof e); int w = textW(W24, e) + 20 + 6 + 24;
      int x0 = 184 - w / 2; rrect(x0, 216, w, 44, 22, 0xFFFF, 22);
      sicon(SE_CAL, x0 + 12, 238 - 10); text(W24, e, x0 + 12 + 20 + 6, 238 - 18, C_SOFT);
    }
  }
  static const char *HL[3] = {"ทูน่า", "งาน·นัด", "เมนู"};
  const Mask *HM[3] = {&M2_TUNA_52, &M2_TODO_52, &M2_MENU_52}; uint16_t HC[3] = {APPC[AP_TUNA], APPC[AP_TODO], RGB(207, 214, 255)};
  for (int i = 0; i < 3; i++) { bigTile(HM_CX[i], HM_TILE_Y, HM_TILE, HC[i], *HM[i], 28); textC(WB28, HL[i], HM_CX[i], HM_TILE_Y + HM_TILE + 12, C_TX); }
  if (NV.wtUnread) { int cx = HM_CX[2] + HM_TILE / 2 - 6, cy = HM_TILE_Y + 6; disc(cx, cy, 12, RGB(20, 24, 66)); disc(cx, cy, 9, RGB(255, 93, 122)); }   // unread walkie -> dot on the menu button
}
// page 1: ทูน่า · งาน·นัด · เมนู   (big buttons, .happ i 64px at y 136)
static int mPage = 0;   // carousel menu page
static void tapWHome(int x, int y) {
  for (int i = 0; i < 3; i++) if (x >= HM_CX[i] - 58 && x < HM_CX[i] + 58 && y >= HM_TILE_Y - 10 && y < HM_TILE_Y + HM_TILE + 52) {
    pt_beep(880, 30); listScroll = 0;
    if (i == 0) go(SC_PET); else if (i == 1) { pt_netCmd(NC_SYNC, 0); go(SC_TODO); } else { mPage = 0; go(SC_APPS); }
    return;
  }
}
// menu: one big button per page, ‹ › or swipe (a carousel)
struct MEnt { int to; const char *l; const Mask *ic; uint16_t c; };
#define M_N 9
static const MEnt *ments() {
  static MEnt E[M_N] = {{SC_PET, "ทูน่า", &M2_TUNA_104, 0}, {SC_CHAT, "คุยกัน", &M2_CHAT_104, 0}, {SC_TODO, "งาน·นัด", &M2_TODO_104, 0}, {SC_WATER, "ดื่มน้ำ", &M2_WATER_104, 0},
    {SC_ALARM, "ปลุก·เวลา", &M2_ALARM_104, 0}, {SC_WALKIE, "วอ", &M2_WALKIE_104, 0}, {SC_GAMES, "มินิเกม", &M2_GAME_104, 0}, {SC_FRIENDS, "เพื่อน", &M2_FRIENDS_104, 0}, {SC_SETTINGS, "ตั้งค่า", &M2_GEAR_104, 0}};
  static bool init = false;
  if (!init) { init = true; uint16_t c[M_N] = {APPC[AP_TUNA], APPC[AP_CHAT], APPC[AP_TODO], APPC[AP_WATER], APPC[AP_ALARM], APPC[AP_WALKIE], RGB(255, 159, 67), RGB(195, 155, 255), RGB(207, 214, 255)}; for (int i = 0; i < M_N; i++) E[i].c = c[i]; }
  return E;
}
static void menuGo(int d) { mPage = (mPage + d + M_N) % M_N; pt_beep(990, 15); }
static void drawWApps() {
  blitShell(WS_MENU, 0, 60); bgFrom(WS_MENU, 60, 426);
  const MEnt &e = ments()[mPage];
  bigTile(184, 96, 196, e.c, *e.ic, 48);
  rrect(12, 150, 62, 96, 20, 0xFFFF, 26); mask(M2_LEFT_40, 43 - 20, 198 - 20, C_TX);
  rrect(294, 150, 62, 96, 20, 0xFFFF, 26); mask(M2_RIGHT_40, 325 - 20, 198 - 20, C_TX);
  textC(WB40, e.l, 184, 318, C_TX);
  if (e.to == SC_WALKIE && NV.wtUnread) { disc(184 + 98 - 10, 96 + 10, 14, RGB(20, 24, 66)); disc(184 + 98 - 10, 96 + 10, 11, RGB(255, 93, 122)); }
  int dw = M_N * 22 + 14, dx = 184 - dw / 2;
  for (int i = 0; i < M_N; i++) { int w = i == mPage ? 30 : 12; rrect(dx, 400, w, 12, 6, i == mPage ? RGB(207, 214, 255) : 0xFFFF, i == mPage ? 255 : 70); dx += w + 10; }
  apClock();
}
static void tapWApps(int x, int y) {
  if (y >= 140 && y < 260 && x < 84) { menuGo(-1); return; }
  if (y >= 140 && y < 260 && x >= 284) { menuGo(1); return; }
  if (y >= 86 && y < 360 && x >= 84 && x < 284) {
    pt_beep(880, 30); listScroll = 0;
    int to = ments()[mPage].to;
    if (to == SC_TODO || to == SC_WATER || to == SC_ALARM) pt_netCmd(NC_SYNC, 0);
    if (to == SC_WALKIE) pt_netCmd(NC_WT_CONTACTS, 0);
    if (to == SC_FRIENDS) pt_netCmd(NC_FRIENDS, 0);
    go(to);
  }
}

// ======================= list helpers =======================
#define L_TOP 47.0f        // .alist top (css)
#define L_PITCH 56.0f      // row 50 + gap 6
#define ROW_HC 50.0f
static float listBottomCss = 221;   // set per screen (top of the bottom bar - gap)
static void listClip(const uint16_t *shell) {   // restore shell outside the list area (overflow hidden)
  blitShell(shell, 0, (int)lroundf(L_TOP * 1.5f)); blitShell(shell, (int)lroundf(listBottomCss * 1.5f), 426);
}
static float wListMax(float contentCss) { float h = (contentCss - (listBottomCss - L_TOP)) * 1.5f; return h > 0 ? h : 0; }
static void emptyMsg(const char *s, float top = -1) {   // .aempty: centred, 13px #aeb7f5, line-height 1.5, pre-line
  const char *lines[4]; char buf[160]; strlcpy(buf, s, sizeof buf); int n = 0; char *p = buf;
  while (p && n < 4) { lines[n++] = p; p = strchr(p, '\n'); if (p) *p++ = 0; }
  float lh = 24, h = n * lh, y0 = top >= 0 ? top : (L_TOP + listBottomCss) / 2 - h / 2;
  for (int i = 0; i < n; i++) wTextMidC(W24, lines[i], 120, y0 + i * lh, lh, C_MU);
}

// ======================= todo =======================
static int todoOrder(int *ix) {   // open (by due+tm, then newest) then done, like appTodo()
  int n = 0;
  for (int i = 0; i < NV.ntodo; i++) if (!NV.todo[i].done) ix[n++] = i;
  for (int a = 1; a < n; a++) for (int b = a; b > 0; b--) {
    NetTodo &p = NV.todo[ix[b - 1]], &q = NV.todo[ix[b]]; char k1[20], k2[20];
    snprintf(k1, 20, "%s%s", p.due[0] ? p.due : "9", p.tm[0] ? p.tm : "99"); snprintf(k2, 20, "%s%s", q.due[0] ? q.due : "9", q.tm[0] ? q.tm : "99");
    if (strcmp(k1, k2) > 0) { int t = ix[b]; ix[b] = ix[b - 1]; ix[b - 1] = t; } else break;
  }
  int nOpen = n;
  for (int i = 0; i < NV.ntodo; i++) if (NV.todo[i].done) ix[n++] = i;
  return nOpen | (n << 8);
}
static void fmtD(const char *k, char *o) {   // web fmtD()
  char td[12], tm[12]; dkeyOff(0, td); dkeyOff(1, tm);
  if (!k[0]) o[0] = 0; else if (!strcmp(k, td)) strcpy(o, "วันนี้"); else if (!strcmp(k, tm)) strcpy(o, "พรุ่งนี้"); else sprintf(o, "%d/%d", atoi(k + 8), atoi(k + 5));
}
static void drawWTodo() {
  listBottomCss = 221; blitShell(WS_TODO);
  int ix[24], r = todoOrder(ix), nOpen = r & 255, n = r >> 8, nDone = n - nOpen;
  float sc = listScroll / 1.5f; char b[160], td[12]; dkeyOff(0, td);
  if (!NV.ntodo) emptyMsg(NV.acct == 1 ? "ยังไม่มีงาน\nกดไมค์แล้วพูดได้เลย\nเช่น \"ซื้อนมพรุ่งนี้บ่ายสาม\"" : "ยังไม่มีงาน\nเข้าบัญชีก่อน (ตั้งค่า)\nแล้วงานจากมือถือจะขึ้นที่นี่");
  float y = L_TOP - sc;
  if (NV.ntodo && !nOpen) { wTextMidC(W24, "ทำครบทุกงานแล้ว เก่งมาก!", 120, y + 16, 24, C_MU); y += 16 + 24 + 16 + 6; }
  uint16_t C = APPC[AP_TODO]; int now = nowMin();
  for (int k = 0; k < n; k++, y += L_PITCH) {
    if (y > listBottomCss || y + ROW_HC < L_TOP) continue;
    NetTodo &t = NV.todo[ix[k]]; uint8_t al = t.done ? 115 : 255;
    rrect(WX(8), WY(y), WS(224), WS(ROW_HC), WS(12), 0xFFFF, t.done ? 9 : 20);
    // .ack 28x28 border 2 var(--c), radius 8
    int ax = WX(16), ay = WY(y + 11), as = WS(28);
    if (t.done) { rrect(ax, ay, as, as, WS(8), C, al); mask(MK_CHECK, ax + (as - MK_CHECK.w) / 2, ay + (as - MK_CHECK.h) / 2, C_DARK, al); }
    else { rrect(ax, ay, as, as, WS(8), C); rrect(ax + 3, ay + 3, as - 6, as - 6, WS(6), RGB(30, 34, 84)); }
    float tagW = 0; char tag[64] = "";
    if (t.due[0] && !t.done) {
      char dd[40]; fmtD(t.due, dd);
      if (!strcmp(t.due, td) && t.tm[0]) strcpy(tag, t.tm); else snprintf(tag, sizeof tag, "%s%s%s", dd, t.tm[0] ? " " : "", t.tm);
      tagW = textW(W21, tag) / 1.5f + 14;
    }
    int maxW = WS(224 - 8 - 28 - 9 - 8 - (tagW ? tagW + 9 : 0));
    ellip(W27, t.t, maxW, b, sizeof b);
    int tx = WX(53), tw = wTextMid(W27, b, tx, y, ROW_HC, C_TX, al);
    if (t.done) rect(tx, WY(y + 25) + 1, tw, 2, C_TX, al);
    if (tag[0]) {
      bool late = strcmp(t.due, td) < 0 || (!strcmp(t.due, td) && t.tm[0] && atoi(t.tm) * 60 + atoi(t.tm + 3) < now);
      float tx0 = 232 - 8 - tagW;
      rrect(WX(tx0), WY(y + 25 - 11.1f), WS(tagW), WS(22.2f), WS(7), late ? RGB(255, 125, 99) : 0xFFFF, late ? 51 : 31);
      wTextMid(W21, tag, WX(tx0 + 7), y, ROW_HC, late ? RGB(255, 180, 164) : C_SOFT);
    }
  }
  if (nDone) {   // .achip "ลบงานที่เสร็จ (n)"
    snprintf(b, sizeof b, "ลบงานที่เสร็จ (%d)", nDone); float w = textW(W22R, b) / 1.5f + 28, cy = y + 2;
    if (cy < listBottomCss) { rrect(WX(120 - w / 2), WY(cy), WS(w), WS(33.5f), WS(14), 0xFFFF, 26); wTextMidC(W22R, b, 120, cy, 33.5f, C_SOFT); }
  }
  listClip(WS_TODO); apClock(); voiceBar();
}
static float todoContent() { int ix[24]; int r = todoOrder(ix), n = r >> 8, nd = n - (r & 255); return n * L_PITCH + (nd ? 38 : 0) + ((NV.ntodo && !(r & 255)) ? 62 : 0); }
static void tapWTodo(int x, int y) {
  if (y >= WY(221)) { if (inVoiceBar(x, y) && NV.acct != 1) toast("เข้าบัญชีก่อน แล้วกดค้างที่ปุ่มไมค์แล้วพูดได้เลย"); return; }
  int ix[24], r = todoOrder(ix), nOpen = r & 255, n = r >> 8; float sc = listScroll / 1.5f, yy = L_TOP - sc;
  if (NV.ntodo && !nOpen) yy += 62;
  for (int k = 0; k < n; k++, yy += L_PITCH) if (y >= WY(yy) && y < WY(yy + ROW_HC)) {
    NetTodo &t = NV.todo[ix[k]]; t.done = !t.done; pt_netCmd(NC_TODO, t.id); if (t.done) pt_beep(1175, 80);
    if (t.done) { P.stars++; dirtyFlag = true; }
    return;
  }
  if (n - nOpen && y >= WY(yy + 2) && y < WY(yy + 36)) { pt_netCmd(NC_TODO_CLR, 0); int w = 0; for (int i = 0; i < NV.ntodo; i++) if (!NV.todo[i].done) NV.todo[w++] = NV.todo[i]; NV.ntodo = w; }
}

// ======================= schedule =======================
static int schedOff = 0;   // days from today
static void drawWSched() {
  listBottomCss = 221; blitShell(WS_SCHED);
  char k[12], b[96], lb[96], td[12]; dkeyOff(schedOff, k); dkeyOff(0, td);
  int yy, m, d; civil(localDay() + schedOff, yy, m, d); int wd = (weekday() + schedOff % 7 + 7) % 7;
  snprintf(lb, sizeof lb, "%s %d %s", WD[wd], d, MON[m - 1]);
  int lw = textW(W27, lb), cw = schedOff == 0 ? textW(W21, "วันนี้") + WS(12) : 0, tot = lw + (cw ? cw + WS(6) : 0), x0 = WX(120) - tot / 2;
  if (tot > WS(112)) { snprintf(lb, sizeof lb, "%d %s", d, MON[m - 1]); lw = textW(W27, lb); tot = lw + (cw ? cw + WS(6) : 0); x0 = WX(120) - tot / 2; }
  SItem it[40]; int n = schedItems(k, it, 40);
  float L0 = 102, sc = listScroll / 1.5f;
  if (!n) wTextMidC(W24, "ไม่มีนัด", 120, L0 + 16, 24, C_MU);
  char nowS[6]; uint32_t ls = localSec(); snprintf(nowS, 6, "%02d:%02d", (int)(ls / 3600 % 24), (int)(ls / 60 % 60));
  for (int i = 0; i < n; i++) {
    float y = L0 + i * L_PITCH - sc; if (y > listBottomCss || y + ROW_HC < L0) continue;
    SItem &e = it[i]; bool past = strcmp(k, td) < 0 || (!strcmp(k, td) && e.tm[0] && strcmp(e.tm, nowS) < 0); uint8_t al = past ? 115 : 255;
    rrect(WX(8), WY(y), WS(224), WS(ROW_HC), WS(12), 0xFFFF, past ? 9 : 20);
    int tx = WX(16);
    if (e.tm[0]) tx += wTextMid(WB28, e.tm, tx, y, ROW_HC, APPC[AP_SCHED], al) + WS(9);
    else tx += wTextMid(W21, "ทั้งวัน", tx, y, ROW_HC, APPC[AP_SCHED], al) + WS(9);
    ellip(W27, e.t, WX(184) - tx, b, sizeof b); int ew = wTextMid(W27, b, tx, y, ROW_HC, C_TX, al);
    if (past) rect(tx, WY(y + 25) + 1, ew, 2, C_TX, al);
    if (e.ev >= 0) mask(MK_TRASH, WX(206) - 15, WY(y + 25) - 15, C_DIM, al);
    else sicon(SE_CAL, WX(206) - 10, WY(y + 25) - 10);
  }
  blitShell(WS_SCHED, 0, (int)lroundf(L0 * 1.5f)); blitShell(WS_SCHED, (int)lroundf(listBottomCss * 1.5f), 426);
  wTextMid(W27, lb, x0, 47, 48, C_TX);
  if (cw) { int cx = x0 + lw + WS(6); rrect(cx, WY(71 - 11), cw, WS(22), WS(7), APPC[AP_SCHED]); wTextMid(W21, "วันนี้", cx + WS(6), 47, 48, C_DARK); }
  apClock(); voiceBar();
}
static int schedCount() { char k[12]; dkeyOff(schedOff, k); SItem it[40]; return schedItems(k, it, 40); }
static void tapWSched(int x, int y) {
  if (inR(x, y, 8, 47, 48, 48)) { if (schedOff > -7) schedOff--; listScroll = 0; return; }
  if (inR(x, y, 184, 47, 48, 48)) { if (schedOff < 14) schedOff++; listScroll = 0; return; }
  if (inR(x, y, 62, 47, 116, 48)) { schedOff = 0; listScroll = 0; return; }
  if (y >= WY(221)) { if (inVoiceBar(x, y) && NV.acct != 1) toast("เข้าบัญชีก่อน แล้วกดค้างที่ปุ่มไมค์แล้วพูดได้เลย"); return; }
  if (x < WX(184)) return;
  char k[12]; dkeyOff(schedOff, k); SItem it[40]; int n = schedItems(k, it, 40);
  float sc = listScroll / 1.5f;
  for (int i = 0; i < n; i++) { float yy = 102 + i * L_PITCH - sc; if (y >= WY(yy) && y < WY(yy + ROW_HC)) {
    if (it[i].ev < 0) { toast("นัดจากปฏิทิน แก้ได้ในปฏิทินมือถือ"); return; }
    int j0 = it[i].ev; pt_netCmd(NC_EV_DEL, NV.ev[j0].id); for (int j = j0; j < NV.nev - 1; j++) NV.ev[j] = NV.ev[j + 1]; NV.nev--; pt_beep(660, 60); return; } }
}

// ======================= water =======================
static const int CUPS[4] = {150, 250, 350, 500};
static void drawWWater() {
  blitShell(WS_WATER);
  int v = NV.waterToday, g = NV.waterGoal > 0 ? NV.waterGoal : 2000, cup = NV.waterCup > 0 ? NV.waterCup : 250; char b[48];
  float pc = v >= g ? 1 : (float)v / g;
  // cup fill: inside of .acup [14,57.2,56,64] (border 3, no top border, radius 0 0 14 14)
  { float ix = 17, iw = 50, ib = 118.2f, ih = 61 * pc; int x0 = WX(ix), x1 = WX(ix + iw), y1 = WY(ib), y0 = WY(ib - ih), rad = WS(11);
    for (int y = y0; y < y1; y++) { float t = (float)(y - WY(57)) / (y1 - WY(57)); uint16_t c = RGB(95 - (int)(48 * t), 211 - (int)(68 * t), 255 - (int)(31 * t));
      int dy = y1 - 1 - y, in = dy < rad ? rad - (int)sqrtf((float)(rad * rad - (rad - dy) * (rad - dy))) : 0; rect(x0 + in, y, x1 - x0 - 2 * in, 1, c); } }
  snprintf(b, sizeof b, "%d", v); text(WD54, b, WX(82), WY(53) + (int)lroundf((54 - 1.511f * 54) / 2), 0xFFFF);
  snprintf(b, sizeof b, "จาก %d มล.", g); wTextMid(W21, b, WX(82), 89, 18.2f, C_MU);
  if (v >= g) wTextMid(W21, "ครบแล้ว เยี่ยม!", WX(82), 107.2f, 18.2f, RGB(143, 224, 168)); else { snprintf(b, sizeof b, "อีก %d มล.", g - v); wTextMid(W21, b, WX(82), 107.2f, 18.2f, C_MU); }
  snprintf(b, sizeof b, "+%d", cup); wTextMidC(WB30, b, 8 + 41, 132.4f, 50, C_DARK);
  wTextMidC(W25, "แก้ว", 96 + 41, 132.4f + 25 - 18.7f, 18.7f, C_TX); snprintf(b, sizeof b, "%d", cup); wTextMidC(W25, b, 96 + 41, 132.4f + 25, 18.7f, C_TX);
  // 7-day chart: columns [12 + i*31.57, 189.4, 26.6, 31.6], bar bottom 202.1, label 204.1 (13px)
  int wd0 = weekday();
  for (int i = 0; i < 7; i++) {
    int dv = NV.wlog[i]; float cx = 12 + i * 31.57f, h = dv * 100 / g; if (h < 4) h = 4; if (h > 100) h = 100;
    float bh = 0.316f * h, bx = cx + (26.6f - 18.6f) / 2, bb = 202.1f;
    rrect(WX(bx), WY(bb - bh), WS(18.6f), WY(bb) - WY(bb - bh), WS(3), dv >= g ? APPC[AP_WATER] : RGB(58, 74, 154));
    rect(WX(bx), WY(bb) - WS(3) / 2, WS(18.6f), WS(3) / 2, dv >= g ? APPC[AP_WATER] : RGB(58, 74, 154));
    wTextMidC(W20, TH_D[(wd0 - 6 + i + 14) % 7], cx + 13.3f, 204.1f, 16.9f, i == 6 ? 0xFFFF : C_DIM);
  }
  snprintf(b, sizeof b, "เป้า %g ลิตร", g / 1000.0); wTextMidC(W25, b, 120, 228, 48, C_TX);
  apClock();
}
static void tapWWater(int x, int y) {
  int g = NV.waterGoal > 0 ? NV.waterGoal : 2000, cup = NV.waterCup > 0 ? NV.waterCup : 250;
  if (inR(x, y, 8, 132.4f, 82, 50)) {
    int before = NV.waterToday; NV.waterToday += cup; NV.wlog[6] = NV.waterToday; pt_netCmd(NC_WATER, "1");
    if (NV.waterToday >= g && before < g) { pt_beep(1047, 120); pt_beep(1319, 200); toast("ดื่มน้ำครบเป้าหมายวันนี้แล้ว!"); P.stars++; dirtyFlag = true; } else pt_beep(880, 60);
    return;
  }
  if (inR(x, y, 96, 132.4f, 82, 50)) { int i = 0; while (i < 4 && CUPS[i] != cup) i++; NV.waterCup = CUPS[(i + 1) % 4]; char a[8]; snprintf(a, 8, "%d", NV.waterCup); pt_netCmd(NC_CUP, a); return; }
  if (inR(x, y, 184, 132.4f, 48, 48)) { NV.waterToday = NV.waterToday > cup ? NV.waterToday - cup : 0; NV.wlog[6] = NV.waterToday; pt_netCmd(NC_WATER, "-1"); return; }
  if (inR(x, y, 8, 228, 48, 48)) { NV.waterGoal = g - 250 < 500 ? 500 : g - 250; pt_netCmd(NC_GOAL, "-250"); return; }
  if (inR(x, y, 184, 228, 48, 48)) { NV.waterGoal = g + 250 > 6000 ? 6000 : g + 250; pt_netCmd(NC_GOAL, "250"); return; }
}

// ======================= alarm =======================
static void daysTxt(uint8_t m, char *o) {
  if (m == 0x7F) { strcpy(o, "ทุกวัน"); return; } if (m == 0x3E) { strcpy(o, "จันทร์–ศุกร์"); return; } if (m == 0x41) { strcpy(o, "เสาร์–อาทิตย์"); return; }
  o[0] = 0; for (int i = 0; i < 7; i++) if (m >> i & 1) { if (o[0]) strcat(o, " "); strcat(o, TH_D[i]); }
}
static int alOrder(int *ix) { int n = NV.nal; for (int i = 0; i < n; i++) ix[i] = i; for (int a = 1; a < n; a++) for (int c = a; c > 0 && strcmp(NV.al[ix[c - 1]].tm, NV.al[ix[c]].tm) > 0; c--) { int t = ix[c]; ix[c] = ix[c - 1]; ix[c - 1] = t; } return n; }
static void drawWAlarm() {
  listBottomCss = 221; blitShell(WS_ALARM);
  int ix[12], n = alOrder(ix); float sc = listScroll / 1.5f; char b[96], d[48];
  if (!n) emptyMsg("ยังไม่ได้ตั้งปลุก\nพูดว่า \"ปลุกหกโมงครึ่ง\"\nหรือกด +");
  for (int i = 0; i < n; i++) {
    float y = L_TOP + i * 71.4f - sc; if (y > listBottomCss || y + 65.4f < L_TOP) continue;
    NetAl &a = NV.al[ix[i]]; uint8_t al = a.on ? 255 : 128;
    rrect(WX(8), WY(y), WS(224), WS(65.4f), WS(12), 0xFFFF, a.on ? 20 : 10);
    text(WD48, a.tm, WX(18), WY(y + 6) + (int)lroundf((32 * 1.1f - 1.511f * 32) * 0.75f), 0xFFFF, al);
    daysTxt(a.days, d); snprintf(b, sizeof b, "%s%s%s", a.l, a.l[0] ? " · " : "", d); char e[96]; ellip(W21, b, WS(146), e, sizeof e);
    wText(W21, e, 18, y + 41.2f, 14, 1.3f, C_MU, al);
    // switch 50x28
    int sx = WX(172), sy = WY(y + 18.7f), sw = WS(50), sh = WS(28);
    rrect(sx, sy, sw, sh, sh / 2, a.on ? APPC[AP_ALARM] : RGB(58, 65, 128), al);
    disc(sx + WS(a.on ? 25 + 11 : 3 + 11), sy + sh / 2, WS(11), a.on ? 0xFFFF : C_SOFT, al);
  }
  listClip(WS_ALARM); apClock();
}
static int aeH = 7, aeM = 0; static uint8_t aeDays = 0x7F; static char aeId[20] = "";
static void openAlEdit(int i) {
  if (i < 0) { aeId[0] = 0; aeH = 7; aeM = 0; aeDays = 0x7F; }
  else { NetAl &a = NV.al[i]; strlcpy(aeId, a.id, sizeof aeId); aeH = atoi(a.tm); aeM = atoi(a.tm + 3); aeDays = a.days ? a.days : 0x7F; }
  go(SC_ALEDIT);
}
static void tapWAlarm(int x, int y) {
  if (y >= WY(221)) { if (inR(x, y, 184, 228, 48, 48)) openAlEdit(-1); else if (inR(x, y, 8, 228, 170, 48)) toast("ตั้งปลุกด้วยเสียงในมือถือ หรือกด +"); return; }
  int ix[12], n = alOrder(ix); float sc = listScroll / 1.5f;
  for (int i = 0; i < n; i++) { float yy = L_TOP + i * 71.4f - sc; if (y >= WY(yy) && y < WY(yy + 65.4f)) {
    NetAl &a = NV.al[ix[i]];
    if (x >= WX(166)) { a.on = !a.on; pt_netCmd(NC_AL_TOG, a.id); pt_beep(a.on ? 988 : 660, 50); } else openAlEdit(ix[i]);
    return; } }
}
static void drawWAlEdit() {
  bool ex = aeId[0]; blitShell(ex ? WS_ALARMED2 : WS_ALARMED); char b[8];
  snprintf(b, 8, "%02d", aeH); { int w = textW(WD69, b); text(WD69, b, WX(55.9f + 25.4f) - w / 2, WY(89.5f) + (int)lroundf((69 - 1.511f * 69) / 2), 0xFFFF); }
  snprintf(b, 8, "%02d", aeM); { int w = textW(WD69, b); text(WD69, b, WX(133.3f + 25.4f) - w / 2, WY(89.5f) + (int)lroundf((69 - 1.511f * 69) / 2), 0xFFFF); }
  for (int i = 0; i < 7; i++) {
    float bx = 8 + i * 32.43f; bool on = aeDays >> i & 1;
    if (on) rrect(WX(bx), WY(185), WS(29.4f), WS(36), WS(9), RGB(255, 209, 102), 72);
    wTextMidC(W22R, TH_D[i], bx + 14.7f, 185, 36, on ? RGB(255, 209, 102) : C_DIM);
  }
  apClock();
}
static void tapWAlEdit(int x, int y) {
  bool ex = aeId[0];
  if (inR(x, y, 56, 44, 50, 46)) { aeH = (aeH + 1) % 24; return; }
  if (inR(x, y, 56, 134, 50, 46)) { aeH = (aeH + 23) % 24; return; }
  if (inR(x, y, 134, 44, 50, 46)) { aeM = (aeM + 5) % 60; return; }
  if (inR(x, y, 134, 134, 50, 46)) { aeM = (aeM + 55) % 60; return; }
  for (int i = 0; i < 7; i++) if (inR(x, y, 8 + i * 32.43f, 185, 29.4f, 36)) { uint8_t m = aeDays ^ (1 << i); if (m) aeDays = m; return; }
  if (ex && inR(x, y, 8, 228, 48, 48)) { pt_netCmd(NC_AL_DEL, aeId); for (int i = 0; i < NV.nal; i++) if (!strcmp(NV.al[i].id, aeId)) { NV.al[i] = NV.al[--NV.nal]; break; } go(SC_ALARM); return; }
  bool cancel = ex ? inR(x, y, 62, 228, 82, 48) : inR(x, y, 8, 228, 109, 48), save = ex ? inR(x, y, 150, 228, 82, 48) : inR(x, y, 123, 228, 109, 48);
  if (cancel) { go(SC_ALARM); return; }
  if (save) {
    char a[64], tm[6]; snprintf(tm, 6, "%02d:%02d", aeH, aeM); snprintf(a, sizeof a, "%s|%s|%d", aeId, tm, aeDays); pt_netCmd(NC_AL_SAVE, a);
    int i = 0; if (ex) { while (i < NV.nal && strcmp(NV.al[i].id, aeId)) i++; } else i = NV.nal;
    if (i < 12) { if (i == NV.nal) { NV.nal++; memset(&NV.al[i], 0, sizeof NV.al[i]); snprintf(NV.al[i].id, 20, "tmp%u", (unsigned)pt_ms()); } strcpy(NV.al[i].tm, tm); NV.al[i].days = aeDays; NV.al[i].on = 1; }
    char t[40]; snprintf(t, sizeof t, "ตั้งปลุก %s", tm); toast(t); go(SC_ALARM);
  }
}
// cloud alarms ring like the web
static bool useCloudAlarms() { return NV.acct == 1 || NV.nal > 0; }
static void cloudAlarmsCheck() {
  uint32_t ls = localSec(); int h = (ls / 3600) % 24, m = (ls / 60) % 60, wd = weekday(); static int lastKey = -1;
  for (int i = 0; i < NV.nal; i++) {
    NetAl &a = NV.al[i]; if (!a.on || !(a.days >> wd & 1) || atoi(a.tm) != h || atoi(a.tm + 3) != m) continue;
    int key = (int)(localDay() % 1000) * 1440 + h * 60 + m; if (key == lastKey) continue; lastKey = key;
    char b[64]; snprintf(b, sizeof b, "⏰ %s%s%s", a.tm, a.l[0] ? " " : "", a.l); startRing(b);
  }
}

// ======================= timer (web TM) =======================
static struct { uint8_t cd, run; uint32_t t0, acc, cdEnd, cdDur = 300, cdLeft = 300; uint32_t laps[30]; int nl; } TM;
static uint32_t swMs() { return TM.acc + (TM.run && !TM.cd ? pt_ms() - TM.t0 : 0); }
static uint32_t cdMs() { return TM.run ? (TM.cdEnd > pt_ms() ? TM.cdEnd - pt_ms() : 0) : TM.cdLeft * 1000; }
static void fmtT(uint32_t ms, bool cs, char *o) { uint32_t s = ms / 1000, h = s / 3600, m = s / 60 % 60, ss = s % 60;
  if (h) sprintf(o, "%u:%02u:%02u", (unsigned)h, (unsigned)m, (unsigned)ss); else sprintf(o, "%02u:%02u", (unsigned)m, (unsigned)ss);
  if (cs) sprintf(o + strlen(o), ".%u", (unsigned)(ms % 1000 / 100)); }
static void webTimerTick() { if (TM.cd && TM.run && cdMs() == 0) { TM.run = 0; TM.cdLeft = TM.cdDur; startRing("⏱ หมดเวลาแล้ว!"); } }
static void drawWTimer() {
  blitShell(TM.cd ? WS_TIMER_CD : WS_TIMER_SW); char b[24];
  for (int i = 0; i < 2; i++) { bool on = TM.cd == i; if (on) rrect(WX(11 + i * 109), WY(50), WS(109), WS(38), WS(9), APPC[AP_TIMER]);
    wTextMidC(on ? WB24 : W24, i ? "นับถอยหลัง" : "จับเวลา", 11 + i * 109 + 54.5f, 50, 38, on ? C_DARK : C_MU); }
  if (TM.cd) fmtT(cdMs(), false, b); else fmtT(swMs(), true, b);
  { float top = 98, h = TM.cd ? 72.8f : 94; int w = textW(WD84, b); text(WD84, b, WX(120) - w / 2, WY(top + h / 2) - (int)lroundf(84 * 1.511f / 2), 0xFFFF); }
  float by = TM.cd ? 232.8f : 226;
  if (TM.cd) {
    static const int PRE[4] = {1, 3, 5, 10};
    for (int i = 0; i < 4; i++) { bool on = TM.cdDur == (uint32_t)PRE[i] * 60; float bx = 62 + i * 30;
      if (on) rrect(WX(bx), WY(177.8f), WS(26), WS(48), WS(12), APPC[AP_TIMER]);
      snprintf(b, sizeof b, "%d", PRE[i]); wTextMidC(WD30, b, bx + 13, 177.8f, 48, on ? C_DARK : C_TX); }
  } else {
    for (int i = 0; i < 1 && i < TM.nl; i++) { char t[24], l[40]; fmtT(TM.laps[i], true, t); snprintf(l, sizeof l, "รอบ %d  %s", TM.nl - i, t); wTextMidC(WB22, l, 120, 199, 20, C_MU); }
  }
  wTextMidC(WB30, TM.run ? "หยุด" : "เริ่ม", 123 + 54.5f, by, 50, C_DARK);
  wTextMidC(W30, !TM.cd && TM.run ? "รอบ" : "รีเซ็ต", 8 + 54.5f, by, 50, C_TX);
  apClock();
}
static void tapWTimer(int x, int y) {
  float by = TM.cd ? 232.8f : 226;
  for (int i = 0; i < 2; i++) if (inR(x, y, 11 + i * 109, 47, 109, 44)) { if (TM.run) { toast("หยุดก่อนแล้วค่อยสลับ"); return; } TM.cd = i; return; }
  if (TM.cd) {
    static const int PRE[4] = {1, 3, 5, 10};
    for (int i = 0; i < 4; i++) if (inR(x, y, 60 + i * 30, 177.8f, 30, 48)) { if (TM.run) return; TM.cdDur = TM.cdLeft = PRE[i] * 60; return; }
    if (inR(x, y, 8, 177.8f, 48, 48)) { if (TM.run) return; TM.cdDur = TM.cdDur > 120 ? TM.cdDur - 60 : 60; TM.cdLeft = TM.cdDur; return; }
    if (inR(x, y, 184, 177.8f, 48, 48)) { if (TM.run) return; TM.cdDur = TM.cdDur + 60 > 36000 ? 36000 : TM.cdDur + 60; TM.cdLeft = TM.cdDur; return; }
  }
  if (inR(x, y, 123, by, 109, 50)) {
    if (!TM.cd) { if (TM.run) { TM.acc = swMs(); TM.run = 0; } else { TM.t0 = pt_ms(); TM.run = 1; } }
    else { if (TM.run) { TM.cdLeft = (cdMs() + 500) / 1000; TM.run = 0; } else { if (!TM.cdLeft) TM.cdLeft = TM.cdDur; TM.cdEnd = pt_ms() + TM.cdLeft * 1000; TM.run = 1; } }
    pt_beep(880, 40); return;
  }
  if (inR(x, y, 8, by, 109, 50)) {
    if (!TM.cd) { if (TM.run) { memmove(TM.laps + 1, TM.laps, 29 * 4); TM.laps[0] = swMs(); if (TM.nl < 30) TM.nl++; } else { TM.acc = 0; TM.nl = 0; } }
    else { TM.run = 0; TM.cdLeft = TM.cdDur; }
    return;
  }
}

// ======================= dispatch =======================
// ======================= Wi-Fi + account set-up on the board (keyboard) =======================
enum { KB_WIFI, KB_USER, KB_PIN };
static uint8_t kbMode = KB_WIFI, kbShift = 0, kbSym = 0, kbShow = 1, kbPage = 0; static char kbBuf[72] = "", kbSsid[33] = "", kbUser[24] = "";
static uint32_t kbMsgSeen = 0;
static void openWifi() { listScroll = 0; pt_netCmd(NC_SCAN, 0); go(SC_WIFI); }
static int8_t kbGroup = -1;
static void openKb(int mode) { kbGroup = -1; kbMode = mode; kbBuf[0] = 0; kbShift = 0; kbSym = 0; kbPage = 0; kbShow = mode != KB_PIN; go(SC_KB); }
static void openLogin() { if (NV.wifi != 2) { toast("ต่อ Wi-Fi ก่อนนะ"); openWifi(); return; } openKb(KB_USER); }
static void bars(int x, int y, int rssi, uint16_t c) {   // 4 signal bars
  int lv = rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1;
  for (int i = 0; i < 4; i++) { int h = 6 + i * 5; rrect(x + i * 8, y + 22 - h, 6, h, 2, i < lv ? c : RGB(58, 65, 128)); }
}
static void lockIcon(int x, int y, uint16_t c) { rrect(x, y + 8, 16, 12, 3, c); for (int k = 0; k < 2; k++) { rect(x + 3 + k, y + 1, 2, 8, c); rect(x + 11 + k, y + 1, 2, 8, c); } rect(x + 3, y, 11, 2, c); }
static void drawWWifi() {
  listBottomCss = 278; blitShell(WS_SETTINGS);
  float sc = listScroll / 1.5f; char b[96];
  float y = L_TOP + 2 - sc;
  // status row
  rrect(WX(8), WY(y), WS(224), WS(ROW_HC), WS(12), 0xFFFF, 20);
  const char *st = NV.setupBusy ? NV.portalMsg : NV.scanning ? "กำลังค้นหา Wi-Fi…" : NV.portalMsg[0] ? NV.portalMsg : NV.wifi == 2 ? "เชื่อมต่ออยู่" : "เลือก Wi-Fi แล้วใส่รหัส";
  char e[96]; ellip(W21, st, WS(140), e, sizeof e); wTextMid(W21, e, WX(16), y, ROW_HC, NV.wifi == 3 && !NV.setupBusy ? RGB(255, 180, 164) : C_SOFT);
  linkR("ค้นหาใหม่ ›", y, APPC[AP_SCHED]);
  y += L_PITCH + 4;
  for (int i = 0; i < NV.nap; i++, y += L_PITCH) {
    if (y > listBottomCss || y + ROW_HC < L_TOP) continue;
    NetAP &a = NV.ap[i]; bool cur = NV.wifi == 2 && !strcmp(a.ssid, NV.ssid);
    rrect(WX(8), WY(y), WS(224), WS(ROW_HC), WS(12), cur ? RGB(143, 224, 168) : 0xFFFF, cur ? 40 : 20);
    ellip(W27, a.ssid, WS(146), b, sizeof b);
    bool saved = false; for (int k = 0; k < NV.nknown; k++) if (!strcmp(NV.known[k], a.ssid)) saved = true;
    if (cur) { wText(W27, b, 16, y + 3, 18, 1.25f, C_TX); wText(W21, "ต่ออยู่ · จำรหัสแล้ว", 16, y + 27, 14, 1.25f, RGB(143, 224, 168)); }
    else if (saved) { wText(W27, b, 16, y + 3, 18, 1.25f, C_TX); wText(W21, "จำรหัสไว้แล้ว · แตะเพื่อต่อ", 16, y + 27, 14, 1.25f, C_MU); }
    else wTextMid(W27, b, WX(16), y, ROW_HC, C_TX);
    if (a.lock) lockIcon(WX(172), WY(y + 25) - 10, C_MU);
    bars(WX(192), WY(y + 25) - 13, a.rssi, C_TX);
  }
  if (!NV.nap && !NV.scanning && !NV.portalMsg[0]) wTextMidC(W24, "ไม่พบ Wi-Fi · แตะค้นหาใหม่", 120, y + 10, 24, C_MU);
  listClip(WS_SETTINGS); apClock();
}
static void tapWWifi(int x, int y) {
  float sc = listScroll / 1.5f, yy = L_TOP + 2 - sc;
  if (y >= WY(yy) && y < WY(yy + ROW_HC)) { if (!NV.scanning && !NV.setupBusy) { NV.portalMsg[0] = 0; pt_netCmd(NC_SCAN, 0); NV.scanning = 1; } return; }
  yy += L_PITCH + 4;
  for (int i = 0; i < NV.nap; i++, yy += L_PITCH) if (y >= WY(yy) && y < WY(yy + ROW_HC) && y >= WY(L_TOP)) {
    if (NV.setupBusy) return;
    strlcpy(kbSsid, NV.ap[i].ssid, sizeof kbSsid);
    if (!NV.ap[i].lock) { char a[64]; snprintf(a, sizeof a, "%s\x1f", kbSsid); pt_netCmd(NC_WIFI_SET, a); NV.setupBusy = 1; return; }
    for (int k = 0; k < NV.nknown; k++) if (!strcmp(NV.known[k], kbSsid)) {   // password remembered: connect with it (\x01 = use the saved one)
      char a[64]; snprintf(a, sizeof a, "%s\x1f\x01", kbSsid); pt_netCmd(NC_WIFI_SET, a); NV.setupBusy = 1; strcpy(NV.portalMsg, "กำลังต่อ…"); return;
    }
    openKb(KB_WIFI); return;
  }
}
// keyboard for a small screen: 3 tabs (abc / 123 / #+=), 3x3 big group keys; tap a group -> its 3-4 letters as huge keys
static const char *KG_LET[9] = {"abc", "def", "ghi", "jkl", "mno", "pqrs", "tuv", "wxyz", ".-_@"};
static const char *KG_SYM[9] = {".-_@", "!?#", "$%&", "*+=", "/\\|", "()[]", "{}<>", ":;'\"", ",`~^"};
static const char *KB_TABS[3] = {"abc", "123", "#+="};
#define KT_Y 146
#define KG_Y0 196
#define KG_H 62
#define KB_Y 388
static void kbKey(int x, int y, int w, int h, const char *lab, uint16_t bg, uint8_t al, uint16_t fg, const Font &f) {
  rrect(x + 2, y + 2, w - 4, h - 4, 14, bg, al); int tw = textW(f, lab); text(f, lab, x + w / 2 - tw / 2, y + h / 2 - (int)(f.size * 0.76f), fg);
}
static const char *kbGroupStr(int g) { return kbPage == 2 ? KG_SYM[g] : KG_LET[g]; }
static void drawKb() {
  blitShell(WS_SETTINGS, 0, 64); rect(4, 75, 360, 362, RGB(17, 20, 56));
  const char *title = kbMode == KB_WIFI ? "รหัส Wi-Fi" : kbMode == KB_USER ? "ชื่อผู้ใช้ (เหมือนในเว็บ)" : "PIN 8 หลัก";
  char b[96]; if (kbMode == KB_WIFI) snprintf(b, sizeof b, "%s · %s", title, kbSsid); else strlcpy(b, title, sizeof b);
  char e[96]; ellip(W21, b, 330, e, sizeof e); text(W21, e, 16, 74, C_MU);
  // field
  rrect(10, 98, 348, 44, 14, 0xFFFF, 26);
  int n = strlen(kbBuf), tw, tx;
  if (kbShow) { tw = textW(WB25, kbBuf); tx = tw > 240 ? 22 - (tw - 240) : 22; text(WB25, kbBuf, tx, 101, C_TX); }
  else { int slots = kbMode == KB_PIN ? 8 : n; tx = 32; for (int i = 0; i < slots && i < 18; i++) { if (i < n) disc(tx + i * 28, 120, 9, C_TX); else disc(tx + i * 28, 120, 4, C_DIM); } tw = n ? n * 28 - 16 : -8; }
  if ((pt_ms() / 500) & 1) rect(tx + tw + 3, 105, 3, 30, APPC[AP_TUNA]);
  if (kbMode != KB_PIN) { rrect(282, 102, 72, 36, 12, 0xFFFF, 34); textC(W21, kbShow ? "ซ่อน" : "ดู", 318, 104, C_SOFT); }
  if (kbMode == KB_PIN) {   // number pad 3x4
    static const char *P[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "ลบ", "0", "ตกลง"};
    for (int i = 0; i < 12; i++) {
      int x = 10 + (i % 3) * 116, y = 152 + (i / 3) * 71; bool ok = i == 11, wd = ok || i == 9;
      rrect(x, y, 110, 65, 16, ok ? APPC[AP_TODO] : 0xFFFF, ok ? 255 : 26);
      int w = textW(wd ? WB25 : WD39, P[i]); text(wd ? WB25 : WD39, P[i], x + 55 - w / 2, y + (wd ? 13 : 5), ok ? C_DARK : C_TX);
    }
    apClock(); return;
  }
  if (kbMode == KB_USER && kbPage == 2) kbPage = 0;
  for (int i = 0; i < 3; i++) { bool on = kbPage == i, dis = kbMode == KB_USER && i == 2; kbKey(10 + i * 116, KT_Y, 116, 44, KB_TABS[i], on ? APPC[AP_SCHED] : 0xFFFF, on ? 255 : dis ? 10 : 22, on ? C_DARK : C_MU, WB24); }
  if (kbPage == 1) {   // digits 1-9 (0 sits bottom-left)
    for (int i = 0; i < 9; i++) { char lab[2] = {(char)('1' + i), 0}; kbKey(10 + (i % 3) * 116, KG_Y0 + (i / 3) * KG_H, 116, KG_H, lab, 0xFFFF, 26, C_TX, WD39); }
  } else if (kbGroup < 0) {
    for (int i = 0; i < 9; i++) { char lab[8]; strlcpy(lab, kbGroupStr(i), sizeof lab); if (kbShift) for (char *q = lab; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
      kbKey(10 + (i % 3) * 116, KG_Y0 + (i / 3) * KG_H, 116, KG_H, lab, 0xFFFF, 26, C_TX, WB28); }
  } else {   // one group open: its characters as huge keys
    const char *g = kbGroupStr(kbGroup); int k = strlen(g), cols = k == 4 ? 2 : 3, rows = k == 4 ? 2 : 1, kw = 348 / cols, kh = 3 * KG_H / rows;
    for (int i = 0; i < k; i++) { char lab[2] = {g[i], 0}; if (kbShift && lab[0] >= 'a' && lab[0] <= 'z') lab[0] -= 32;
      kbKey(10 + (i % cols) * kw, KG_Y0 + (i / cols) * kh, kw, kh, lab, APPC[AP_SCHED], 255, C_DARK, WB40); }
  }
  if (kbPage == 1) kbKey(10, KB_Y, 70, 50, "0", 0xFFFF, 40, C_TX, WB28);
  else kbKey(10, KB_Y, 70, 50, kbShift ? "A" : "Aa", kbShift ? APPC[AP_TUNA] : 0xFFFF, kbShift ? 255 : 40, kbShift ? C_DARK : C_TX, WB24);
  kbKey(80, KB_Y, 104, 50, kbGroup >= 0 ? "‹ กลับ" : "เว้นวรรค", 0xFFFF, 26, C_TX, WB24);
  kbKey(184, KB_Y, 76, 50, "ลบ", 0xFFFF, 40, C_TX, WB24);
  kbKey(260, KB_Y, 98, 50, "ตกลง", APPC[AP_TODO], 255, C_DARK, WB24);
  apClock();
}
static void kbAdd(char c) { int n = strlen(kbBuf); int max = kbMode == KB_PIN ? 8 : kbMode == KB_USER ? 16 : 63; if (n < max) { kbBuf[n] = c; kbBuf[n + 1] = 0; } }
static void kbDel() { int n = strlen(kbBuf); if (n) kbBuf[n - 1] = 0; }
static void kbOk() {
  if (kbMode == KB_WIFI) { char a[128]; snprintf(a, sizeof a, "%s\x1f%s", kbSsid, kbBuf); pt_netCmd(NC_WIFI_SET, a); NV.setupBusy = 1; strcpy(NV.portalMsg, "กำลังต่อ…"); go(SC_WIFI); return; }
  if (kbMode == KB_USER) { if (strlen(kbBuf) < 3) { toast("ชื่อผู้ใช้ 3–16 ตัว"); return; } strlcpy(kbUser, kbBuf, sizeof kbUser); openKb(KB_PIN); return; }
  if (strlen(kbBuf) != 8) { toast("PIN ต้องมี 8 หลัก"); return; }
  char a[64]; snprintf(a, sizeof a, "%s\x1f%s", kbUser, kbBuf); pt_netCmd(NC_LOGIN, a); NV.setupBusy = 1; strcpy(NV.portalMsg, "กำลังเข้าบัญชี…"); listScroll = 0; go(SC_SETTINGS); toast("กำลังเข้าบัญชี…");
}
static void tapKb(int x, int y) {
  if (y < 72) { go(kbMode == KB_WIFI ? SC_WIFI : SC_SETTINGS); return; }
  if (kbMode != KB_PIN && x >= 282 && y >= 96 && y < 140) { kbShow ^= 1; return; }
  if (kbMode == KB_PIN) {
    if (y < 150) return; int c = (x - 10) / 116, r = (y - 150) / 71; if (c < 0 || c > 2 || r > 3) return; int i = r * 3 + c;
    pt_beep(1200, 10);
    if (i == 9) kbDel(); else if (i == 11) kbOk(); else kbAdd(i == 10 ? '0' : '1' + i);
    return;
  }
  if (y >= KT_Y && y < KT_Y + 44) { int i = (x - 10) / 116; if (i >= 0 && i < 3 && !(kbMode == KB_USER && i == 2)) { kbPage = i; kbGroup = -1; } return; }
  auto addc = [](char ch) {
    if (kbShift && ch >= 'a' && ch <= 'z') ch -= 32;
    if (kbMode == KB_USER && !((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '.' || ch == '-')) { toast("ชื่อผู้ใช้ใช้ได้แค่ a-z 0-9 . _ -"); return; }
    pt_beep(1200, 10); kbAdd(ch);
  };
  if (y >= KB_Y) {
    if (x < 80) { if (kbPage == 1) addc('0'); else { kbShift ^= 1; pt_beep(1200, 10); } }
    else if (x < 184) { if (kbGroup >= 0) kbGroup = -1; else addc(' '); }
    else if (x < 260) { pt_beep(1200, 10); kbDel(); }
    else { pt_beep(1200, 10); kbOk(); }
    return;
  }
  if (y < KG_Y0 || y >= KG_Y0 + 3 * KG_H) return;
  if (kbPage == 1) { int c = (x - 10) / 116, r = (y - KG_Y0) / KG_H; if (c >= 0 && c < 3) addc('1' + r * 3 + c); return; }
  if (kbGroup < 0) { int c = (x - 10) / 116, r = (y - KG_Y0) / KG_H; if (c >= 0 && c < 3) { kbGroup = r * 3 + c; pt_beep(1100, 10); } return; }
  const char *g = kbGroupStr(kbGroup); int k = strlen(g), cols = k == 4 ? 2 : 3, rows = k == 4 ? 2 : 1, kw = 348 / cols, kh = 3 * KG_H / rows;
  int c = (x - 10) / kw, r = (y - KG_Y0) / kh, i = r * cols + c;
  if (c >= 0 && c < cols && i < k) { addc(g[i]); kbGroup = -1; }
}

// ======================= settings (web style) =======================
enum { SR_HEAD, SR_VOL, SR_TAP, SR_BRI, SR_OFF, SR_NWT, SR_NREM, SR_NTASK, SR_VIB, SR_WIFI, SR_SYNC, SR_BATT, SR_ACCT, SR_VER, SR_DIAG, SR_LEAD, SR_CRING, SR_CAL, SR_OTA, SR_LOCK };
struct SRow { uint8_t k; const char *t; };
static const SRow SROWS[] = {
  {SR_HEAD, "เสียง"}, {SR_VOL, "เสียง"}, {SR_TAP, "เสียงตอนแตะ"},
  {SR_HEAD, "แสง"}, {SR_BRI, "ความสว่าง"}, {SR_OFF, "จอดับหลัง"}, {SR_LOCK, "ล็อกจอเลย"},
  {SR_HEAD, "แจ้งเตือน"}, {SR_NWT, "ข้อความวอ"}, {SR_NREM, "เตือนนัด"}, {SR_LEAD, "เตือนก่อน"}, {SR_CRING, "ดังตอนถึงเวลา"}, {SR_NTASK, "เตือนงาน"},
  {SR_HEAD, "การเชื่อมต่อ"}, {SR_WIFI, "Wi-Fi"}, {SR_SYNC, "ซิงก์ข้อมูล"}, {SR_CAL, "ปฏิทิน"},
  {SR_HEAD, "แบตเตอรี่"}, {SR_BATT, "แบต"},
  {SR_HEAD, "บัญชี"}, {SR_ACCT, "บัญชี"},
  {SR_HEAD, "ข้อมูลเครื่อง"}, {SR_VER, "เวอร์ชัน"}, {SR_OTA, "อัปเดต"}, {SR_DIAG, "ตรวจระบบ"},
};
#define NSROW (int)(sizeof(SROWS) / sizeof(SROWS[0]))
static float srY(int i) { float y = L_TOP + 2; for (int k = 0; k < i; k++) y += SROWS[k].k == SR_HEAD ? 26 : L_PITCH; return y; }
static bool acctConfirm = false; static uint32_t acctConfirmAt = 0;
static void swDraw(float x, float y, bool on, uint16_t c, uint8_t al = 255) {   // web .asw (big: 50x28)
  int sx = WX(x), sy = WY(y), sw = WS(50), sh = WS(28);
  rrect(sx, sy, sw, sh, sh / 2, on ? c : RGB(58, 65, 128), al); disc(sx + WS(on ? 36 : 14), sy + sh / 2, WS(11), on ? 0xFFFF : C_SOFT, al);
}
static void pmDraw(float y, const char *val) {   // [-] value [+] at the right of a row
  rrect(WX(100), WY(y + 5), WS(40), WS(40), WS(12), 0xFFFF, 26); mask(MK_MINUS, WX(120) - 18, WY(y + 25) - 18, C_TX);
  rrect(WX(192), WY(y + 5), WS(40) - 2, WS(40), WS(12), 0xFFFF, 26); mask(MK_PLUS, WX(212) - 18, WY(y + 25) - 18, C_TX);
  wTextMidC(WB24, val, 166, y, ROW_HC, C_TX);
}
static void drawWSettings() {
  listBottomCss = 278; blitShell(WS_SETTINGS);
  float sc = listScroll / 1.5f; char b[96]; BattInfo bt; pt_batt(bt);
  for (int i = 0; i < NSROW; i++) {
    float y = srY(i) - sc; const SRow &r = SROWS[i];
    if (r.k == SR_HEAD) { if (y > 30 && y < 280) wTextMid(W21, r.t, WX(12), y, 26, C_DIM); continue; }
    if (y > listBottomCss || y + ROW_HC < L_TOP) continue;
    bool dis = r.k == SR_VIB; uint8_t al = dis ? 115 : 255;
    rrect(WX(8), WY(y), WS(224), WS(ROW_HC), WS(12), 0xFFFF, 20);
    const char *sub = 0; char sb[80] = "";
    switch (r.k) {
      case SR_VOL: snprintf(b, sizeof b, "%d%%", CFG.vol); pmDraw(y, CFG.vol ? b : "ปิด"); break;
      case SR_BRI: snprintf(b, sizeof b, "%d%%", CFG.bri); pmDraw(y, b); break;
      case SR_OFF: if (OFF_S[CFG.offIx]) { int s = OFF_S[CFG.offIx]; snprintf(b, sizeof b, s < 60 ? "%d วิ" : "%d นาที", s < 60 ? s : s / 60); } else strcpy(b, "ไม่ดับ"); pmDraw(y, b); break;
      case SR_TAP: swDraw(174, y + 11, CFG.tap, RGB(143, 224, 168)); break;
      case SR_OTA:
        if (NV.otaState == 3) { if (NV.otaPct) snprintf(sb, sizeof sb, "อัปเดต %d%% · ห้ามปิดเครื่อง", NV.otaPct); else strlcpy(sb, NV.otaMsg, sizeof sb); }
        else if (NV.otaState) strlcpy(sb, NV.otaMsg, sizeof sb); else strcpy(sb, "แตะเพื่อเช็คเวอร์ชันใหม่");
        sub = sb;
        if (NV.otaState == 2) { rrect(WX(158), WY(y + 9), WS(68), WS(32), WS(12), APPC[AP_TODO]); wTextMidC(WB24, "อัปเดต", 192, y + 9, 32, C_DARK); }
        else if (NV.otaState == 3) { rect(WX(16), WY(y + 45), WS(208), 5, RGB(58, 65, 128)); rect(WX(16), WY(y + 45), WS(208) * NV.otaPct / 100, 5, APPC[AP_TODO]); }
        break;
      case SR_LOCK: sub = "หรือกดปุ่ม PWR"; linkR("ล็อก ›", y, APPC[AP_SCHED]); break;
      case SR_LEAD: { int lm = LEAD_M[CFG.calLead < 6 ? CFG.calLead : 2]; if (lm) snprintf(b, sizeof b, "%d นาที", lm); else strcpy(b, "ไม่เตือน"); pmDraw(y, b); break; }
      case SR_CRING: swDraw(174, y + 11, CFG.calRing, RGB(143, 224, 168)); break;
      case SR_CAL:
        if (!NV.calLinked) strcpy(sb, "ยังไม่เชื่อม · ใส่ลิงก์ในเว็บ"); else if (NV.calErr[0]) snprintf(sb, sizeof sb, "อ่านไม่ได้: %s", NV.calErr); else snprintf(sb, sizeof sb, "%d นัดใน 15 วันข้างหน้า", NV.ncal);
        sub = sb; break;
      case SR_NWT: swDraw(174, y + 11, CFG.nWt, RGB(143, 224, 168)); break;
      case SR_NREM: swDraw(174, y + 11, CFG.nRem, RGB(143, 224, 168)); break;
      case SR_NTASK: swDraw(174, y + 11, CFG.nTask, RGB(143, 224, 168)); break;
      case SR_VIB: swDraw(174, y + 11, false, 0, al); sub = "บอร์ดนี้ไม่มีมอเตอร์"; break;
      case SR_WIFI:
        if (NV.wifi == 2) snprintf(sb, sizeof sb, "%s · %d dBm", NV.ssid, NV.dRssi); else if (NV.wifi == 1) snprintf(sb, sizeof sb, "กำลังต่อ %s", NV.ssid); else if (NV.wifi == 3) snprintf(sb, sizeof sb, "ต่อ %s ไม่ได้", NV.ssid); else strcpy(sb, "ยังไม่ได้ตั้ง");
        sub = sb; linkR("ตั้ง ›", y, APPC[AP_SCHED]); break;
      case SR_SYNC:
        if (NV.syncing) strcpy(sb, "กำลังซิงก์…"); else if (NV.syncAt) snprintf(sb, sizeof sb, "ล่าสุด %u นาทีก่อน", (unsigned)((pt_now() - NV.syncAt) / 60)); else strcpy(sb, NV.acct == 1 ? "ยังไม่เคยซิงก์" : "ต้องเข้าบัญชีก่อน");
        sub = sb; linkR("ซิงก์ ›", y, APPC[AP_SCHED]); break;
      case SR_BATT: {
        if (!bt.ok) { sub = "อ่านค่าแบตไม่ได้"; break; }
        snprintf(sb, sizeof sb, "%.2f V%s", bt.mv / 1000.0f, bt.chg ? " · กำลังชาร์จ" : bt.usb ? " · เสียบสาย" : ""); sub = sb;
        int bx = WX(168), byy = WY(y + 13), bw = WS(52), bh = WS(24), pc = bt.pct < 0 ? 0 : bt.pct > 100 ? 100 : bt.pct;
        rrect(bx, byy, bw, bh, 6, C_SOFT); rrect(bx + 3, byy + 3, bw - 6, bh - 6, 4, RGB(30, 34, 84)); rect(bx + bw, byy + bh / 2 - 5, 4, 10, C_SOFT);
        uint16_t c = pc <= 15 ? RGB(255, 93, 122) : bt.chg ? RGB(143, 224, 168) : RGB(255, 209, 102);
        if (pc) rrect(bx + 5, byy + 5, (bw - 10) * pc / 100, bh - 10, 3, c);
        snprintf(b, sizeof b, "%d%%", pc); textR(WB28, b, bx - 8, WY(y + 25) - 21, C_TX); break; }
      case SR_ACCT:
        if (NV.acct == 1) { snprintf(sb, sizeof sb, "%s · เชื่อมแล้ว", NV.user); linkR(acctConfirm ? "แตะอีกที" : "ออก ›", y, acctConfirm ? RGB(255, 125, 99) : APPC[AP_TUNA]); }
        else { strcpy(sb, NV.acct == 2 ? "PIN ไม่ถูก ลองใหม่" : "ยังไม่ได้เข้า"); linkR("เข้า ›", y, APPC[AP_TUNA]); }
        sub = sb; break;
      case SR_VER: snprintf(sb, sizeof sb, "%s · %u fps · บูต %u", FW_VER, (unsigned)ptFps, (unsigned)NV.dBootN); sub = sb; break;
      case SR_DIAG: sub = "Wi-Fi · เซิร์ฟเวอร์"; linkR("ดู ›", y, APPC[AP_SCHED]); break;
    }
    if (sub) { wText(W27, r.t, 16, y + 3, 18, 1.25f, C_TX, al); char e[96]; ellip(W21, sub, WS(r.k == SR_BATT || r.k == SR_OTA ? 136 : r.k == SR_VIB ? 150 : 160), e, sizeof e); wText(W21, e, 16, y + 27, 14, 1.25f, C_MU, al); }
    else wTextMid(W27, r.t, WX(16), y, ROW_HC, C_TX, al);
  }
  listClip(WS_SETTINGS); apClock();
  if (acctConfirm && pt_ms() - acctConfirmAt > 3000) acctConfirm = false;
}
static void tapWSettings(int x, int y) {
  float sc = listScroll / 1.5f;
  for (int i = 0; i < NSROW; i++) {
    const SRow &r = SROWS[i]; if (r.k == SR_HEAD) continue; float yy = srY(i) - sc;
    if (y < WY(yy) || y >= WY(yy + ROW_HC) || y < WY(L_TOP)) continue;
    bool minus = x >= WX(96) && x < WX(144), plus = x >= WX(188);
    switch (r.k) {
      case SR_VOL: if (minus) CFG.vol = CFG.vol >= 10 ? CFG.vol - 10 : 0; else if (plus) CFG.vol = CFG.vol + 10 > 100 ? 100 : CFG.vol + 10; else return; cfgSave(); pt_beep(880, 60); return;
      case SR_BRI: if (minus) CFG.bri = CFG.bri > 20 ? CFG.bri - 10 : 10; else if (plus) CFG.bri = CFG.bri + 10 > 100 ? 100 : CFG.bri + 10; else return; cfgSave(); return;
      case SR_OFF: if (minus && CFG.offIx > 0) CFG.offIx--; else if (plus && CFG.offIx < 5) CFG.offIx++; else return; cfgSave(); return;
      case SR_TAP: CFG.tap ^= 1; cfgSave(); return;
      case SR_OTA: if (NV.otaState == 3) return; if (NV.otaState == 2) { pt_netCmd(NC_OTA_RUN, 0); NV.otaState = 3; NV.otaPct = 0; strcpy(NV.otaMsg, "เริ่มดาวน์โหลด…"); } else { pt_netCmd(NC_OTA_CHECK, 0); NV.otaState = 1; strcpy(NV.otaMsg, "กำลังเช็คเวอร์ชัน…"); } return;
      case SR_LOCK: pt_lockNow(); return;
      case SR_LEAD: if (minus && CFG.calLead > 0) CFG.calLead--; else if (plus && CFG.calLead < 5) CFG.calLead++; else return; cfgSave(); return;
      case SR_CRING: CFG.calRing ^= 1; cfgSave(); return;
      case SR_CAL: if (NV.acct == 1) { pt_netCmd(NC_SYNC, 0); toast("กำลังอ่านปฏิทิน…"); } else toast("เข้าบัญชีก่อนนะ"); return;
      case SR_NWT: CFG.nWt ^= 1; cfgSave(); return;
      case SR_NREM: CFG.nRem ^= 1; cfgSave(); return;
      case SR_NTASK: CFG.nTask ^= 1; cfgSave(); return;
      case SR_VIB: toast("บอร์ดนี้ไม่มีมอเตอร์สั่น"); return;
      case SR_WIFI: openWifi(); return;
      case SR_SYNC: if (NV.acct == 1) { pt_netCmd(NC_SYNC, 0); toast("กำลังซิงก์…"); } else toast("เข้าบัญชีก่อนนะ"); return;
      case SR_ACCT:
        if (NV.acct != 1) { openLogin(); return; }
        if (!acctConfirm) { acctConfirm = true; acctConfirmAt = pt_ms(); return; }
        acctConfirm = false; pt_netCmd(NC_LOGOUT, 0); toast("ออกจากบัญชีแล้ว"); return;
      case SR_DIAG: showDiag = true; return;
    }
    return;
  }
}

static bool wOwns(int s) { return (s == SC_SETTINGS && !showDiag) || s == SC_HOME || s == SC_APPS || s == SC_WIFI || s == SC_KB || s == SC_TODO || s == SC_SCHED || s == SC_WATER || s == SC_ALARM || s == SC_ALEDIT || s == SC_TIMER || s == SC_CHAT; }
static void drawWChat() {
  blitShell(WS_CHAT);
  emptyMsg("คุยกับสัตว์ด้วยเสียง\nยังทำบนบอร์ดไม่เสร็จ\nใช้ในมือถือไปก่อนนะ", 110);
  apClock();
}
static void wDraw() {
  switch (scr) {
    case SC_HOME: drawWHome(); break; case SC_TODO: drawWTodo(); break; case SC_SCHED: drawWSched(); break; case SC_WATER: drawWWater(); break;
    case SC_ALARM: drawWAlarm(); break; case SC_ALEDIT: drawWAlEdit(); break; case SC_TIMER: drawWTimer(); break; case SC_CHAT: drawWChat(); break; case SC_SETTINGS: drawWSettings(); break; case SC_APPS: drawWApps(); break; case SC_WIFI: drawWWifi(); break; case SC_KB: drawKb(); break;
  }
}
static void wTap(int x, int y) {
  if (scr == SC_KB) { tapKb(x, y); return; }
  if (scr == SC_WIFI && (hitHome(x, y) || hitTuna(x, y))) { go(SC_SETTINGS); return; }
  if (scr != SC_HOME) {
    if (tapSeg(x, y)) return;
    if (hitHome(x, y)) { go(scr == SC_ALEDIT ? SC_ALARM : SC_HOME); if (scr == SC_ALARM) {} return; }
    if (hitTuna(x, y)) { go(SC_PET); return; }
  }
  switch (scr) {
    case SC_HOME: tapWHome(x, y); break; case SC_TODO: tapWTodo(x, y); break; case SC_SCHED: tapWSched(x, y); break; case SC_WATER: tapWWater(x, y); break;
    case SC_ALARM: tapWAlarm(x, y); break; case SC_ALEDIT: tapWAlEdit(x, y); break; case SC_TIMER: tapWTimer(x, y); break; case SC_SETTINGS: tapWSettings(x, y); break; case SC_APPS: tapWApps(x, y); break; case SC_WIFI: tapWWifi(x, y); break; case SC_KB: tapKb(x, y); break;
  }
}
static float wMax() {
  if (scr == SC_TODO) { listBottomCss = 221; return wListMax(todoContent()); }
  if (scr == SC_SCHED) { float h = (schedCount() * L_PITCH - (221 - 102)) * 1.5f; return h > 0 ? h : 0; }
  if (scr == SC_ALARM) { listBottomCss = 221; return wListMax(NV.nal * 71.4f); }
  if (scr == SC_SETTINGS) { listBottomCss = 278; return wListMax(srY(NSROW) - L_TOP + 4); }
  if (scr == SC_WIFI) { listBottomCss = 278; return wListMax((NV.nap + 1) * L_PITCH + 8); }
  return 0;
}
