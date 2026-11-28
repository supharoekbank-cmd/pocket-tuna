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
  tap(310, 390); run(2); dump("f2_menu.raw");
  tap(90, 130); run(2); dump("f3_cats.raw");
  tap(90, 130); run(2); dump("f4_food.raw");
  ptTouch(true, 180, 400); run(1); ptTouch(true, 180, 330); run(1); ptTouch(true, 180, 250); run(1); ptTouch(false, 180, 250); run(2); dump("f5_scrolled.raw");
  listScroll = 0; tap(180, 140); run(25); dump("f6_eat.raw");
  tap(310, 390); tap(260, 130); run(2); dump("f7_scene.raw");
  tap(260, 140); run(30); tap(310, 390); tap(90, 260); run(2); dump("f8_info.raw");
  tap(60, 40); tap(300, 40); run(40); simHour = 21; P.clean = 30; P.food = 15; run(5); dump("f9_night.raw");
  tap(310, 390); tap(90, 130); tap(90, 370); run(2); dump("f10_sleep_items.raw"); tap(60, 140); run(30); dump("f11_sleeping.raw");
  return 0;
}
