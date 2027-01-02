// Gamble Your Life Away: the page's own casino and games (see gyjs.c, gy3d.c and gycv.c), and its panels drawn for a TV.
#include "assets.h"
#include "audio.h"
#include "board.h"
#include "gycv.h"
#include "gyjs.h"
#include "gysync.h"
#include "pack.h"
#include "tune.h"
#include "ui.h"
#include <malloc.h>
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <string.h>

// the page's code needs more stack than the main thread has
#define STACK (256 * 1024)
static u8 *stack; static lwp_t thread; static volatile int st;       // 0 closed, 1 opening, 2 opened, 3 couldn't
void gyla_call(void *top, void (*fn)(void));
asm(".section .text\n.globl gyla_call\ngyla_call:\n mflr 0\n stw 0,4(1)\n stwu 1,-16(1)\n stw 1,-16(3)\n addi 1,3,-16\n mtctr 4\n bctrl\n lwz 1,0(1)\n addi 1,1,16\n lwz 0,4(1)\n mtlr 0\n blr\n");
static Turn now; static bool more;
static void turn(void) { more = js_frame(&now); }
static void *opening(void *arg) { int n; const char *c = pack_data("code", &n); st = c && js_open(c, n - 1) ? 2 : 3; return NULL; }
void js_tidy(void); void js_count(void);

static void waiting(void) {
  rect(0, 0, gW, GH, 0x0a0507ff); text(FX, 44, gW / 2, 190, AC, 0xffe08aff, "GAMBLE"); text(FX, 22, gW / 2, 228, AC, 0xff5a7aff, "YOUR LIFE AWAY");
  const float w = 260, x = (gW - w) / 2; rrect(x, 272, w, 10, 5, 0xffffff20, 0xffffff20); static float k; if (js_got < k - .2f) k = 0; k += (fminf(1, js_got + .1f) - k) * .05f; rrect(x, 272, 10 + (w - 10) * k, 10, 5, 0xf5c04aff, 0xf5c04aff); text(FY, 16, gW / 2, 306, AC, 0xc9b9a6ff, "Opening the casino…");
}
void gyla_scene(void) {
  static u64 last; static Tex big, ui; static u32 quiet;
  if (!pack_use(pack_gyla_bin)) { rect(0, 0, gW, GH, 0x0a0507ff); ui_spinner(gW / 2, GH / 2, 26, 0xf5c04aff); return; }
  if (!st) {
    pack_tex(&big, "big"); pack_tex(&ui, "ui"); font_pack(FX, &big, pack_data("big.g", NULL)); font_pack(FY, &ui, pack_data("ui.g", NULL));
    if (!stack) stack = memalign(32, STACK);
    gys_begin(); st = 4;
  }
  if (st == 4) {                 // the account's money, before the page's code looks for it
    waiting(); if (!gys_ready()) return;
    st = 1; last = gettime(); if (!stack || LWP_CreateThread(&thread, opening, NULL, stack, STACK, 40) < 0) { st = 3; thread = LWP_THREAD_NULL; }
  }
  if (st == 1) { waiting(); last = gettime(); return; }
  if (thread != LWP_THREAD_NULL) { LWP_JoinThread(thread, NULL); thread = LWP_THREAD_NULL; }
  if (st == 3) {
    rect(0, 0, gW, GH, 0x0a0507ff); text(FY, 20, gW / 2, 200, AC, 0xfff6e8ff, "The casino couldn't open."); text_wrap(FY, 13, 40, 240, gW - 80, 17, 5, 0xc9b9a6ff, js_err);
    if (ui_button(gW / 2 - 90, 340, 180, 44, "Back", BT_WHITE) || any.down & B_B) { gyla_call(stack + STACK, js_close); st = 0; scene_go(shop_home); }
    return;
  }
  const u64 t = gettime(); now.dt = ticks_to_microsecs(t - last) / 1e6f; last = t;
  const Pad *p = &any; now.x = p->x; now.y = p->y; now.ptr = p->ptr; now.down = p->down; now.held = p->held; now.repeat = p->repeat; now.sx = p->sx; now.sy = p->sy;
  input_sideways(true); input_sticks(true); ui_nav(true);
  gyla_call(stack + STACK, turn);
#ifdef TRACE
  const u32 a = ticks_to_microsecs(gettime() - t);
#endif
  rect(0, 0, gW, GH, 0x0a0507ff); g3_draw();
#ifdef TRACE
  const u32 b = ticks_to_microsecs(gettime() - t);
#endif
  gyla_call(stack + STACK, js_ui);
  if (++quiet > 1800 && !(any.held & B_A)) {
    quiet = 0;
#ifdef TRACE
    struct mallinfo m = mallinfo(); const int was = m.uordblks / 1024; const u64 g = gettime();
#endif
    gyla_call(stack + STACK, js_tidy);
#ifdef TRACE
    extern int cv_many, geo_many; SYS_Report("GYLA has %d pictures, %d models; ", cv_many, geo_many); js_count(); m = mallinfo(); SYS_Report("GYLA tidied %d -> %d KB, %d us\n", was, (int)(m.uordblks / 1024), (int)ticks_to_microsecs(gettime() - g));
#endif
  }
  cv_tidy(); tune_frame(); gys_frame(false);
#ifdef TRACE
  if (gFrame % 60 == 0) { struct mallinfo m = mallinfo(); SYS_Report("GYLA code %d, drawing %d, panels %d us; %d shapes, %d corners, heap %d KB\n", (int)a, (int)(b - a), (int)(ticks_to_microsecs(gettime() - t) - b), g3_drawn, g3_tris, (int)(m.uordblks / 1024)); }
  if (js_err[0]) text_wrap(FS, 12, 20, 66, gW - 40, 15, 4, 0xff7a7aff, js_err);
#endif
  if (!more) { tune_end(); gys_frame(true); gyla_call(stack + STACK, js_close); st = 0; scene_go(shop_home); }
}
