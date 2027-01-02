#include "input.h"
#include "assets.h"
#include "gfx.h"
#include "save.h"
#include <string.h>
#include <wiiuse/wpad.h>

Pad pads[4], any;
bool gQuit, gPowerOff;
static bool sideways, sticks;
static int rum[4], hide[4], rep[4], aim[4];          // aim: how long it has been pointing at the TV (+) or away from it (-), in frames
static u32 prev_gc[4];
static Tex hand[4], shade;

static void on_power(void) { gQuit = gPowerOff = true; }
static void on_remote_power(s32 chan) { gQuit = gPowerOff = true; }
static void on_reset(u32 irq, void *ctx) { gQuit = true; }

void input_init(void) {
  PAD_Init();
  WPAD_Init();
  WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);
  WPAD_SetVRes(WPAD_CHAN_ALL, (int)gW, (int)GH);
  SYS_SetPowerCallback(on_power);
  SYS_SetResetCallback(on_reset);
  WPAD_SetPowerButtonCallback(on_remote_power);
  static const u8 *const pic[4] = {hand1_bin, hand2_bin, hand3_bin, hand4_bin};
  for (int i = 0; i < 4; i++) tex_load(&hand[i], unz(pic[i]), hand1_w, hand1_h, T_RGBA8);
  tex_load(&shade, unz(handshade_bin), handshade_w, handshade_h, T_I8);
  for (int i = 0; i < 4; i++) { pads[i].x = gW / 2; pads[i].y = GH / 2; hide[i] = 0; }
}

void input_sideways(bool on) { sideways = on; }
void input_sticks(bool on) { sticks = on; }

static u32 map_remote(u32 w, bool side) {
  u32 b = 0;
  if (w & WPAD_BUTTON_A) b |= B_A;
  if (w & WPAD_BUTTON_B) b |= B_B;
  if (w & WPAD_BUTTON_1) b |= B_1;
  if (w & WPAD_BUTTON_2) b |= B_2;
  if (w & WPAD_BUTTON_PLUS) b |= B_PLUS;
  if (w & WPAD_BUTTON_MINUS) b |= B_MINUS;
  if (w & WPAD_BUTTON_HOME) b |= B_HOME;
  if (w & WPAD_BUTTON_UP) b |= side ? B_LEFT : B_UP;
  if (w & WPAD_BUTTON_DOWN) b |= side ? B_RIGHT : B_DOWN;
  if (w & WPAD_BUTTON_LEFT) b |= side ? B_DOWN : B_LEFT;
  if (w & WPAD_BUTTON_RIGHT) b |= side ? B_UP : B_RIGHT;
  return b;
}
static u32 map_classic(u32 w) {
  u32 b = 0;
  if (w & WPAD_CLASSIC_BUTTON_A) b |= B_A | B_2;
  if (w & WPAD_CLASSIC_BUTTON_B) b |= B_B | B_1;
  if (w & (WPAD_CLASSIC_BUTTON_X | WPAD_CLASSIC_BUTTON_Y | WPAD_CLASSIC_BUTTON_FULL_L | WPAD_CLASSIC_BUTTON_FULL_R)) b |= B_MINUS;
  if (w & WPAD_CLASSIC_BUTTON_UP) b |= B_UP;
  if (w & WPAD_CLASSIC_BUTTON_DOWN) b |= B_DOWN;
  if (w & WPAD_CLASSIC_BUTTON_LEFT) b |= B_LEFT;
  if (w & WPAD_CLASSIC_BUTTON_RIGHT) b |= B_RIGHT;
  if (w & WPAD_CLASSIC_BUTTON_PLUS) b |= B_PLUS;
  if (w & WPAD_CLASSIC_BUTTON_MINUS) b |= B_MINUS;
  if (w & WPAD_CLASSIC_BUTTON_HOME) b |= B_HOME;
  return b;
}
static u32 map_gc(u32 w) {
  u32 b = 0;
  if (w & PAD_BUTTON_A) b |= B_A | B_2;
  if (w & PAD_BUTTON_B) b |= B_B | B_1;
  if (w & (PAD_BUTTON_X | PAD_BUTTON_Y | PAD_TRIGGER_L | PAD_TRIGGER_R)) b |= B_MINUS;
  if (w & PAD_BUTTON_UP) b |= B_UP;
  if (w & PAD_BUTTON_DOWN) b |= B_DOWN;
  if (w & PAD_BUTTON_LEFT) b |= B_LEFT;
  if (w & PAD_BUTTON_RIGHT) b |= B_RIGHT;
  if (w & PAD_BUTTON_START) b |= B_PLUS;
  if (w & PAD_TRIGGER_Z) b |= B_HOME;
  return b;
}

