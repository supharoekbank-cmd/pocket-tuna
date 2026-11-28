// Desktop simulator: runs pt_core and dumps frames as raw RGB565 for inspection.
#define PROGMEM
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include "../pocket_tuna_fw/pt_core.h"

static uint32_t simMs = 0;
static int simHour = 10;
uint32_t pt_ms() { return simMs; }
uint32_t pt_now() { return 1764300000u + simMs / 1000; }
int pt_hour() { return simHour; }
int pt_min() { return 7; }
uint32_t pt_rand(uint32_t n) { return n ? (uint32_t)rand() % n : 0; }
void pt_save(const void *, int) {}
bool pt_load(void *, int) { return false; }
void pt_saveK(const char *, const void *, int) {}
bool pt_loadK(const char *, void *, int) { return false; }
void pt_beep(int, int) {}
void pt_netCmd(int c, const char *a) { (void)c; (void)a; }

static void dump(const char *name) {
  FILE *f = fopen(name, "wb");
  fwrite(fb, 2, SW * SH, f);
  fclose(f);
}
static void run(int frames) { for (int i = 0; i < frames; i++) { ptFrame(); simMs += 33; } }
static void tap(int x, int y) { ptTouch(true, x, y); run(1); ptTouch(false, x, y); run(1); }

int main(int argc, char **argv) {
  srand(3);
  fb = (uint16_t *)calloc(SW * SH, 2);
  ptInit();
  NV.wifi = 2; NV.acct = 1; strcpy(NV.ssid, "BankHome"); strcpy(NV.user, "bank001"); NV.syncAt = pt_now() - 120;
  NV.ntodo = 2; strcpy(NV.todo[0].id, "a"); strcpy(NV.todo[0].t, "ซื้อนม"); strcpy(NV.todo[0].tm, "17:00"); todayStr(NV.todo[0].due);
  strcpy(NV.todo[1].id, "b"); strcpy(NV.todo[1].t, "ส่งการบ้าน"); NV.todo[1].due[0] = 0;
  NV.nev = 2; strcpy(NV.ev[0].id, "e1"); strcpy(NV.ev[0].t, "ไปหาหมอฟัน"); todayStr(NV.ev[0].d); strcpy(NV.ev[0].tm, "15:30");
  strcpy(NV.ev[1].id, "e2"); strcpy(NV.ev[1].t, "วันเกิดคุณยาย"); dayStr(localDay() + 1, NV.ev[1].d); NV.ev[1].tm[0] = 0;
  NV.waterCup = 350; NV.waterGoal = 2000; NV.waterToday = 700; NV.ver = 1;
  run(10); dump("f0_home.raw");
  ptTouch(true, 200, 400); run(1); ptTouch(true, 200, 250); run(1); ptTouch(false, 200, 250); run(2); dump("f1_home_scrolled.raw");
  go(SC_TODO); listScroll = 400; run(2); dump("f2_todo_family.raw");
  go(SC_SCHED); run(2); dump("f3_sched.raw");
  go(SC_WATER); run(2); dump("f4_water.raw");
  go(SC_SETTINGS); run(2); dump("f5_settings.raw");
  strcpy(NV.apName, "PocketTuna-3F2A"); go(SC_PORTAL); run(2); dump("f6_portal.raw");
  return 0;
}
