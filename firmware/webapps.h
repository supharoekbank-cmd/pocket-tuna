// Home + apps drawn exactly like the web (index.html "หน้าหลัก + แอป", designed at 240x284 css px).
// Static parts come from Chromium renders of the real page (webui.h, 1.5x); this file only draws the data
// on top, at the positions/sizes measured from the same page.
#pragma once
#include "webui.h"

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
static void headSeg();
static void apClock() {   // header clock: #ap-clk, 13px bold #aeb7f5, right of title
  headSeg();
  uint32_t ls = localSec(); char b[8]; snprintf(b, sizeof b, "%02d:%02d", (int)(ls / 3600 % 24), (int)(ls / 60 % 60));
  int w = textW(WB20, b); wTextMid(WB20, b, WX(198) - w, 7.5f, 16.9f, C_MU);
}
// merged apps: two-way switch in the header (งาน | นัด, ปลุก | จับเวลา)
static bool segPair(int s, int &a, int &b) {
  if (s == SC_TODO || s == SC_SCHED) { a = SC_TODO; b = SC_SCHED; return true; }
  if (s == SC_ALARM || s == SC_TIMER) { a = SC_ALARM; b = SC_TIMER; return true; }
  return false;
}
static void headSeg() {
  int a, b; if (!segPair(scr, a, b)) return;
  const char *la = a == SC_TODO ? "งาน" : "ปลุก", *lb = a == SC_TODO ? "นัด" : "จับเวลา";
  uint16_t ca = a == SC_TODO ? APPC[AP_TODO] : APPC[AP_ALARM], cb = a == SC_TODO ? APPC[AP_SCHED] : APPC[AP_TIMER];
  bool second = scr == b;
  rrect(WX(44), WY(5), WS(116), WS(24), WS(9), 0xFFFF, 20);
  rrect(WX(second ? 102 : 44), WY(5), WS(58), WS(24), WS(9), second ? cb : ca);
  wTextMidC(WB20, la, 73, 5, 24, second ? C_MU : C_DARK);
  wTextMidC(WB20, lb, 131, 5, 24, second ? C_DARK : C_MU);
}
static bool tapSeg(int x, int y) {
  int a, b; if (!segPair(scr, a, b) || y >= WY(34) || x < WX(44) || x >= WX(160)) return false;
  int to = x < WX(102) ? a : b; if (to != scr) { listScroll = 0; pt_beep(880, 25); go(to); }
  return true;
}
static bool hitHome(int x, int y) { return y < WY(34) && x < WX(40); }
static bool hitTuna(int x, int y) { return y < WY(34) && x > WX(200); }
static bool inR(int x, int y, float rx, float ry, float rw, float rh) { return x >= WX(rx) && x < WX(rx + rw) && y >= WY(ry) && y < WY(ry + rh); }
static void dkeyOff(int off, char *o) { dayStr(localDay() + off, o); }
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
static void drawWHome() {
  blitShell(WS_HOME);
  uint32_t ls = localSec(); char b[64];
  snprintf(b, sizeof b, "%02d:%02d", (int)(ls / 3600 % 24), (int)(ls / 60 % 60));
  int w = textW(WD75, b), x = WX(120) - w / 2, y = WY(8) + (int)lroundf((75 - 1.511f * 75) / 2);
  text(WD75, b, x, y + 4, RGB(255, 159, 189), 85);   // text-shadow 0 3px 0 #ff9fbd55
  text(WD75, b, x, y, 0xFFFF);
  int yy, m, d; civil(localDay(), yy, m, d);
  snprintf(b, sizeof b, "%s %d %s", WD[weekday()], d, MON[m - 1]);
  wTextMidC(W18, b, 120, 62, 12, C_MU);
  // status line: ✓open  💧x.xล.  ⏰hh:mm  📻n
  int open = 0; for (int i = 0; i < NV.ntodo; i++) if (!NV.todo[i].done) open++;
  struct Bit { const SIcon *ic; char t[16]; } bits[4]; int nb = 0;
  if (open) { bits[nb].ic = &SE_TICK; snprintf(bits[nb].t, 16, "%d", open); nb++; }
  bits[nb].ic = &SE_DROP; snprintf(bits[nb].t, 16, "%.1fล.", NV.waterToday / 1000.0f); nb++;
  char al[8]; if (nextAlarm(al)) { bits[nb].ic = &SE_CLOCK; snprintf(bits[nb].t, 16, "%s", al); nb++; }
  if (NV.wtUnread) { bits[nb].ic = &SE_RADIO; snprintf(bits[nb].t, 16, "%d", NV.wtUnread); nb++; }
  int tw = 0, gap = textW(W16, "  ");
  for (int i = 0; i < nb; i++) tw += (bits[i].ic ? 17 : 0) + textW(W16, bits[i].t) + (i ? gap : 0);
  int bx = WX(120) - tw / 2, by = WY(76 + 5.5f) - 12;
  for (int i = 0; i < nb; i++) {
    if (i) bx += gap;
    if (bits[i].ic) { sicon(*bits[i].ic, bx, by + 2); bx += 17; }
    bx += text(W16, bits[i].t, bx, by, C_DIM);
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
      char e[140]; ellip(W18, best, WS(196), e, sizeof e); int w = textW(W18, e) + 17 + WS(4) + WS(20);
      int x0 = WX(120) - w / 2; rrect(x0, WY(95), w, WS(22), WS(11), 0xFFFF, 20);
      sicon(SE_CAL, x0 + WS(8), WY(106) - 8); wTextMid(W18, e, x0 + WS(8) + 17 + WS(4), 95, 22, C_SOFT);
    }
  }
  if (NV.wtUnread) {   // .happ.dot i::after on the walkie tile
    float cx = 162 + 64 - 6, cy = 129 + 4;   // unread walkie messages -> dot on the menu button
    disc(WX(cx), WY(cy), WS(8), RGB(20, 24, 66)); disc(WX(cx), WY(cy), WS(6), RGB(255, 93, 122));
  }
}
// page 1: ทูน่า · งาน·นัด · เมนู   (big buttons, .happ i 64px at y 129)
static void tapWHome(int x, int y) {
  static const float BX[3] = {14, 88, 162};
  for (int i = 0; i < 3; i++) if (inR(x, y, BX[i] - 2, 125, 68, 96)) {
    pt_beep(880, 30); listScroll = 0;
    if (i == 0) go(SC_PET); else if (i == 1) { pt_netCmd(NC_SYNC, 0); go(SC_TODO); } else go(SC_APPS);
    return;
  }
}
// page 2: menu 3x3 (.happ i 54px)
static const float MX[3] = {23, 93, 163}, MY[3] = {48, 127.3f, 206.5f};
static void drawWApps() {
  blitShell(WS_MENU);
  if (NV.wtUnread) { float cx = MX[2] + 54 - 4, cy = MY[1] + 3; disc(WX(cx), WY(cy), WS(8), RGB(20, 24, 66)); disc(WX(cx), WY(cy), WS(6), RGB(255, 93, 122)); }
  apClock();
}
static void tapWApps(int x, int y) {
  for (int i = 0; i < 9; i++) if (inR(x, y, MX[i % 3] - 8, MY[i / 3] - 3, 70, 76)) {
    pt_beep(880, 30); listScroll = 0;
    static const int to[9] = {SC_PET, SC_CHAT, SC_TODO, SC_WATER, SC_ALARM, SC_WALKIE, SC_GAMES, SC_FRIENDS, SC_SETTINGS};
    if (to[i] == SC_TODO || to[i] == SC_WATER || to[i] == SC_ALARM) pt_netCmd(NC_SYNC, 0);
    if (to[i] == SC_WALKIE) pt_netCmd(NC_WT_CONTACTS, 0);
    if (to[i] == SC_FRIENDS) pt_netCmd(NC_FRIENDS, 0);
    go(to[i]); return;
  }
}