static void move_hand(int i, float dx, float dy) {
  Pad *p = &pads[i];
  p->x += dx; p->y += dy;
  if (p->x < 0) p->x = 0;
  if (p->x > gW) p->x = gW;
  if (p->y < 0) p->y = 0;
  if (p->y > GH) p->y = GH;
  p->ptr = true; hide[i] = 240;
}

static void stick(const struct joystick_t *j, float *x, float *y) {
  float m = j->mag > 1 ? 1 : j->mag, a = j->ang * 3.14159265f / 180;
  *x = *y = 0;
  if (m < .15f || j->mag > 1.6f) return;                 // at rest, or not read yet
  m = (m - .15f) / .85f;
  *x = __builtin_sinf(a) * m; *y = -__builtin_cosf(a) * m;
}
void input_update(void) {
  u32 gcs = PAD_ScanPads();
  WPAD_ScanPads();
  memset(&any, 0, sizeof any);
  for (int i = 0; i < 4; i++) {
    Pad *p = &pads[i];
    WPADData *w = WPAD_Data(i);
    u32 held = 0, type = 0;
    p->on = p->remote = p->ir = p->stick = false;
    p->sx = p->sy = p->rx = p->ry = 0;
    if (WPAD_Probe(i, &type) == WPAD_ERR_NONE) {
      bool cc = type == WPAD_EXP_CLASSIC;
      p->on = true;
      p->remote = type != WPAD_EXP_CLASSIC;
      aim[i] = w->ir.valid ? (aim[i] < 0 ? 1 : aim[i] + 1) : (aim[i] > 0 ? -1 : aim[i] - 1);
      // never turn the control pad round while it's pressed
      if (!sideways || !p->remote) p->side = false;
      else if (!(w->btns_h & (WPAD_BUTTON_UP | WPAD_BUTTON_DOWN | WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT))) { if (aim[i] > 15) p->side = false; else if (aim[i] < -15) p->side = true; }
      held |= map_remote(w->btns_h & 0xffff, p->side);
      if (cc) {
        held |= map_classic(w->btns_h & 0xffff0000);
        if (w->btns_h & WPAD_CLASSIC_BUTTON_ZL || w->btns_h & WPAD_CLASSIC_BUTTON_FULL_L) held |= B_C;
        if (w->btns_h & WPAD_CLASSIC_BUTTON_ZR || w->btns_h & WPAD_CLASSIC_BUTTON_FULL_R) held |= B_Z;
        stick(&w->exp.classic.ljs, &p->sx, &p->sy);
        stick(&w->exp.classic.rjs, &p->rx, &p->ry);
        p->stick = true;
        if (!sticks && (p->sx || p->sy)) move_hand(i, p->sx * 9, p->sy * 9);
      } else if (type == WPAD_EXP_NUNCHUK) {
        if (w->btns_h & WPAD_NUNCHUK_BUTTON_C) held |= B_C;
        if (w->btns_h & WPAD_NUNCHUK_BUTTON_Z) held |= B_Z;
        stick(&w->exp.nunchuk.js, &p->sx, &p->sy);
        p->stick = true;
        if (!sticks) held |= (p->sx > .6f ? B_RIGHT : p->sx < -.6f ? B_LEFT : 0) | (p->sy > .6f ? B_DOWN : p->sy < -.6f ? B_UP : 0);
      }
      if (w->ir.valid) { p->x = w->ir.x; p->y = w->ir.y; p->ptr = p->ir = true; hide[i] = 12; }
    }
    // the hand turns with the remote, and straightens up when something else moves it
    float turn = (p->ir ? w->orient.roll * 3.14159265f / 180 : 0) - p->roll;
    while (turn > 3.14159265f) turn -= 6.2831853f;
    while (turn < -3.14159265f) turn += 6.2831853f;
    if (p->ir || hide[i] > 12) p->roll += turn * .25f;
    if (gcs >> i & 1 || PAD_ButtonsHeld(i) || PAD_StickX(i) || PAD_StickY(i)) {
      held |= map_gc(PAD_ButtonsHeld(i));
      float sx = PAD_StickX(i) / 80.0f, sy = PAD_StickY(i) / 80.0f;
      p->on = true;
      if (PAD_ButtonsHeld(i) & PAD_TRIGGER_L) held |= B_C;
      if (PAD_ButtonsHeld(i) & PAD_TRIGGER_R) held |= B_Z;
      p->stick = true;
      if (sx * sx + sy * sy > 0.04f) { p->sx = sx > 1 ? 1 : sx < -1 ? -1 : sx; p->sy = sy > 1 ? -1 : sy < -1 ? 1 : -sy; if (!sticks) move_hand(i, sx * 9, -sy * 9); }
      p->rx = PAD_SubStickX(i) / 70.0f; p->ry = -PAD_SubStickY(i) / 70.0f;
      if (p->rx * p->rx + p->ry * p->ry < .05f) p->rx = p->ry = 0;
    }
#ifdef TRACE
    if (i && PAD_ButtonsHeld(i) & PAD_BUTTON_X) { p->on = false; held = 0; }      // for tests: this remote is off while X is held
    if (i && p->on && !p->remote) {             // for tests in an emulator: a GameCube controller stands in for another Wii Remote, its stick pointing
      extern u32 gFrame;
      p->remote = p->ir = p->ptr = true; p->stick = false; hide[i] = 12;
      p->x = gW / 2 + PAD_StickX(i) * gW / 200; p->y = GH / 2 - PAD_StickY(i) * GH / 200;
      if (gFrame % 6 == 3) SYS_Report("PAD%d %d %d\n", i + 1, (int)p->x, (int)p->y);
    }
#endif
    if (hide[i] > 0) hide[i]--; else p->ptr = false;
    p->down = held & ~prev_gc[i];
    p->held = held;
    prev_gc[i] = held;
    u32 dirs = held & (B_UP | B_DOWN | B_LEFT | B_RIGHT);
    p->repeat = p->down;
    if (dirs && !(p->down & dirs)) { if (++rep[i] >= 11 && (rep[i] - 11) % 3 == 0) p->repeat |= dirs; } else rep[i] = 0;
    any.on |= p->on; any.down |= p->down; any.held |= p->held; any.repeat |= p->repeat;
    if (rum[i] > 0 && --rum[i] == 0) WPAD_Rumble(i, 0);
  }
}

void input_warp(int i, float x, float y) { pads[i].x = x; pads[i].y = y; pads[i].ptr = true; hide[i] = 1200; }

void rumble(int i, int frames) { if (i >= 0 && i < 4 && pads[i].remote && !save.no_rumble) { WPAD_Rumble(i, 1); rum[i] = frames; } }

static bool no_hands;
void input_no_hands(void) { no_hands = true; }
void input_draw_hands(void) {
  if (no_hands) { no_hands = false; return; }
  static const float size[3] = {.9f, .68f, 1.15f};
  const float k = size[save.ptr % 3], w = HAND_UNITS_W * k, h = HAND_UNITS_H * k, ox = HAND_TIP_X * k, oy = HAND_TIP_Y * k;
  for (int i = 3; i >= 0; i--) {
    Pad *p = &pads[i];
    if (!p->ptr) continue;
    // the fingertip is what points; the shadow falls the same way however the hand is turned
    tex_turn(&shade, p->x + 4, p->y + 5, ox, oy, w, h, p->roll, true, 0x0000006c);
    tex_turn(&hand[i], p->x, p->y, ox, oy, w, h, p->roll, false, 0xffffffff);
  }
}
