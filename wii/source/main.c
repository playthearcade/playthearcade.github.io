#include "shop.h"
#include "audio.h"
#include "net.h"
#include "rules.h"
#include "save.h"
#include <ogc/lwp_watchdog.h>
#include <stdlib.h>
#include <unistd.h>

static Scene now = shop_home, next;
static float fade = 1;                       // 1: white

void scene_go(Scene s) { next = s; }
u32 now_ms(void) { return ticks_to_millisecs(gettime()); }

int main(void) {
  gfx_init();
  input_init();
  audio_init();
  save_load();
  if (signed_in()) net_begin();
  while (!gQuit) {
    input_update();
#ifdef TRACE
    {                                        // for tests in an emulator: where the hand is, and how long a frame takes
      static u64 t; static u32 worst; u32 us = ticks_to_microsecs(gettime() - t); t = gettime();
      if (gFrame > 60 && us > worst) worst = us;
      if (gFrame % 6 == 0) SYS_Report("HAND %d %d frame %u worst %u free %u\n", (int)pads[0].x, (int)pads[0].y, us, worst, SYS_GetArena1Size());
      if (gFrame % 120 == 0) worst = 0;
    }
#endif
    if (next) { any.down = any.repeat = 0; for (int i = 0; i < 4; i++) pads[i].down = pads[i].repeat = 0; }
    gfx_begin(WHITE);
    ui_begin();
    now();
    ui_end();
    fade += next ? .12f : -.1f;
    if (fade > 1) { fade = 1; if (next) { now = next; next = NULL; } }
    if (fade < 0) fade = 0;
    if (fade > 0) rect(0, 0, gW, GH, alpha(WHITE, fade));
    input_draw_hands();
    gfx_end();
    audio_update();
  }
  save_write();
  music(false);
  for (int i = 0; i < 20; i++) { gfx_begin(0x000000ff); gfx_end(); audio_update(); }
  save_finish();
  if (gPowerOff) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
  if (gIsChannel) SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
  exit(0);
}