// ======================= list helpers =======================
#define L_TOP 40.0f        // .alist top (css)
#define L_PITCH 45.0f      // row 40 + gap 5
static float listBottomCss = 230;   // set per screen (top of the bottom bar - gap)
static void listClip(const uint16_t *shell) {   // restore shell outside the list area (overflow hidden)
  blitShell(shell, 0, (int)lroundf(L_TOP * 1.5f)); blitShell(shell, (int)lroundf(listBottomCss * 1.5f), 426);
}
static float wListMax(float contentCss) { float h = (contentCss - (listBottomCss - L_TOP)) * 1.5f; return h > 0 ? h : 0; }
static void emptyMsg(const char *s, float top = -1) {   // .aempty: centred, 13px #aeb7f5, line-height 1.5, pre-line
  const char *lines[4]; char buf[160]; strlcpy(buf, s, sizeof buf); int n = 0; char *p = buf;
  while (p && n < 4) { lines[n++] = p; p = strchr(p, '\n'); if (p) *p++ = 0; }
  float lh = 19.5f, h = n * lh, y0 = top >= 0 ? top : (L_TOP + listBottomCss) / 2 - h / 2;
  for (int i = 0; i < n; i++) wTextMidC(W20, lines[i], 120, y0 + i * lh, lh, C_MU);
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
  listBottomCss = 230; blitShell(WS_TODO);
  int ix[24], r = todoOrder(ix), nOpen = r & 255, n = r >> 8, nDone = n - nOpen;
  float sc = listScroll / 1.5f; char b[160], td[12]; dkeyOff(0, td);
  if (!NV.ntodo) emptyMsg(NV.acct == 1 ? "ยังไม่มีงาน\nกดไมค์แล้วพูดได้เลย\nเช่น \"ซื้อนมพรุ่งนี้บ่ายสาม\"" : "ยังไม่มีงาน\nเข้าบัญชีก่อน (ตั้งค่า)\nแล้วงานจากมือถือจะขึ้นที่นี่");
  float y = L_TOP - sc;
  if (NV.ntodo && !nOpen) { wTextMidC(W20, "ทำครบทุกงานแล้ว เก่งมาก!", 120, y + 16, 19.5f, C_MU); y += 16 + 19.5f + 16 + 5; }
  uint16_t C = APPC[AP_TODO]; int now = nowMin();
  for (int k = 0; k < n; k++, y += L_PITCH) {
    if (y > listBottomCss || y + 40 < L_TOP) continue;
    NetTodo &t = NV.todo[ix[k]]; uint8_t al = t.done ? 115 : 255;
    rrect(WX(8), WY(y), WS(224), WS(40), WS(12), 0xFFFF, t.done ? 9 : 20);
    // .ack 24x24 border 2 var(--c), radius 7
    int ax = WX(16), ay = WY(y + 8), as = WS(24);
    if (t.done) { rrect(ax, ay, as, as, WS(7), C, al); mask(MK_CHECK, ax + (as - MK_CHECK.w) / 2, ay + (as - MK_CHECK.h) / 2, C_DARK, al); }
    else { rrect(ax, ay, as, as, WS(7), C); rrect(ax + 3, ay + 3, as - 6, as - 6, WS(5), RGB(30, 34, 84)); }
    float tagW = 0; char tag[64] = "";
    if (t.due[0] && !t.done) {
      char dd[40]; fmtD(t.due, dd);
      if (!strcmp(t.due, td) && t.tm[0]) strcpy(tag, t.tm); else snprintf(tag, sizeof tag, "%s%s%s", dd, t.tm[0] ? " " : "", t.tm);
      tagW = textW(W16, tag) / 1.5f + 12;
    }
    int maxW = WS(224 - 8 - 24 - 8 - 8 - (tagW ? tagW + 8 : 0));
    ellip(W21, t.t, maxW, b, sizeof b);
    int tx = WX(48), tw = wTextMid(W21, b, tx, y, 40, C_TX, al);
    if (t.done) rect(tx, WY(y + 20) + 1, tw, 2, C_TX, al);
    if (tag[0]) {
      bool late = strcmp(t.due, td) < 0 || (!strcmp(t.due, td) && t.tm[0] && atoi(t.tm) * 60 + atoi(t.tm + 3) < now);
      float tx0 = 232 - 8 - tagW;
      rrect(WX(tx0), WY(y + 20 - 8.15f), WS(tagW), WS(16.3f), WS(7), late ? RGB(255, 125, 99) : 0xFFFF, late ? 51 : 31);
      wTextMid(W16, tag, WX(tx0 + 6), y, 40, late ? RGB(255, 180, 164) : C_SOFT);
    }
  }
  if (nDone) {   // .achip "ลบงานที่เสร็จ (n)"
    snprintf(b, sizeof b, "ลบงานที่เสร็จ (%d)", nDone); float w = textW(W18, b) / 1.5f + 24, cy = y + 2;
    if (cy < listBottomCss) { rrect(WX(120 - w / 2), WY(cy), WS(w), WS(28.9f), WS(14), 0xFFFF, 26); wTextMidC(W18, b, 120, cy, 28.9f, C_SOFT); }
  }
  listClip(WS_TODO); apClock();
}
static float todoContent() { int ix[24]; int r = todoOrder(ix), n = r >> 8, nd = n - (r & 255); return n * L_PITCH + (nd ? 33 : 0) + ((NV.ntodo && !(r & 255)) ? 56 : 0); }
static void tapWTodo(int x, int y) {
  if (y >= WY(230)) { if (inR(x, y, 8, 236, 224, 40)) toast("เพิ่มงานด้วยเสียงในมือถือนะ"); return; }
  int ix[24], r = todoOrder(ix), nOpen = r & 255, n = r >> 8; float sc = listScroll / 1.5f, yy = L_TOP - sc;
  if (NV.ntodo && !nOpen) yy += 56;
  for (int k = 0; k < n; k++, yy += L_PITCH) if (y >= WY(yy) && y < WY(yy + 40)) {
    NetTodo &t = NV.todo[ix[k]]; t.done = !t.done; pt_netCmd(NC_TODO, t.id); if (t.done) pt_beep(1175, 80);
    if (t.done) { P.stars++; dirtyFlag = true; }
    return;
  }
  if (n - nOpen && y >= WY(yy + 2) && y < WY(yy + 31)) { pt_netCmd(NC_TODO_CLR, 0); int w = 0; for (int i = 0; i < NV.ntodo; i++) if (!NV.todo[i].done) NV.todo[w++] = NV.todo[i]; NV.ntodo = w; }
}

