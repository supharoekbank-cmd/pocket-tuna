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
  strcpy(P.species, "cat"); strcpy(P.name, "ส้มโอ");
  run(10); dump("f0_home.raw");
  go(SC_PET); run(40); dump("f1_pet_cat.raw");
  run(60); dump("f2_pet_walk.raw");
  P.food = 10; run(5); dump("f3_hungry.raw");
  strcpy(P.species, "rabbit"); P.sleeping = 1; run(5); dump("f4_rabbit_sleep.raw");
  go(SC_INFO); run(2); dump("f5_info.raw");
  return 0;
}
