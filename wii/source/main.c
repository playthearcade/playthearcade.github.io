#include "shop.h"
#include "audio.h"
#include "net.h"
#include "catalog.h"
#include "online.h"
#include "live.h"
#include "rules.h"
#include "save.h"
#include "update.h"
#include <ogc/lwp_watchdog.h>
#include <stdlib.h>
#include <unistd.h>

static Scene now = shop_home, next;
static float fade = 1;                       // 1: white

void scene_go(Scene s) { next = s; }
static const char *where(void) {
  if (now == chat_scene) return "chat";
  if (now == social_scene) return "social";
  for (int i = 0; i < ngames; i++) if (games[i].play && games[i].play == now) return games[i].id;
  return "home";
}
u32 now_ms(void) { return ticks_to_millisecs(gettime()); }

int main(void) {
  gfx_init();
  input_init();
  audio_init();
  save_load();
  if (!save.no_updates) update_check(false); else if (signed_in()) net_begin();
  while (!gQuit) {
    input_update();
    net_answers();
    online_frame(where());
    live_frame();
#ifdef TRACE
    {                                        // for tests in an emulator: where the hand is, and how long a frame takes
      static u64 t; static u32 worst; u32 us = ticks_to_microsecs(gettime() - t); t = gettime();
      if (gFrame > 60 && us > worst) worst = us;
      if (gFrame % 6 == 0) SYS_Report("HAND %d %d frame %u worst %u free %u\n", (int)pads[0].x, (int)pads[0].y, us, worst, SYS_GetArena1Size());
      if (gFrame % 120 == 0) worst = 0;
    }
#endif
    if (next) { any.down = any.repeat = 0; for (int i = 0; i < 4; i++) pads[i].down = pads[i].repeat = 0; }
    gfx_begin(look(WHITE, DARK));
    ui_begin();
    float menu = menu_width(now), full = gW;   // the desktop look has its menu down the left, and the rest beside it
    if (menu) { ui_frame(menu); gfx_push(menu, 0, 1, 1); gW -= menu; }
    now();
    if (menu) { gfx_pop(); gW = full; ui_frame(0); menu_draw(now, menu); }
    ui_end();
    fade += save.still ? (next ? 1 : -1) : next ? .12f : -.1f;
    if (fade > 1) { fade = 1; if (next) { if (now == chat_scene && next != chat_scene) chat_leave(); now = next; next = NULL; ui_refocus(); } }
    if (fade < 0) fade = 0;
    if (fade > 0) rect(0, 0, gW, GH, alpha(look(WHITE, DARK), fade));
    input_draw_hands();
    gfx_end();
    audio_update();
  }
  save_write();
  music(false);
  for (int i = 0; i < 20; i++) { gfx_begin(0x000000ff); gfx_end(); audio_update(); }
  save_finish();
  update_finish();
  if (gPowerOff) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
  if (gIsChannel) SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
  exit(0);
}
