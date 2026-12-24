// Desktop simulator: runs pt_core and dumps frames as raw RGB565 for inspection.
#define PROGMEM
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include "/home/claude/pocket-tuna/firmware/pt_core.h"
volatile bool audioKeep=false;
void pt_batt(BattInfo &b){b.ok=true;b.pct=73;b.mv=3850;b.chg=false;b.usb=false;}
static void cloudStartNew(const char*){}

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
static bool simRec=false; void pt_rec(bool on) { simRec = on; }
int pt_recLevel() { return 60; }
uint32_t pt_recMs() { return 3200; }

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
  strcpy(P.species, "otter"); strcpy(P.name, "ถุงทอง"); P.stage = 3; strcpy(P.form, "grumpy");
  strcpy(P.wear[3][0], "sx9"); strcpy(P.wear[3][1], "aa2"); strcpy(P.wear[3][2], "ha1");
  NV.nfr = 3;
  strcpy(NV.fr[0].k, "bank001"); strcpy(NV.fr[0].u, "แบงค์"); strcpy(NV.fr[0].n, "ถุงทอง"); strcpy(NV.fr[0].sp, "otter"); strcpy(NV.fr[0].mood, "happy"); strcpy(NV.fr[0].h, "ha1"); strcpy(NV.fr[0].s, "sx9"); NV.fr[0].likes = 4;
  strcpy(NV.fr[1].k, "sumitthra"); strcpy(NV.fr[1].u, "ซูมิตรา"); strcpy(NV.fr[1].n, "Kratae"); strcpy(NV.fr[1].sp, "hamster"); strcpy(NV.fr[1].mood, "hungry"); NV.fr[1].likes = 2;
  strcpy(NV.fr[2].k, "nena"); strcpy(NV.fr[2].u, "nena"); strcpy(NV.fr[2].n, "Dog"); strcpy(NV.fr[2].sp, "dog"); strcpy(NV.fr[2].mood, "sleep"); NV.fr[2].liked = 1; NV.fr[2].likes = 7;
  NV.ncon = 2; strcpy(NV.con[0].u, "lisa"); strcpy(NV.con[0].name, "แม่ลิซ่า"); strcpy(NV.con[0].sp, "cat"); NV.con[0].st = 'a'; NV.con[0].unread = 2;
  strcpy(NV.con[1].u, "pa"); strcpy(NV.con[1].name, "ยาย"); strcpy(NV.con[1].sp, "rabbit"); NV.con[1].st = 'b';
  NV.wtUnread = 2; NV.ver = 2;
  coinBal = 747; P.stage = 3; NV.wtUnread = 2;
  go(SC_HOME); run(2); dump("z01.raw"); go(SC_APPS); mPage = 0; run(2); dump("z02.raw"); go(SC_TODO); run(2); dump("z03.raw"); go(SC_SETTINGS); run(2); dump("z04.raw");
  openKb(KB_WIFI); strcpy(kbSsid, "Ban Kratae-2.4G"); run(2); dump("z05.raw");
  go(SC_PET); run(4); dump("z06.raw"); go(SC_MENU); run(2); dump("z07.raw"); go(SC_SHOP); run(2); dump("z08.raw"); go(SC_WEAR); run(2); dump("z09.raw"); go(SC_INFO); run(2); dump("z10.raw");
  openHatch("t", false); run(2); dump("z11.raw"); hStep = 1; run(2); dump("z12.raw");
  return 0;
}
#include <zlib.h>
bool pt_inflate(void *dst, unsigned int dn, const void *src, unsigned int sn) { uLongf d = dn; return uncompress((Bytef*)dst, &d, (const Bytef*)src, sn) == Z_OK; }
void *pt_bigAlloc(unsigned int n) { return malloc(n); }
void pt_applyCfg() {}
void pt_lockNow() {}