// ======================= schedule =======================
static int schedOff = 0;   // days from today
static void drawWSched() {
  listBottomCss = 230; blitShell(WS_SCHED);
  char k[12], b[96], lb[96], td[12]; dkeyOff(schedOff, k); dkeyOff(0, td);
  int yy, m, d; civil(localDay() + schedOff, yy, m, d); int wd = (weekday() + schedOff % 7 + 7) % 7;
  snprintf(lb, sizeof lb, "%s %d %s", WD[wd], d, MON[m - 1]);
  int lw = textW(W22R, lb), cw = schedOff == 0 ? textW(W16, "วันนี้") + WS(12) : 0, tot = lw + (cw ? cw + WS(6) : 0), x0 = WX(120) - tot / 2;
  SItem it[40]; int n = schedItems(k, it, 40);
  float L0 = 86, sc = listScroll / 1.5f;
  if (!n) wTextMidC(W20, "ไม่มีนัด", 120, L0 + 16, 19.5f, C_MU);
  char nowS[6]; uint32_t ls = localSec(); snprintf(nowS, 6, "%02d:%02d", (int)(ls / 3600 % 24), (int)(ls / 60 % 60));
  for (int i = 0; i < n; i++) {
    float y = L0 + i * L_PITCH - sc; if (y > listBottomCss || y + 40 < L0) continue;
    SItem &e = it[i]; bool past = strcmp(k, td) < 0 || (!strcmp(k, td) && e.tm[0] && strcmp(e.tm, nowS) < 0); uint8_t al = past ? 115 : 255;
    rrect(WX(8), WY(y), WS(224), WS(40), WS(12), 0xFFFF, past ? 9 : 20);
    int tx = WX(16);
    if (e.tm[0]) tx += wTextMid(WB22, e.tm, tx, y, 40, APPC[AP_SCHED], al) + WS(8);
    else tx += wTextMid(W18, "ทั้งวัน", tx, y, 40, APPC[AP_SCHED], al) + WS(8);
    ellip(W21, e.t, WX(184) - tx, b, sizeof b); int ew = wTextMid(W21, b, tx, y, 40, C_TX, al);
    if (past) rect(tx, WY(y + 20) + 1, ew, 2, C_TX, al);
    if (e.ev >= 0) mask(MK_TRASH, WX(192 + 16) - 13, WY(y + 20) - 13, C_DIM, al);
    else sicon(SE_CAL, WX(208) - 8, WY(y + 20) - 8);
  }
  blitShell(WS_SCHED, 0, (int)lroundf(L0 * 1.5f)); blitShell(WS_SCHED, (int)lroundf(listBottomCss * 1.5f), 426);
  wTextMid(W22R, lb, x0, 40, 40, C_TX);
  if (cw) { int cx = x0 + lw + WS(6); rrect(cx, WY(51.8f), cw, WS(16.3f), WS(7), APPC[AP_SCHED]); wTextMid(W16, "วันนี้", cx + WS(6), 40, 40, C_DARK); }
  apClock();
}
static int schedCount() { char k[12]; dkeyOff(schedOff, k); SItem it[40]; return schedItems(k, it, 40); }
static void tapWSched(int x, int y) {
  if (inR(x, y, 8, 40, 40, 40)) { if (schedOff > -7) schedOff--; listScroll = 0; return; }
  if (inR(x, y, 192, 40, 40, 40)) { if (schedOff < 14) schedOff++; listScroll = 0; return; }
  if (inR(x, y, 54, 40, 132, 40)) { schedOff = 0; listScroll = 0; return; }
  if (y >= WY(230)) { if (inR(x, y, 8, 236, 224, 40)) toast("เพิ่มนัดด้วยเสียงในมือถือนะ"); return; }
  if (x < WX(188)) return;
  char k[12]; dkeyOff(schedOff, k); SItem it[40]; int n = schedItems(k, it, 40);
  float sc = listScroll / 1.5f;
  for (int i = 0; i < n; i++) { float yy = 86 + i * L_PITCH - sc; if (y >= WY(yy) && y < WY(yy + 40)) {
    if (it[i].ev < 0) { toast("นัดจากปฏิทิน แก้ได้ในปฏิทินมือถือ"); return; }
    int j0 = it[i].ev; pt_netCmd(NC_EV_DEL, NV.ev[j0].id); for (int j = j0; j < NV.nev - 1; j++) NV.ev[j] = NV.ev[j + 1]; NV.nev--; pt_beep(660, 60); return; } }
}

// ======================= water =======================
static const int CUPS[4] = {150, 250, 350, 500};
static void drawWWater() {
  blitShell(WS_WATER);
  int v = NV.waterToday, g = NV.waterGoal > 0 ? NV.waterGoal : 2000, cup = NV.waterCup > 0 ? NV.waterCup : 250; char b[48];
  float pc = v >= g ? 1 : (float)v / g;
  // cup fill: inside of .acup (border 3, no top border, radius 0 0 14 14) height pc
  { float ix = 17, iw = 48, ib = 113, ih = 67 * pc; int x0 = WX(ix), x1 = WX(ix + iw), y1 = WY(ib), y0 = WY(ib - ih), rad = WS(11);
    for (int y = y0; y < y1; y++) { float t = (float)(y - WY(46)) / (y1 - WY(46)); uint16_t c = RGB(95 - (int)(48 * t), 211 - (int)(68 * t), 255 - (int)(31 * t));
      int dy = y1 - 1 - y, in = dy < rad ? rad - (int)sqrtf((float)(rad * rad - (rad - dy) * (rad - dy))) : 0; rect(x0 + in, y, x1 - x0 - 2 * in, 1, c); } }
  snprintf(b, sizeof b, "%d", v); text(WD51, b, WX(82), WY(48.4f) + (int)lroundf((51 - 1.511f * 51) / 2), 0xFFFF);
  snprintf(b, sizeof b, "จาก %d มล.", g); wTextMid(W18, b, WX(82), 82.4f, 15.6f, C_MU);
  if (v >= g) wTextMid(W18, "ครบแล้ว เยี่ยม!", WX(82), 98, 15.6f, RGB(143, 224, 168)); else { snprintf(b, sizeof b, "อีก %d มล.", g - v); wTextMid(W18, b, WX(82), 98, 15.6f, C_MU); }
  snprintf(b, sizeof b, "+%d", cup); wTextMidC(WB25, b, 8 + 43, 122, 46, C_DARK);
  wTextMidC(W21, "แก้ว", 100 + 43, 122 + 23 - 15.4f, 15.4f, C_TX); snprintf(b, sizeof b, "%d", cup); wTextMidC(W21, b, 100 + 43, 122 + 23, 15.4f, C_TX);
  // 7-day chart
  int wd0 = weekday();
  for (int i = 0; i < 7; i++) {
    int dv = NV.wlog[i]; float cx = 12 + i * 31.57f, h = dv * 100 / g; if (h < 4) h = 4; if (h > 100) h = 100;
    float bh = 0.56f * h, bx = cx + (26.6f - 18.6f) / 2;   // .acol i height % of the 56px column, bottom at 215
    rrect(WX(bx), WY(215 - bh), WS(18.6f), WY(215) - WY(215 - bh), WS(3), dv >= g ? APPC[AP_WATER] : RGB(58, 74, 154));
    rect(WX(bx), WY(215) - WS(3) / 2, WS(18.6f), WS(3) / 2, dv >= g ? APPC[AP_WATER] : RGB(58, 74, 154));
    wTextMidC(W15, TH_D[(wd0 - 6 + i + 14) % 7], cx + 13.3f, 217, 13, i == 6 ? 0xFFFF : C_DIM);
  }
  snprintf(b, sizeof b, "เป้า %g ลิตร", g / 1000.0); wTextMidC(W21, b, 120, 236, 40, C_TX);
  apClock();
}
static void tapWWater(int x, int y) {
  int g = NV.waterGoal > 0 ? NV.waterGoal : 2000, cup = NV.waterCup > 0 ? NV.waterCup : 250;
  if (inR(x, y, 8, 122, 86, 46)) {
    int before = NV.waterToday; NV.waterToday += cup; NV.wlog[6] = NV.waterToday; pt_netCmd(NC_WATER, "1");
    if (NV.waterToday >= g && before < g) { pt_beep(1047, 120); pt_beep(1319, 200); toast("ดื่มน้ำครบเป้าหมายวันนี้แล้ว!"); P.stars++; dirtyFlag = true; } else pt_beep(880, 60);
    return;
  }
  if (inR(x, y, 100, 122, 86, 46)) { int i = 0; while (i < 4 && CUPS[i] != cup) i++; NV.waterCup = CUPS[(i + 1) % 4]; char a[8]; snprintf(a, 8, "%d", NV.waterCup); pt_netCmd(NC_CUP, a); return; }
  if (inR(x, y, 192, 122, 40, 40)) { NV.waterToday = NV.waterToday > cup ? NV.waterToday - cup : 0; NV.wlog[6] = NV.waterToday; pt_netCmd(NC_WATER, "-1"); return; }
  if (inR(x, y, 8, 236, 40, 40)) { NV.waterGoal = g - 250 < 500 ? 500 : g - 250; pt_netCmd(NC_GOAL, "-250"); return; }
  if (inR(x, y, 192, 236, 40, 40)) { NV.waterGoal = g + 250 > 6000 ? 6000 : g + 250; pt_netCmd(NC_GOAL, "250"); return; }
}

