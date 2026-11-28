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
  tap(310, 390); run(2); dump("f1_menu.raw");
  tap(180, 140); run(2); dump("f2_cats.raw");
  tap(180, 140); run(2); dump("f3_food.raw");
  ptTouch(true, 180, 400); run(1); ptTouch(true, 180, 300); run(1); ptTouch(true, 180, 200); run(1); ptTouch(false, 180, 200); run(2); dump("f4_scrolled.raw");
  listScroll = 0; tap(260, 150); run(25); dump("f5_eat.raw");
  tap(310, 390); tap(180, 250); run(2); dump("f6_scene.raw");
  tap(180, 250); run(30); tap(310, 390); tap(180, 360); run(2); dump("f7_info.raw");
  tap(60, 40); tap(320, 40); run(40); simHour = 21; P.clean = 30; P.food = 15; run(5); dump("f8_night.raw");
  return 0;
}
