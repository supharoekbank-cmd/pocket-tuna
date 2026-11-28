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
  run(60); dump("f0_home.raw");
  tap(DX(petX), DY(petY) - 30); run(10); dump("f1_tap_pet.raw");
  tap(320, 395); run(3); dump("f2_tabs.raw");
  tap(4 + 60 + 30, 400); run(3); dump("f3_care.raw");
  tap(40, 320); run(3); dump("f4_food.raw");
  tap(10 + 57 + 88 + 40, 320); run(20); dump("f5_eat.raw");
  ptTouch(true, 300, 320); run(1); ptTouch(true, 200, 320); run(1); ptTouch(true, 100, 320); run(1); ptTouch(false, 100, 320); run(2); dump("f6_scrolled.raw");
  tap(4 + 3 * 60 + 30, 400); run(3); dump("f7_scene.raw");
  tap(16 + 172 + 40, 62 + 40); run(3); tap(338, 30); run(3); tap(4 + 4 * 60 + 30, 400); run(3); dump("f8_info.raw");
  tap(338, 30); run(3); tap(200, 150); run(40); simHour = 21; P.clean = 30; P.food = 15; run(5); dump("f9_night.raw");
  tap(320, 395); tap(4 + 60 + 30, 400); tap(184 + 140, 320); run(2); tap(10 + 57 + 0 * 88 + 40, 320); run(30); dump("f10_sleep.raw");
  return 0;
}