// ======================= alarm =======================
static void daysTxt(uint8_t m, char *o) {
  if (m == 0x7F) { strcpy(o, "ทุกวัน"); return; } if (m == 0x3E) { strcpy(o, "จันทร์–ศุกร์"); return; } if (m == 0x41) { strcpy(o, "เสาร์–อาทิตย์"); return; }
  o[0] = 0; for (int i = 0; i < 7; i++) if (m >> i & 1) { if (o[0]) strcat(o, " "); strcat(o, TH_D[i]); }
}
static int alOrder(int *ix) { int n = NV.nal; for (int i = 0; i < n; i++) ix[i] = i; for (int a = 1; a < n; a++) for (int c = a; c > 0 && strcmp(NV.al[ix[c - 1]].tm, NV.al[ix[c]].tm) > 0; c--) { int t = ix[c]; ix[c] = ix[c - 1]; ix[c - 1] = t; } return n; }
static void drawWAlarm() {
  listBottomCss = 230; blitShell(WS_ALARM);
  int ix[12], n = alOrder(ix); float sc = listScroll / 1.5f; char b[96], d[48];
  if (!n) emptyMsg("ยังไม่ได้ตั้งปลุก\nพูดว่า \"ปลุกหกโมงครึ่ง\"\nหรือกด +");
  for (int i = 0; i < n; i++) {
    float y = L_TOP + i * 55.9f - sc; if (y > listBottomCss || y + 51 < L_TOP) continue;
    NetAl &a = NV.al[ix[i]]; uint8_t al = a.on ? 255 : 128;
    rrect(WX(8), WY(y), WS(224), WS(50.9f), WS(12), 0xFFFF, a.on ? 20 : 10);
    text(WD39, a.tm, WX(16), WY(y + 4) + (int)lroundf((26 * 1.1f - 1.511f * 26) * 0.75f), 0xFFFF, al);
    daysTxt(a.days, d); snprintf(b, sizeof b, "%s%s%s", a.l, a.l[0] ? " · " : "", d); char e[96]; ellip(W16, b, WS(158), e, sizeof e);
    wText(W16, e, 16, y + 32.6f, 11, 1.3f, C_MU, al);
    // switch 42x24
    int sx = WX(182), sy = WY(y + 13.4f), sw = WS(42), sh = WS(24);
    rrect(sx, sy, sw, sh, sh / 2, a.on ? APPC[AP_ALARM] : RGB(58, 65, 128), al);
    disc(sx + WS(a.on ? 21 + 9 : 3 + 9), sy + sh / 2, WS(9), a.on ? 0xFFFF : C_SOFT, al);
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
  if (y >= WY(230)) { if (inR(x, y, 192, 236, 40, 40)) openAlEdit(-1); else if (inR(x, y, 8, 236, 178, 40)) toast("ตั้งปลุกด้วยเสียงในมือถือ หรือกด +"); return; }
  int ix[12], n = alOrder(ix); float sc = listScroll / 1.5f;
  for (int i = 0; i < n; i++) { float yy = L_TOP + i * 55.9f - sc; if (y >= WY(yy) && y < WY(yy + 50.9f)) {
    NetAl &a = NV.al[ix[i]];
    if (x >= WX(176)) { a.on = !a.on; pt_netCmd(NC_AL_TOG, a.id); pt_beep(a.on ? 988 : 660, 50); } else openAlEdit(ix[i]);
    return; } }
}
static void drawWAlEdit() {
  bool ex = aeId[0]; blitShell(ex ? WS_ALARMED2 : WS_ALARMED); char b[8];
  snprintf(b, 8, "%02d", aeH); { int w = textW(WD66, b); text(WD66, b, WX(58.1f + 24.3f) - w / 2, WY(94) + (int)lroundf((66 - 1.511f * 66) / 2), 0xFFFF); }
  snprintf(b, 8, "%02d", aeM); { int w = textW(WD66, b); text(WD66, b, WX(133.3f + 24.3f) - w / 2, WY(94) + (int)lroundf((66 - 1.511f * 66) / 2), 0xFFFF); }
  for (int i = 0; i < 7; i++) {
    float bx = 8 + i * 32.43f; bool on = aeDays >> i & 1;
    if (on) rrect(WX(bx), WY(198), WS(29.4f), WS(32), WS(9), RGB(255, 209, 102), 72);
    wTextMidC(W18, TH_D[i], bx + 14.7f, 198, 32, on ? RGB(255, 209, 102) : C_DIM);
  }
  apClock();
}
static void tapWAlEdit(int x, int y) {
  bool ex = aeId[0];
  if (inR(x, y, 62.4f, 52, 40, 40)) { aeH = (aeH + 1) % 24; return; }
  if (inR(x, y, 62.4f, 140, 40, 40)) { aeH = (aeH + 23) % 24; return; }
  if (inR(x, y, 137.6f, 52, 40, 40)) { aeM = (aeM + 5) % 60; return; }
  if (inR(x, y, 137.6f, 140, 40, 40)) { aeM = (aeM + 55) % 60; return; }
  for (int i = 0; i < 7; i++) if (inR(x, y, 8 + i * 32.43f, 198, 29.4f, 32)) { uint8_t m = aeDays ^ (1 << i); if (m) aeDays = m; return; }
  if (ex && inR(x, y, 8, 236, 40, 40)) { pt_netCmd(NC_AL_DEL, aeId); for (int i = 0; i < NV.nal; i++) if (!strcmp(NV.al[i].id, aeId)) { NV.al[i] = NV.al[--NV.nal]; break; } go(SC_ALARM); return; }
  bool cancel = ex ? inR(x, y, 54, 236, 86, 40) : inR(x, y, 8, 236, 109, 40), save = ex ? inR(x, y, 146, 236, 86, 40) : inR(x, y, 123, 236, 109, 40);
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
  for (int i = 0; i < 2; i++) { bool on = TM.cd == i; if (on) rrect(WX(11 + i * 109), WY(43), WS(109), WS(32), WS(9), APPC[AP_TIMER]);
    wTextMidC(on ? WB20 : W20, i ? "นับถอยหลัง" : "จับเวลา", 11 + i * 109 + 54.5f, 43, 32, on ? C_DARK : C_MU); }
  if (TM.cd) fmtT(cdMs(), false, b); else fmtT(swMs(), true, b);
  { float top = 84, h = TM.cd ? 94 : 114; int w = textW(WD69, b); text(WD69, b, WX(120) - w / 2, WY(top + h / 2) - (int)lroundf(69 * 1.511f / 2), 0xFFFF); }
  if (TM.cd) {
    static const int PRE[4] = {1, 3, 5, 10};
    for (int i = 0; i < 4; i++) { bool on = TM.cdDur == (uint32_t)PRE[i] * 60; float bx = 54 + i * 34;
      if (on) rrect(WX(bx), WY(184), WS(30), WS(40), WS(12), APPC[AP_TIMER]);
      snprintf(b, sizeof b, "%d", PRE[i]); wTextMidC(WD24, b, bx + 15, 184, 40, on ? C_DARK : C_TX); }
  } else {
    for (int i = 0; i < 2 && i < TM.nl; i++) { char t[24], l[40]; fmtT(TM.laps[i], true, t); snprintf(l, sizeof l, "รอบ %d  %s", TM.nl - i, t); wTextMidC(WB18, l, 120, 204 + i * 15.6f, 15.6f, C_MU); }
  }
  wTextMidC(WB25, TM.run ? "หยุด" : "เริ่ม", 123 + 54.5f, 230, 46, C_DARK);
  wTextMidC(W25, !TM.cd && TM.run ? "รอบ" : "รีเซ็ต", 8 + 54.5f, 230, 46, C_TX);
  apClock();
}
static void tapWTimer(int x, int y) {
  for (int i = 0; i < 2; i++) if (inR(x, y, 11 + i * 109, 43, 109, 32)) { if (TM.run) { toast("หยุดก่อนแล้วค่อยสลับ"); return; } TM.cd = i; return; }
  if (TM.cd) {
    static const int PRE[4] = {1, 3, 5, 10};
    for (int i = 0; i < 4; i++) if (inR(x, y, 54 + i * 34, 184, 30, 40)) { if (TM.run) return; TM.cdDur = TM.cdLeft = PRE[i] * 60; return; }
    if (inR(x, y, 8, 184, 40, 40)) { if (TM.run) return; TM.cdDur = TM.cdDur > 120 ? TM.cdDur - 60 : 60; TM.cdLeft = TM.cdDur; return; }
    if (inR(x, y, 192, 184, 40, 40)) { if (TM.run) return; TM.cdDur = TM.cdDur + 60 > 36000 ? 36000 : TM.cdDur + 60; TM.cdLeft = TM.cdDur; return; }
  }
  if (inR(x, y, 123, 230, 109, 46)) {
    if (!TM.cd) { if (TM.run) { TM.acc = swMs(); TM.run = 0; } else { TM.t0 = pt_ms(); TM.run = 1; } }
    else { if (TM.run) { TM.cdLeft = (cdMs() + 500) / 1000; TM.run = 0; } else { if (!TM.cdLeft) TM.cdLeft = TM.cdDur; TM.cdEnd = pt_ms() + TM.cdLeft * 1000; TM.run = 1; } }
    pt_beep(880, 40); return;
  }
  if (inR(x, y, 8, 230, 109, 46)) {
    if (!TM.cd) { if (TM.run) { memmove(TM.laps + 1, TM.laps, 29 * 4); TM.laps[0] = swMs(); if (TM.nl < 30) TM.nl++; } else { TM.acc = 0; TM.nl = 0; } }
    else { TM.run = 0; TM.cdLeft = TM.cdDur; }
    return;
  }
}

// ======================= dispatch =======================
// ======================= Wi-Fi + account set-up on the board (keyboard) =======================
enum { KB_WIFI, KB_USER, KB_PIN };
static uint8_t kbMode = KB_WIFI, kbShift = 0, kbSym = 0, kbShow = 1; static char kbBuf[72] = "", kbSsid[33] = "", kbUser[24] = "";
static uint32_t kbMsgSeen = 0;
static void openWifi() { listScroll = 0; pt_netCmd(NC_SCAN, 0); go(SC_WIFI); }
static void openKb(int mode) { kbMode = mode; kbBuf[0] = 0; kbShift = 0; kbSym = 0; kbShow = mode != KB_PIN; go(SC_KB); }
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
  rrect(WX(8), WY(y), WS(224), WS(40), WS(12), 0xFFFF, 20);
  const char *st = NV.setupBusy ? NV.portalMsg : NV.scanning ? "กำลังค้นหา Wi-Fi…" : NV.portalMsg[0] ? NV.portalMsg : NV.wifi == 2 ? "เชื่อมต่ออยู่" : "เลือก Wi-Fi แล้วใส่รหัส";
  char e[96]; ellip(W18, st, WS(150), e, sizeof e); wTextMid(W18, e, WX(16), y, 40, NV.wifi == 3 && !NV.setupBusy ? RGB(255, 180, 164) : C_SOFT);
  textR(W18, "ค้นหาใหม่ ›", WX(224), WY(y + 20) - 14, APPC[AP_SCHED]);
  y += L_PITCH + 4;
  for (int i = 0; i < NV.nap; i++, y += L_PITCH) {
    if (y > listBottomCss || y + 40 < L_TOP) continue;
    NetAP &a = NV.ap[i]; bool cur = NV.wifi == 2 && !strcmp(a.ssid, NV.ssid);
    rrect(WX(8), WY(y), WS(224), WS(40), WS(12), cur ? RGB(143, 224, 168) : 0xFFFF, cur ? 40 : 20);
    ellip(W21, a.ssid, WS(140), b, sizeof b);
    if (cur) { wText(W21, b, 16, y + 3, 14, 1.3f, C_TX); wText(W16, "เชื่อมต่ออยู่ · จำรหัสแล้ว", 16, y + 22, 11, 1.3f, RGB(143, 224, 168)); }
    else wTextMid(W21, b, WX(16), y, 40, C_TX);
    if (a.lock) lockIcon(WX(178), WY(y + 20) - 10, C_MU);
    bars(WX(196), WY(y + 20) - 13, a.rssi, C_TX);
  }
  if (!NV.nap && !NV.scanning) wTextMidC(W20, "ไม่พบ Wi-Fi · แตะค้นหาใหม่", 120, y + 10, 20, C_MU);
  listClip(WS_SETTINGS); apClock();
}
static void tapWWifi(int x, int y) {
  float sc = listScroll / 1.5f, yy = L_TOP + 2 - sc;
  if (y >= WY(yy) && y < WY(yy + 40)) { if (!NV.scanning && !NV.setupBusy) { NV.portalMsg[0] = 0; pt_netCmd(NC_SCAN, 0); NV.scanning = 1; } return; }
  yy += L_PITCH + 4;
  for (int i = 0; i < NV.nap; i++, yy += L_PITCH) if (y >= WY(yy) && y < WY(yy + 40) && y >= WY(L_TOP)) {
    if (NV.setupBusy) return;
    strlcpy(kbSsid, NV.ap[i].ssid, sizeof kbSsid);
    if (!NV.ap[i].lock) { char a[64]; snprintf(a, sizeof a, "%s\x1f", kbSsid); pt_netCmd(NC_WIFI_SET, a); NV.setupBusy = 1; return; }
    openKb(KB_WIFI); return;
  }
}
// keyboard (device px; 10 keys per row)
static const char *KB_L[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
static const char *KB_S[3] = {"!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.?/<>"};
#define KB_X0 6
#define KB_KW 35
#define KB_KH 50
#define KB_Y0 150
static int kbRowY(int r) { return KB_Y0 + r * (KB_KH + 6); }
static void kbKey(int x, int y, int w, const char *lab, uint16_t bg, uint8_t al, uint16_t fg) {
  rrect(x + 1, y, w - 2, KB_KH, 10, bg, al); int tw = textW(WB21, lab); text(WB21, lab, x + w / 2 - tw / 2, y + KB_KH / 2 - 17, fg);
}
static void drawKb() {
  blitShell(WS_SETTINGS, 0, 51); rect(4, 62, 360, 375, RGB(17, 20, 56));
  const char *title = kbMode == KB_WIFI ? "รหัส Wi-Fi" : kbMode == KB_USER ? "ชื่อผู้ใช้ (เหมือนในเว็บ)" : "PIN 8 หลัก";
  char b[96]; if (kbMode == KB_WIFI) snprintf(b, sizeof b, "%s · %s", title, kbSsid); else strlcpy(b, title, sizeof b);
  char e[96]; ellip(W18, b, 330, e, sizeof e); text(W18, e, 18, 70, C_MU);
  // field
  rrect(14, 98, 340, 44, 12, 0xFFFF, 26);
  int n = strlen(kbBuf), tw, tx;
  if (kbShow) { tw = textW(WB21, kbBuf); tx = tw > 260 ? 24 - (tw - 260) : 24; text(WB21, kbBuf, tx, 104, C_TX); }
  else {   // hidden: dots (8 slots for the PIN)
    int slots = kbMode == KB_PIN ? 8 : n; tx = 30; tw = 0;
    for (int i = 0; i < slots && i < 24; i++) { if (i < n) disc(tx + i * 26, 120, 8, C_TX); else disc(tx + i * 26, 120, 4, C_DIM); }
    tw = (n ? n : 0) * 26 - 14; if (tw < 0) tw = -8;
  }
  if ((pt_ms() / 500) & 1) rect(tx + tw + 2, 108, 2, 26, APPC[AP_TUNA]);
  if (kbMode != KB_PIN) { rrect(296, 104, 52, 32, 10, 0xFFFF, 30); textC(W16, kbShow ? "ซ่อน" : "ดู", 322, 108, C_SOFT); }
  if (kbMode == KB_PIN) {   // number pad 3x4
    static const char *P[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "ลบ", "0", "ตกลง"};
    for (int i = 0; i < 12; i++) {
      int x = 14 + (i % 3) * 114, y = 152 + (i / 3) * 70; bool ok = i == 11;
      rrect(x, y, 108, 62, 16, ok ? APPC[AP_TODO] : 0xFFFF, ok ? 255 : 26);
      int w = textW(ok || i == 9 ? WB21 : WD39, P[i]); text(ok || i == 9 ? WB21 : WD39, P[i], x + 54 - w / 2, y + (ok || i == 9 ? 14 : 2), ok ? C_DARK : C_TX);
    }
    return;
  }
  for (int r = 0; r < 4; r++) {
    const char *row = r == 0 ? "1234567890" : kbSym ? KB_S[r - 1] : KB_L[r - 1];
    int len = strlen(row), x0 = KB_X0 + (r == 3 && !kbSym ? KB_KW * 3 / 2 : (10 - len) * KB_KW / 2), y = kbRowY(r);
    if (r == 3 && !kbSym) kbKey(KB_X0, y, KB_KW * 3 / 2, kbShift ? "AA" : "Aa", kbShift ? APPC[AP_TUNA] : 0xFFFF, kbShift ? 255 : 40, kbShift ? C_DARK : C_TX);
    for (int i = 0; i < len; i++) { char k[2] = {row[i], 0}; if (kbShift && !kbSym && k[0] >= 'a' && k[0] <= 'z') k[0] -= 32; kbKey(x0 + i * KB_KW, y, KB_KW, k, 0xFFFF, 26, C_TX); }
    if (r == 3 && !kbSym) kbKey(x0 + len * KB_KW, y, KB_KW * 3 / 2, "ลบ", 0xFFFF, 40, C_TX);
  }
  int y = kbRowY(4);
  kbKey(KB_X0, y, 70, kbSym ? "abc" : "#+=", 0xFFFF, 40, C_TX);
  kbKey(KB_X0 + 70, y, 140, "เว้นวรรค", 0xFFFF, 26, C_TX);
  kbKey(KB_X0 + 210, y, 60, "ลบ", 0xFFFF, 40, C_TX);
  kbKey(KB_X0 + 270, y, 86, "ตกลง", APPC[AP_TODO], 255, C_DARK);
}
static void kbAdd(char c) { int n = strlen(kbBuf); int max = kbMode == KB_PIN ? 8 : kbMode == KB_USER ? 16 : 63; if (n < max) { kbBuf[n] = c; kbBuf[n + 1] = 0; } if (kbShift == 1) kbShift = 0; }
static void kbDel() { int n = strlen(kbBuf); if (n) kbBuf[n - 1] = 0; }
static void kbOk() {
  if (kbMode == KB_WIFI) { char a[128]; snprintf(a, sizeof a, "%s\x1f%s", kbSsid, kbBuf); pt_netCmd(NC_WIFI_SET, a); NV.setupBusy = 1; strcpy(NV.portalMsg, "กำลังต่อ…"); go(SC_WIFI); return; }
  if (kbMode == KB_USER) { if (strlen(kbBuf) < 3) { toast("ชื่อผู้ใช้ 3–16 ตัว"); return; } strlcpy(kbUser, kbBuf, sizeof kbUser); openKb(KB_PIN); return; }
  if (strlen(kbBuf) != 8) { toast("PIN ต้องมี 8 หลัก"); return; }
  char a[64]; snprintf(a, sizeof a, "%s\x1f%s", kbUser, kbBuf); pt_netCmd(NC_LOGIN, a); NV.setupBusy = 1; strcpy(NV.portalMsg, "กำลังเข้าบัญชี…"); listScroll = 0; go(SC_SETTINGS); toast("กำลังเข้าบัญชี…");
}
static void tapKb(int x, int y) {
  if (y < 62) { go(kbMode == KB_WIFI ? SC_WIFI : SC_SETTINGS); return; }
  if (kbMode != KB_PIN && x >= 296 && y >= 98 && y < 142) { kbShow ^= 1; return; }
  pt_beep(1200, 10);
  if (kbMode == KB_PIN) {
    if (y < 152) return; int c = (x - 14) / 114, r = (y - 152) / 70; if (c < 0 || c > 2 || r > 3) return; int i = r * 3 + c;
    if (i == 9) kbDel(); else if (i == 11) kbOk(); else kbAdd(i == 10 ? '0' : '1' + i);
    return;
  }
  int r = (y - KB_Y0) / (KB_KH + 6); if (y < KB_Y0 || r > 4) return;
  if (r == 4) { int bx = x - KB_X0; if (bx < 70) kbSym ^= 1; else if (bx < 210) kbAdd(' '); else if (bx < 270) kbDel(); else kbOk(); return; }
  const char *row = r == 0 ? "1234567890" : kbSym ? KB_S[r - 1] : KB_L[r - 1];
  int len = strlen(row), x0 = KB_X0 + (r == 3 && !kbSym ? KB_KW * 3 / 2 : (10 - len) * KB_KW / 2);
  if (r == 3 && !kbSym) { if (x < x0) { kbShift = kbShift ? 0 : 1; return; } if (x >= x0 + len * KB_KW) { kbDel(); return; } }
  int i = (x - x0) / KB_KW; if (x < x0 || i >= len) return;
  char c = row[i]; if (kbShift && !kbSym && c >= 'a' && c <= 'z') c -= 32;
  if (kbMode == KB_USER && !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-')) return;
  kbAdd(c);
}

// ======================= settings (web style) =======================
enum { SR_HEAD, SR_VOL, SR_TAP, SR_BRI, SR_OFF, SR_NWT, SR_NREM, SR_NTASK, SR_VIB, SR_WIFI, SR_SYNC, SR_BATT, SR_ACCT, SR_VER, SR_DIAG, SR_LEAD, SR_CRING, SR_CAL, SR_OTA, SR_LOCK };
struct SRow { uint8_t k; const char *t; };
static const SRow SROWS[] = {
  {SR_HEAD, "เสียง"}, {SR_VOL, "ระดับเสียง"}, {SR_TAP, "เสียงเวลาแตะ"},
  {SR_HEAD, "แสง"}, {SR_BRI, "ความสว่าง"}, {SR_OFF, "จอดับเมื่อไม่ได้ใช้"}, {SR_LOCK, "ล็อกจอเดี๋ยวนี้"},
  {SR_HEAD, "แจ้งเตือน"}, {SR_NWT, "ข้อความวอ"}, {SR_NREM, "เตือนนัด"}, {SR_LEAD, "เตือนก่อนถึงเวลา"}, {SR_CRING, "ดังเมื่อถึงเวลานัด"}, {SR_NTASK, "เตือนงานตามเวลา"},
  {SR_HEAD, "การสั่น"}, {SR_VIB, "สั่นเมื่อแจ้งเตือน"},
  {SR_HEAD, "การเชื่อมต่อ"}, {SR_WIFI, "Wi-Fi"}, {SR_SYNC, "ซิงก์ข้อมูล"}, {SR_CAL, "ปฏิทิน"},
  {SR_HEAD, "แบตเตอรี่"}, {SR_BATT, "แบต"},
  {SR_HEAD, "บัญชี"}, {SR_ACCT, "บัญชี"},
  {SR_HEAD, "ข้อมูลเครื่อง"}, {SR_VER, "เวอร์ชัน"}, {SR_OTA, "อัปเดตผ่าน Wi-Fi"}, {SR_DIAG, "ตรวจระบบ"},
};
#define NSROW (int)(sizeof(SROWS) / sizeof(SROWS[0]))
static float srY(int i) { float y = L_TOP + 2; for (int k = 0; k < i; k++) y += SROWS[k].k == SR_HEAD ? 22 : L_PITCH; return y; }
static bool acctConfirm = false; static uint32_t acctConfirmAt = 0;
static void swDraw(float x, float y, bool on, uint16_t c, uint8_t al = 255) {   // web .asw 42x24
  int sx = WX(x), sy = WY(y), sw = WS(42), sh = WS(24);
  rrect(sx, sy, sw, sh, sh / 2, on ? c : RGB(58, 65, 128), al); disc(sx + WS(on ? 30 : 12), sy + sh / 2, WS(9), on ? 0xFFFF : C_SOFT, al);
}
static void pmDraw(float y, const char *val) {   // [-] value [+] at the right of a row
  rrect(WX(132), WY(y + 4), WS(32), WS(32), WS(10), 0xFFFF, 26); mask(MK_MINUS, WX(148) - 15, WY(y + 20) - 15, C_TX);
  rrect(WX(196), WY(y + 4), WS(32), WS(32), WS(10), 0xFFFF, 26); mask(MK_PLUS, WX(212) - 15, WY(y + 20) - 15, C_TX);
  wTextMidC(WB20, val, 180, y, 40, C_TX);
}
static void drawWSettings() {
  listBottomCss = 278; blitShell(WS_SETTINGS);
  float sc = listScroll / 1.5f; char b[96]; BattInfo bt; pt_batt(bt);
  for (int i = 0; i < NSROW; i++) {
    float y = srY(i) - sc; const SRow &r = SROWS[i];
    if (r.k == SR_HEAD) { if (y > 30 && y < 280) wTextMid(W18, r.t, WX(12), y, 22, C_DIM); continue; }
    if (y > listBottomCss || y + 40 < L_TOP) continue;
    bool dis = r.k == SR_VIB; uint8_t al = dis ? 115 : 255;
    rrect(WX(8), WY(y), WS(224), WS(40), WS(12), 0xFFFF, 20);
    const char *sub = 0; char sb[80] = "";
    switch (r.k) {
      case SR_VOL: snprintf(b, sizeof b, "%d%%", CFG.vol); pmDraw(y, CFG.vol ? b : "ปิด"); break;
      case SR_BRI: snprintf(b, sizeof b, "%d%%", CFG.bri); pmDraw(y, b); break;
      case SR_OFF: if (OFF_S[CFG.offIx]) { int s = OFF_S[CFG.offIx]; snprintf(b, sizeof b, s < 60 ? "%d วิ" : "%d นาที", s < 60 ? s : s / 60); } else strcpy(b, "ไม่ดับ"); pmDraw(y, b); break;
      case SR_TAP: swDraw(182, y + 8, CFG.tap, RGB(143, 224, 168)); break;
      case SR_OTA:
        if (NV.otaState == 3) { if (NV.otaPct) snprintf(sb, sizeof sb, "อัปเดต %d%% · ห้ามปิดเครื่อง", NV.otaPct); else strlcpy(sb, NV.otaMsg, sizeof sb); }
        else if (NV.otaState) strlcpy(sb, NV.otaMsg, sizeof sb); else strcpy(sb, "แตะเพื่อเช็คเวอร์ชันใหม่");
        sub = sb;
        if (NV.otaState == 2) { rrect(WX(170), WY(y + 9), WS(56), WS(22), WS(11), APPC[AP_TODO]); wTextMidC(WB20, "อัปเดต", 198, y + 9, 22, C_DARK); }
        else if (NV.otaState == 3) { rect(WX(16), WY(y + 36), WS(208), 4, RGB(58, 65, 128)); rect(WX(16), WY(y + 36), WS(208) * NV.otaPct / 100, 4, APPC[AP_TODO]); }
        break;
      case SR_LOCK: sub = "หรือกดปุ่ม PWR · เปิดด้วยปุ่ม"; textR(W18, "ล็อก ›", WX(224), WY(y + 20) - 14, APPC[AP_SCHED]); break;
      case SR_LEAD: { int lm = LEAD_M[CFG.calLead < 6 ? CFG.calLead : 2]; if (lm) snprintf(b, sizeof b, "%d นาที", lm); else strcpy(b, "ไม่เตือน"); pmDraw(y, b); break; }
      case SR_CRING: swDraw(182, y + 8, CFG.calRing, RGB(143, 224, 168)); break;
      case SR_CAL:
        if (!NV.calLinked) strcpy(sb, "ยังไม่เชื่อม · วางลิงก์ในเว็บ ตั้งค่า"); else if (NV.calErr[0]) snprintf(sb, sizeof sb, "อ่านไม่ได้: %s", NV.calErr); else snprintf(sb, sizeof sb, "%d นัดใน 15 วันข้างหน้า", NV.ncal);
        sub = sb; break;
      case SR_NWT: swDraw(182, y + 8, CFG.nWt, RGB(143, 224, 168)); break;
      case SR_NREM: swDraw(182, y + 8, CFG.nRem, RGB(143, 224, 168)); break;
      case SR_NTASK: swDraw(182, y + 8, CFG.nTask, RGB(143, 224, 168)); break;
      case SR_VIB: swDraw(182, y + 8, false, 0, al); sub = "บอร์ดนี้ไม่มีมอเตอร์สั่น"; break;
      case SR_WIFI:
        if (NV.wifi == 2) snprintf(sb, sizeof sb, "%s · %d dBm", NV.ssid, NV.dRssi); else if (NV.wifi == 1) snprintf(sb, sizeof sb, "กำลังต่อ %s", NV.ssid); else if (NV.wifi == 3) snprintf(sb, sizeof sb, "ต่อ %s ไม่ได้", NV.ssid); else strcpy(sb, "ยังไม่ได้ตั้ง");
        sub = sb; textR(W18, "ตั้งค่า ›", WX(224), WY(y + 20) - 14, APPC[AP_SCHED]); break;
      case SR_SYNC:
        if (NV.syncing) strcpy(sb, "กำลังซิงก์…"); else if (NV.syncAt) snprintf(sb, sizeof sb, "ล่าสุด %u นาทีก่อน", (unsigned)((pt_now() - NV.syncAt) / 60)); else strcpy(sb, NV.acct == 1 ? "ยังไม่เคยซิงก์" : "ต้องเข้าบัญชีก่อน");
        sub = sb; textR(W18, "ซิงก์เลย ›", WX(224), WY(y + 20) - 14, APPC[AP_SCHED]); break;
      case SR_BATT: {
        if (!bt.ok) { sub = "อ่านค่าแบตไม่ได้"; break; }
        snprintf(sb, sizeof sb, "%.2f V%s", bt.mv / 1000.0f, bt.chg ? " · กำลังชาร์จ" : bt.usb ? " · เสียบสาย" : ""); sub = sb;
        int bx = WX(170), byy = WY(y + 11), bw = WS(48), bh = WS(18), pc = bt.pct < 0 ? 0 : bt.pct > 100 ? 100 : bt.pct;
        rrect(bx, byy, bw, bh, 6, C_SOFT); rrect(bx + 3, byy + 3, bw - 6, bh - 6, 4, RGB(30, 34, 84)); rect(bx + bw, byy + bh / 2 - 5, 4, 10, C_SOFT);
        uint16_t c = pc <= 15 ? RGB(255, 93, 122) : bt.chg ? RGB(143, 224, 168) : RGB(255, 209, 102);
        if (pc) rrect(bx + 5, byy + 5, (bw - 10) * pc / 100, bh - 10, 3, c);
        snprintf(b, sizeof b, "%d%%", pc); textR(WB20, b, bx - 8, WY(y + 20) - 15, C_TX); break; }
      case SR_ACCT:
        if (NV.acct == 1) { snprintf(sb, sizeof sb, "%s · เชื่อมกับมือถือแล้ว", NV.user); textR(W18, acctConfirm ? "แตะอีกครั้ง" : "ออก ›", WX(224), WY(y + 20) - 14, acctConfirm ? RGB(255, 125, 99) : APPC[AP_TUNA]); }
        else { strcpy(sb, NV.acct == 2 ? "PIN ไม่ถูก ลองใหม่" : "ยังไม่ได้เข้าบัญชี"); textR(W18, "เข้า ›", WX(224), WY(y + 20) - 14, APPC[AP_TUNA]); }
        sub = sb; break;
      case SR_VER: snprintf(sb, sizeof sb, "Pocket Tuna %s · %u fps · บูต %u", FW_VER, (unsigned)ptFps, (unsigned)NV.dBootN); sub = sb; break;
      case SR_DIAG: sub = "Wi-Fi · เซิร์ฟเวอร์ · หน่วยความจำ"; textR(W18, "ดู ›", WX(224), WY(y + 20) - 14, APPC[AP_SCHED]); break;
    }
    if (sub) { wText(W21, r.t, 16, y + 3, 14, 1.3f, C_TX, al); char e[96]; ellip(W16, sub, WS(r.k == SR_BATT ? 130 : 150), e, sizeof e); wText(W16, e, 16, y + 22, 11, 1.3f, C_MU, al); }
    else wTextMid(W21, r.t, WX(16), y, 40, C_TX, al);
  }
  listClip(WS_SETTINGS); apClock();
  if (acctConfirm && pt_ms() - acctConfirmAt > 3000) acctConfirm = false;
}
static void tapWSettings(int x, int y) {
  float sc = listScroll / 1.5f;
  for (int i = 0; i < NSROW; i++) {
    const SRow &r = SROWS[i]; if (r.k == SR_HEAD) continue; float yy = srY(i) - sc;
    if (y < WY(yy) || y >= WY(yy + 40) || y < WY(L_TOP)) continue;
    bool minus = x >= WX(130) && x < WX(166), plus = x >= WX(194);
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
  if (scr == SC_TODO) { listBottomCss = 230; return wListMax(todoContent()); }
  if (scr == SC_SCHED) { float h = (schedCount() * L_PITCH - (230 - 86)) * 1.5f; return h > 0 ? h : 0; }
  if (scr == SC_ALARM) { listBottomCss = 230; return wListMax(NV.nal * 55.9f); }
  if (scr == SC_SETTINGS) { listBottomCss = 278; return wListMax(srY(NSROW) - L_TOP + 4); }
  if (scr == SC_WIFI) { listBottomCss = 278; return wListMax((NV.nap + 1) * L_PITCH + 8); }
  return 0;
}
