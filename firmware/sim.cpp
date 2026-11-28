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
  run(10); dump("f0_home.raw");
  tap(270, 200); tap(320, 150); tap(320, 270); run(80); dump("f1_todo.raw");
  tap(60, 40); tap(90, 320); tap(120, 310); tap(120, 310); tap(120, 310); run(80); dump("f2_water.raw");
  tap(60, 40); ptTouch(true, 200, 400); run(1); ptTouch(true, 200, 250); run(1); ptTouch(false, 200, 250); run(2); dump("f3_home_scrolled.raw");
  tap(100, 330); tap(100, 270); tap(100, 360); run(40); dump("f4_timer.raw");
  go(SC_GAMES); run(2); dump("f5_games.raw");
  tap(180, 130); run(30); tap(60, 340); tap(184, 340); tap(300, 340); run(5); dump("f6_count.raw");
  gStart(GM_BALLOON); run(150); dump("f7_balloon.raw");
  gStart(GM_ODD); run(5); tap(DX(13+53), DY(66+53)); run(3); dump("f8_odd.raw");
  gStart(GM_ORDER); run(5); tap(DX(G.ob[0].x), DY(G.ob[0].y)); run(3); dump("f9_order.raw");
  simMs += 61000; run(3); dump("f10_gameover.raw");
  startRing("07:00 ตื่นได้แล้ว!"); run(3); dump("f11_ring.raw");
  return 0;
}
