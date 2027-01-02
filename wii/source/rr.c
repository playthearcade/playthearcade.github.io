// Russian Roulette and Buckshot Roulette, as on the website: a table, a lamp and a stranger. Point and press A for the buttons, hold A (or B) to squeeze
// the trigger. What happens is in rrgame.c, the room in rr3d.c, and the website's own tables online in rrnet.c.
#include "assets.h"
#include "board.h"
#include "input.h"
#include "net.h"
#include "pack.h"
#include "rrgame.h"
#include "rules.h"
#include "save.h"
#include "shop.h"
#include "ui.h"
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INK_   0xf2ebe2ffu
#define MUTED  0xa99d90ffu
#define GOLD   0xe2b04affu
#define GOLDHI 0xffd27affu
#define PANEL  0x0e0a09e6u
#define PILL   0x0a0706b8u
#define LINE_  0xffffff1au
#define LIVE_  0xff6a6affu
#define BLANK_ 0x7fb0ffffu
enum { NONE_, MAIN, MODE, ONLINE, WIP, HOWTO, SETTINGS, PAUSE };
#define MAGIC 0x52523031u                         // RR01

RrSave R;
static int scr, from, page; static bool open_, left_, typing, waiting, armed, bad, asked, fresh_;
static char status[200]; static double now;
static Tex t_big, t_small, t_icon, *t_grain, *t_splat;
static struct { float x, y, r, a, d, w; } blob[18];
void rr_keep(void) { R.magic = MAGIC; file_write("rr", &R, sizeof R); }

// ---------- pieces ----------
static void soft(float x, float y, float w, float h, float r, Col c) { rrect(x, y, w, h, r, c, c); }
static void frame(float x, float y, float w, float h, float r, Col line, Col fill) {
  soft(x, y, w, h, r, fill);
  if (r > h / 2) r = h / 2;
  gfx_once(true);
  rect(x + r, y, w - 2 * r, 1, line); rect(x + r, y + h - 1, w - 2 * r, 1, line); rect(x, y + r, 1, h - 2 * r, line); rect(x + w - 1, y + r, 1, h - 2 * r, line);
  float p[7][2];
  for (int c = 0; c < 4; c++) { const float cx = c & 1 ? x + w - r : x + r, cy = c & 2 ? y + h - r : y + r, a0 = c == 0 ? 3.14159f : c == 1 ? 4.71239f : c == 3 ? 0 : 1.5708f; for (int i = 0; i < 7; i++) { const float a = a0 + i * .261799f; p[i][0] = cx + cosf(a) * (r - .5f); p[i][1] = cy + sinf(a) * (r - .5f); } stroke(p, 7, 1, line, NULL); }
  gfx_once(false);
}
static float spaced_w(Font f, float px, float em, const char *s) { float w = text_w(f, px, s) - em * px; for (const char *q = s; *q; q++) if ((*q & 0xc0) != 0x80) w += em * px; return w; }
static void spaced(Font f, float px, float em, float x, float y, Align a, Col c, const char *s) {
  const float w = spaced_w(f, px, em, s); x -= a == AC ? w / 2 : a == AR ? w : 0;
  while (*s) { char b[5] = {0}; int n = 1; b[0] = *s; while ((s[n] & 0xc0) == 0x80 && n < 4) { b[n] = s[n]; n++; } text(f, px, x, y, AL, c, b); x += text_w(f, px, b) + em * px; s += n; }
}
static void caps(char *o, int n, const char *s) { snprintf(o, n, "%s", s); for (; *o; o++) if (*o >= 'a' && *o <= 'z') *o -= 32; }
static void icon(int i, float x, float y, float s, Col c) { float p[4][2] = {{x - s / 2, y - s / 2}, {x + s / 2, y - s / 2}, {x + s / 2, y + s / 2}, {x - s / 2, y + s / 2}}; const float u = i % 6 / 6.0f, v = i / 6 / 2.0f; tex_part(&t_icon, p, u, v, u + 1 / 6.0f, v + .5f, c); }
// words in the middle of x, with \1 gold, \2 red, \3 blue and \4 back to normal; over: draws it all in this colour instead. How many lines it took
static int rich(Font f, float px, float x, float y, float w, float line, Col c, Col over, const char *s) {
  struct { char t[64]; float w; Col c; bool glue; } k[48]; int n = 0; Col cur = c; bool glue = false;
  while (*s && n < 48) {
    int m = 0;
    while (*s && *s != ' ' && (u8)*s > 4 && m < 60) k[n].t[m++] = *s++;
    if (m) { k[n].t[m] = 0; k[n].w = text_w(f, px, k[n].t); k[n].c = cur; k[n].glue = glue; n++; glue = true; }
    if (*s == ' ') { glue = false; s++; } else if (*s && (u8)*s <= 4) { cur = *s == 1 ? GOLDHI : *s == 2 ? LIVE_ : *s == 3 ? BLANK_ : c; s++; }
  }
  const float sp = text_w(f, px, " "); int lines = 0;
  for (int i = 0; i < n; lines++) {
    float t = k[i].w; int j = i + 1;
    while (j < n && t + k[j].w + (k[j].glue ? 0 : sp) <= w) { t += k[j].w + (k[j].glue ? 0 : sp); j++; }
    float a = x - t / 2;
    for (; i < j; i++) { text(f, px, a, y + lines * line, AL, over ? over : k[i].c, k[i].t); a += k[i].w + (i + 1 < n && !k[i + 1].glue ? sp : 0); }
  }
  return lines;
}
typedef enum { PLAIN, GOLDEN, BAD_ } Look;
static bool button(float x, float y, float w, float h, const char *t, int l, bool on) {
  float g = 0; const bool hit = on && ui_hot(x, y, w, h, &g, NULL);
  gfx_push(0, 0, 1, on ? 1 : .45f);
  if (l == PLAIN) frame(x, y, w, h, 14, lerpc(LINE_, GOLD, g), 0x1e1613e6);
  else { rrect(x, y, w, h, 14, l == GOLDEN ? 0xffe2a0ff : 0xff8a8aff, l == GOLDEN ? 0xffe2a0ff : 0xff8a8aff); rrect(x + 1, y + 1, w - 2, h - 2, 13, l == GOLDEN ? lerpc(0xf3c45eff, 0xffdf92ff, g) : lerpc(0xb3262dff, 0xd8434bff, g), l == GOLDEN ? lerpc(0xc88f26ff, 0xe4aa3eff, g) : lerpc(0x7e141aff, 0xa31f27ff, g)); }
  if (l == GOLDEN) { float px = h > 40 ? 20 : 17; while (spaced_w(FX, px, .05f, t) > w - 16) px -= .5f; spaced(FX, px, .05f, x + w / 2, y + h / 2, AC, 0x2a1604ff, t); } else text_fit(FY, h > 36 ? 17 : 15.5f, x + w / 2, y + h / 2, w - 16, AC, l == BAD_ ? 0xffffffff : INK_, t);
  gfx_pop();
  if (hit) snd("ui", 1);
  return hit;
}
static void stat(float x, float y, float w, int v, const char *l) { char b[24]; frame(x, y, w, 54, 12, LINE_, PANEL); caps(b, sizeof b, l); textf(FX, 23, x + w / 2, y + 20, AC, GOLDHI, "%d", v); float px = 11.5f; while (spaced_w(FY, px, .1f, b) > w - 8) px -= .5f; spaced(FY, px, .1f, x + w / 2, y + 41, AC, MUTED, b); }
static void pill(float x, float y, const char *t) { const float w = spaced_w(FY, 14, .05f, t) + 26; frame(x - w / 2, y - 13, w, 26, 13, 0xe2b04a66, 0xe2b04a24); spaced(FY, 14, .05f, x, y, AC, GOLDHI, t); }
static bool back_(void) { return (any.down & (B_B | B_HOME)) != 0; }
// something in the middle of the screen and something else at its corners; where: 0 in the middle, 1 in a corner
static void round_(Col (*f)(float where)) {
  enum { NX = 20, NY = 12 }; Col c[NY + 1][NX + 1];
  for (int j = 0; j <= NY; j++) for (int i = 0; i <= NX; i++) { const float a = i * 2.0f / NX - 1, b = j * 2.0f / NY - 1; c[j][i] = f(sqrtf((a * a + b * b) / 2)); }
  const float w = gW / NX, h = GH / NY;
  for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) if ((c[j][i] | c[j][i + 1] | c[j + 1][i] | c[j + 1][i + 1]) & 255) grad4(i * w, j * h, w, h, c[j][i], c[j][i + 1], c[j + 1][i + 1], c[j + 1][i]);
}
typedef struct { float r, g, b, a; } Mix;
static void over_(Mix *m, float r, float g, float b, float a) { const float k = a * (1 - m->a); m->r += r * k; m->g += g * k; m->b += b * k; m->a += k; }      // under what's there already
static Col mixed(const Mix *m) { const float a = m->a > .001f ? m->a : 1; return (Col)clampf(m->r / a, 0, 255) << 24 | (Col)clampf(m->g / a, 0, 255) << 16 | (Col)clampf(m->b / a, 0, 255) << 8 | (Col)(m->a * 255 + .5f); }
#define RAMP(from) clampf((t - (from)) / (1 - (from)), 0, 1)
static Col closing_in(float t) {                  // the dark, the closer the more stressed you are
  Mix m = {0, 0, 0, 0}; const float s = W.stress, d = W.dark;
  over_(&m, 0, 0, 0, RAMP(.55f - s * .22f) * (.55f + s * .35f)); over_(&m, 120, 0, 0, RAMP(.5f) * s * .28f); over_(&m, 50, 0, 0, d * lerpf(.25f, .6f, RAMP(.3f)));
  return mixed(&m);
}
static Col behind_menu(float t) { Mix m = {0, 0, 0, 0}; over_(&m, 8 * (1 - t), 5 * (1 - t), 4 * (1 - t), lerpf(.55f, .85f, t)); return mixed(&m); }
static Col behind_end(float t) { Mix m = {0, 0, 0, 0}; over_(&m, 20 * (1 - t), 0, 0, lerpf(.55f, .92f, t)); return mixed(&m); }

// ---------- during a game ----------
static void splats(void) {                         // his blood round the top edges of your screen
  if (!H.blood.on) { for (int i = 0; i < 18; i++) { const bool side = i > 11; blob[i].r = side ? rnd(.013f, .03f) * gW : rnd(.013f, .034f) * gW; blob[i].x = side ? (i & 1 ? gW : 0) + rnd(-.02f, .02f) * gW : rnd(0, gW); blob[i].y = side ? rnd(0, GH * .25f) : rnd(-.02f * gW, GH * .06f); blob[i].a = rnd(0, 6.28f); blob[i].d = 0; blob[i].w = rnd(2, 6); } return; }
  for (int i = 0; i < 18; i++) {
    const Col c = alpha(i % 3 ? 0x5e020aff : 0x4a0107ff, H.blood.op);
    if (!rr_paused && blob[i].d < 1) blob[i].d = fminf(1, blob[i].d + .012f);
    if (i % 2) { const float l = blob[i].r * (.6f + 2.2f * blob[i].d * (i % 5) / 4); rect(blob[i].x - blob[i].w / 2, blob[i].y, blob[i].w, l, c); circle(blob[i].x, blob[i].y + l, blob[i].w * .62f, c); }
    tex_turn(t_splat, blob[i].x, blob[i].y, blob[i].r * 1.7f, blob[i].r * 1.7f, blob[i].r * 3.4f, blob[i].r * 3.4f, blob[i].a, true, c);
  }
}
static bool squeeze(void) {                        // any controller's A or B, pressed since the button came up
  static u32 mine[4]; static bool up;
  if (!H.hold) { up = false; return false; }
  if (!up) { memset(mine, 0, sizeof mine); up = true; }
  bool d = false; const u32 keys = B_A | B_B | B_2 | B_1;
  for (int i = 0; i < 4; i++) { mine[i] |= pads[i].down & keys; mine[i] &= pads[i].held; if (pads[i].ptr && pads[i].x > gW - 130 && pads[i].y < 64) mine[i] = 0; d |= mine[i] != 0; }
  return d;
}
static bool hud(bool on) {                         // true: the menu's been asked for
  static const char *const SHORT[IT_N] = {"Glass", "Cuffs", "Saw", "Beer", "Cigarettes"};
  char b[100]; bool menu = false;
  ui_block(!on);
  if (H.on) {
    { const char *n = H.online ? "ONLINE WINS" : "WIN STREAK"; char m[24]; snprintf(m, sizeof m, H.online ? H.best == 1 ? "%d game" : "%d games" : "Best %d", H.best); const float w = spaced_w(FY, 11.5f, .18f, n) + 28; frame(26, 20, w, 72, 14, 0xe2b04a59, PILL); spaced(FY, 11.5f, .18f, 40, 34, AL, MUTED, n); const float k = H.bump > 0 ? 1 + .35f * sinf(H.bump / .6f * PI_) : 1; textf(FX, 28 * k, 40, 56, AL, lerpc(GOLDHI, 0xffffffff, (k - 1) * 2.8f), "%d", H.streak); text(FY, 13.5f, 40, 79, AL, MUTED, m); }
    if (H.opp[0]) { caps(b, sizeof b, H.opp); float px = 13.5f; const float most = gW - 330; while (spaced_w(FY, px, .12f, b) > most && px > 9) px -= .5f; const float w = spaced_w(FY, px, .12f, b) + 26; frame(gW / 2 - w / 2 + 12, 22, w, 27, 13.5f, LINE_, PILL); spaced(FY, px, .12f, gW / 2 + 12, 35.5f, AC, 0xd8cfc4ff, b); }
    { float g = 0; if (ui_hot(gW - 112, 20, 86, 36, &g, NULL)) menu = true; frame(gW - 112, 20, 86, 36, 12, lerpc(LINE_, GOLD, g), PILL); rect(gW - 99, 33, 13, 2, INK_); rect(gW - 99, 37.5f, 13, 2, INK_); rect(gW - 99, 42, 13, 2, INK_); text(FY, 15, gW - 80, 38, AL, INK_, "Menu"); }
    if (H.bs && B.N) {                             // everyone's charges
      float nw = 30; for (int i = 0; i < B.N; i++) { const float w = B.P[i].me ? text_w(FY, 13, "YOU") + 6 : fminf(90, text_w(FY, 13, B.P[i].name) * 1.25f + 8); if (w > nw) nw = w; }
      const float bw = B.max * 16 + 4, w = nw + bw + 24, x = gW - 26 - w; frame(x, 64, w, B.N * 21 + 12, 12, LINE_, PILL);
      for (int k = 0, r = 0; k < 2; k++) for (int i = 0; i < B.N; i++) {       // in a duel you come second, at a round table in turn order
        const Player *p = &B.P[i]; if (B.N > 2 ? k : p->me != k) continue;
        const float y = 64 + 16.5f + r++ * 21; const bool gone = p->out || p->gone; gfx_push(0, 0, 1, gone ? .4f : 1); caps(b, sizeof b, p->me ? "You" : p->name); text_fit(FY, 13, x + 11, y, nw, AL, B.cur == p && B.N > 2 ? GOLDHI : MUTED, b);
        if (p->gone) text(FY, 11.5f, x + w - 11, y, AR, MUTED, "LEFT"); else for (int j = 0; j < B.max; j++) icon(5, x + w - bw - 2 + j * 16 + 6, y, 17, j < p->hp ? 0xffffffff : 0x40404060);
        gfx_pop();
      }
    }
  }
  if (H.big_a > 0) {
    gfx_push(0, H.bs ? 24 : 0, 1, H.big_a); const Col c = H.big_col == 1 ? GOLDHI : H.big_col == 2 ? 0xff3b3bff : H.big_col == 3 ? 0x5aa8ffff : INK_;
    float px = gW > 700 ? 66 : 54; const float room = gW - (H.bs && B.N > 2 ? 330 : 60); while (spaced_w(FX, px, .04f, H.big) > room) px -= 1;
    spaced(FX, px, .04f, gW / 2 + 1, 136, AC, 0x000000a0, H.big); spaced(FX, px, .04f, gW / 2, 131, AC, c, H.big);
    if (H.small[0]) { text_fit(FY, 21, gW / 2, 182, gW - 60, AC, 0x000000ff, H.small); text_fit(FY, 21, gW / 2, 180, gW - 60, AC, INK_, H.small); } gfx_pop();
  }
  const bool party = H.opts > 2;
  const float sy = party && H.chips && B.me && B.me->nitems ? 236 : H.chips ? 262 : 277, sw = fminf(700, gW - 60);
  if (H.say_a > 0) { gfx_push(0, 0, 1, H.say_a); rich(FY, 21, gW / 2, sy + 2, sw, 28, INK_, 0x000000ff, H.say); rich(FY, 21, gW / 2 + 1, sy + 1, sw, 28, INK_, 0x00000099, H.say); rich(FY, 21, gW / 2, sy, sw, 28, INK_, 0, H.say); gfx_pop(); }
  if (H.opts) {
    const float e = 1 - powf(1 - clampf(H.ask_t / .35f, 0, 1), 3); gfx_push(0, 14 * (1 - e), 1, e);
    const int items = H.chips && B.me ? B.me->nitems : 0; float w[7], px = H.opts > 4 ? 17 : 19.5f, rows[2] = {0, 0}; int cut = H.opts > 4 ? (H.opts + 1) / 2 : H.opts;
    for (;;) { rows[0] = rows[1] = -12; for (int i = 0; i < H.opts; i++) { w[i] = fmaxf(H.opts > 3 ? 100 : 150, spaced_w(FX, px, .05f, H.opt[i].text) + (H.opts > 3 ? 30 : 48)); rows[i >= cut] += w[i] + 12; } if (fmaxf(rows[0], rows[1]) <= gW - 44 || px < 9) break; px -= .5f; }
    const bool two = cut < H.opts; const float bh = two ? 42 : 56, by = two ? 354 : H.chips ? 392 : 380;
    caps(b, sizeof b, H.ask); spaced(FY, 13.5f, .16f, gW / 2, (items ? by - 46 : by) - 17, AC, 0x000000ff, b); spaced(FY, 13.5f, .16f, gW / 2, (items ? by - 46 : by) - 18, AC, 0xc9beb1ff, b);
    if (items) {
      float cw[IT_N], t = -7; for (int i = 0; i < IT_N; i++) { const int n = chip_count(i); cw[i] = n ? 44 + text_w(FY, 14.5f, SHORT[i]) + (n > 1 ? 22 : 0) : 0; if (n) t += cw[i] + 7; }
      const float k = fminf(1, (gW - 40) / t); float x = gW / 2 - t * k / 2; const float cy = by - 44;
      for (int i = 0; i < IT_N; i++) {
        const int n = chip_count(i); if (!n) continue;
        const bool off = chip_off(i); float g = 0; const bool hit = ui_hot(x, cy, cw[i] * k, 35, &g, NULL);
        gfx_push(0, 0, 1, off ? .45f : 1); frame(x, cy, cw[i] * k, 35, 10, lerpc(0xffffff33, GOLD, g), 0x18110fe6); icon(i, x + 20 * k, cy + 17.5f, 22, 0xffffffff); text_fit(FY, 14.5f, x + 35 * k, cy + 17.5f, (cw[i] - (n > 1 ? 62 : 40)) * k, AL, INK_, SHORT[i]); if (n > 1) textf(FY, 14.5f, x + cw[i] * k - 9, cy + 17.5f, AR, GOLDHI, "×%d", n); gfx_pop();
        if (hit) { if (off) { snprintf(H.say, sizeof H.say, "%s", i == IT_CIGS ? "You already have all your charges." : i == IT_SAW ? "The barrel is already sawn off." : "You can’t use the handcuffs right now."); H.saying = true; H.say_t = 2; } else H.answer = ACT_ITEM + i; }
        x += (cw[i] + 7) * k;
      }
    }
    for (int i = 0, r = 0; r < 2; r++) { float x = gW / 2 - rows[r] / 2; const float y = by + r * (bh + 8); for (; i < (r ? H.opts : cut); i++) {
      float g = 0; if (!i) ui_first();
      const bool hit = ui_hot(x, y, w[i], bh, &g, NULL); const int l = H.opt[i].look; soft(x, y + 5, w[i], bh, 16, 0x00000080);
      if (!l) frame(x, y, w[i], bh, 16, lerpc(0xffffff29, GOLD, g), 0x18110feb); else { soft(x, y, w[i], bh, 16, l == 1 ? 0xffe2a0ff : 0xff8a8aff); rrect(x + 1, y + 1, w[i] - 2, bh - 2, 15, l == 1 ? lerpc(0xf3c45eff, 0xffdf92ff, g) : lerpc(0xb3262dff, 0xd8434bff, g), l == 1 ? lerpc(0xc88f26ff, 0xe4aa3eff, g) : lerpc(0x7e141aff, 0xa31f27ff, g)); }
      spaced(FX, px, .05f, x + w[i] / 2, y + bh / 2, AC, l == 1 ? 0x2a1604ff : l == 2 ? 0xffffffff : INK_, H.opt[i].text); if (hit) H.answer = i; x += w[i] + 12; } }
    gfx_pop();
  }
  if (H.hold) {
    const float x = gW / 2, y = 394, k = .5f - .5f * cosf(now * 2 * PI_ / 1.1f); ui_first(); ui_area(x - 50, y - 50, 100, 100);
    for (int i = 4; i > 0; i--) circle(x, y + 2, 52 + i * 7, 0xa0000000 | (u32)(14 + 12 * k));
    circle(x, y, 52, 0x8c2c2cff); circle(x, y, 50, 0x3c080aff);
    if (H.hold_p > 0) { float p[33][2]; const int n = 2 + H.hold_p * 30; for (int i = 0; i < n; i++) { const float a = -PI_ / 2 + H.hold_p * 2 * PI_ * i / (n - 1); p[i][0] = x + cosf(a) * 53; p[i][1] = y + sinf(a) * 53; } stroke(p, n, 6, 0xff3b3bff, NULL); }
    spaced(FX, 14.5f, .05f, x, y - 9, AC, 0xffffffff, "HOLD TO"); spaced(FX, 14.5f, .05f, x, y + 9, AC, 0xffffffff, "SQUEEZE");
  }
  ui_block(false);
  return menu && on;
}

// ---------- menus ----------
static const char *const MODES[2] = {"Russian Roulette", "Buckshot Roulette"};
static void leave(void) { rr_title(); rn_leave(); rr3_free(); left_ = true; open_ = false; input_sideways(false); ui_nav(true); scene_go(shop_home); }
static void main_menu(void) {
  const bool wide = gW > 700; const float lx = wide ? gW * .29f : 165, lw = wide ? 400 : 290, rx = wide ? gW * .56f : 332, rw = wide ? 300 : 276;
  float px = wide ? 72 : 54; while (text_w(FX, px, "ROULETTE") > lw) px -= 1;
  text(FX, px, lx, 103, AC, 0x000000b0, "RUSSIAN"); text(FX, px, lx, 100, AC, INK_, "RUSSIAN"); text(FX, px, lx, 103 + px * .95f, AC, 0x000000b0, "ROULETTE"); text(FX, px, lx, 100 + px * .95f, AC, 0xc41e2aff, "ROULETTE");
  const int n = text_wrap_mid(FY, 17, lx, 156 + px * .95f, lw - 20, 22, 4, MUTED, R.bs ? "A shotgun, live and blank shells, and a dealer who wants you dead. Survive three rounds." : "Six chambers. One bullet. How long can you keep sitting at this table?");
  char b[60]; snprintf(b, sizeof b, "Mode: %s", MODES[R.bs]); pill(lx, 162 + px * .95f + n * 22 + 10, b);
  const int v[4] = {R.bs ? R.bsStreak : R.streak, R.bs ? R.bsBest : R.best, R.bs ? R.bsWins : R.wins, R.bs ? R.bsGames : R.games}; static const char *const L[4] = {"Streak", "Best", "Wins", "Games"}; const float sw = (fminf(lw, 360) - 24) / 4, sx = lx - fminf(lw, 360) / 2;
  for (int i = 0; i < 4; i++) stat(sx + i * (sw + 8), 372, sw, v[i], L[i]);
  ui_first();
  if (button(rx, 78, rw, 54, "Sit down", GOLDEN, true)) { if (R.bs && !R.seen_wip) scr = WIP; else { scr = NONE_; rr_sit_down(); } }
  { float g = 0; if (ui_hot(rx, 144, rw, 48, &g, NULL)) { snd("ui", 1); scr = ONLINE; status[0] = 0; bad = false; } rrect(rx, 144, rw, 48, 14, lerpc(0x8a6a35ff, GOLD, g), lerpc(0x7a5c2cff, GOLD, g)); rrect(rx + 1, 145, rw - 2, 46, 13, 0x462812ff, 0x28160cff); const float w = text_w(FY, 17, "Play online"); circle(rx + rw / 2 - w / 2 - 3, 168, 8, 0x3ddc8433); circle(rx + rw / 2 - w / 2 - 3, 168, 4.5f, 0x3ddc84ff); text(FY, 17, rx + rw / 2 + 10, 168, AC, INK_, "Play online"); }
  if (button(rx, 204, rw, 48, "Change gamemode", PLAIN, true)) scr = MODE;
  if (button(rx, 264, rw, 48, "How to play", PLAIN, true)) { scr = HOWTO; page = 0; }
  if (button(rx, 324, rw, 48, "Settings", PLAIN, true)) { scr = SETTINGS; armed = asked = false; }
  if (button(rx, 384, rw, 48, "Back to The Arcade", PLAIN, true) || back_()) leave();
}
static void mode_menu(void) {
  text(FX, 34, gW / 2, 74, AC, INK_, "Game mode"); const float w = fminf(600, gW - 60), x = gW / 2 - w / 2;
  static const char *const T[2] = {"A revolver with one bullet in six chambers. A coin toss decides who goes first, and every pull is a 1 in 6 chance.", "A shotgun loaded with live and blank shells, health charges and items. Beat the dealer in all three rounds."};
  for (int i = 0; i < 2; i++) {
    const float y = 112 + i * 118; float g = 0; if (i == R.bs) ui_first(); const bool hit = ui_hot(x, y, w, 106, &g, NULL);
    frame(x, y, w, 106, 14, R.bs == i ? GOLD : lerpc(LINE_, GOLD, g * .7f), PANEL); if (R.bs == i) { soft(x + 1, y + 1, w - 2, 104, 13, 0xe2b04a1f); frame(x + 1, y + 1, w - 2, 104, 13, GOLD, 0); }
    icon(i ? 7 : 6, x + 38, y + 36, 40, 0xffffffff); text(FX, 21, x + 74, y + 27, AL, INK_, MODES[i]); text_wrap(FY, 16, x + 74, y + 53, w - 92, 20, 3, 0xd9cfc4ff, T[i]);
    if (hit) { snd("ui", 1); R.bs = i; rr_keep(); rr_reset_table(false); W.look_to = W.look = v3(0, .95f, -.35f); scr = MAIN; }
  }
  if (button(gW / 2 - 160, 366, 320, 46, "Back", PLAIN, true) || back_()) scr = MAIN;
}
static void wip(void) {
  text(FX, 34, gW / 2, 120, AC, INK_, "Work in progress"); const float w = fminf(560, gW - 60), x = gW / 2 - w / 2; frame(x, 156, w, 110, 16, LINE_, PANEL);
  text_fit(FY, 18, gW / 2, 186, w - 30, AC, INK_, "Buckshot Roulette is still a work in progress."); text_wrap_mid(FY, 16, gW / 2, 216, w - 50, 21, 2, 0xd9cfc4ff, "You could run into bugs or glitches while you play it. Thanks for trying it out early.");
  ui_first(); if (button(gW / 2 - 160, 286, 320, 52, "OK", GOLDEN, true)) { R.seen_wip = 1; rr_keep(); scr = NONE_; rr_sit_down(); }
  if (button(gW / 2 - 160, 350, 320, 46, "Back", PLAIN, true) || back_()) scr = MAIN;
}
static int line_(float x, float y, float w, const char *t) { circle(x + 4, y, 2.5f, GOLD); return text_wrap(FY, 15.5f, x + 16, y, w - 16, 19, 6, 0xd9cfc4ff, t) * 19 + 6; }
static void how(void) {
  const float w = fminf(720, gW - 50), x = gW / 2 - w / 2; static const char *const H_[3] = {"Controls", "Russian Roulette", "Buckshot Roulette"};
  text(FX, 30, gW / 2, 48, AC, INK_, "How to play"); frame(x, 74, w, 326, 16, LINE_, PANEL); text(FX, 19, x + 20, 98, AL, INK_, H_[page]); textf(FY, 14, x + w - 20, 98, AR, MUTED, "%d of 3", page + 1);
  float y = 126; const float lx = x + 20, lw = w - 40;
  if (page == 0) {
    y += line_(lx, y, lw, "Point at a button and press A. With no pointing, the + Control Pad moves between buttons.");
    y += line_(lx, y, lw, "Squeezing the trigger: press and hold A or B, wherever you point. Let go and the hammer eases back down.");
    y += line_(lx, y, lw, "Wii Remote sideways: the + Control Pad moves, 2 presses a button, and holding 2 or 1 squeezes.");
    y += line_(lx, y, lw, "Nunchuk, Classic Controller and GameCube Controller: the stick moves the hand, A presses, and A or B squeezes.");
    y += line_(lx, y, lw, "+ opens the menu. Leaving the table in the middle of a game counts as a loss.");
    line_(lx, y, lw, "Online, you and the website’s players sit at the same tables. You have 30 seconds for each turn.");
  } else if (page == 1) {
    y += line_(lx, y, lw, "You sit across a table from a stranger. Between you lies a revolver with one bullet in six chambers.");
    y += line_(lx, y, lw, "A coin decides who shoots first. Call it right and you choose. Call it wrong and the stranger chooses.");
    y += line_(lx, y, lw, "Before every turn the cylinder is spun, so every pull of the trigger has a 1 in 6 chance of being the bullet.");
    y += line_(lx, y, lw, "An empty chamber clicks and the gun passes over. Whoever gets the bullet loses.");
    line_(lx, y, lw, "Win as many games in a row as you can. One bad pull and your win streak is gone, but your best streak is kept.");
  } else {
    y += line_(lx, y, lw, "You both see how many shells are live and how many blank. Then they go in, in a hidden, random order.");
    y += line_(lx, y, lw, "Shoot yourself with a blank and you go again. A live shell costs a charge and ends your turn.");
    y += line_(lx, y, lw, "Round 1 has 2 charges each, round 2 has 4 and round 3 has 5. In round 3 there’s no coming back.");
    static const char *const I[IT_N] = {"Glass: shows the shell in the chamber.", "Cuffs: the next player skips their turn.", "Saw: the next live shell does 2 damage.", "Beer: racks out the current shell.", "Cigarettes: one charge back."};
    for (int i = 0; i < IT_N; i++) { const float cw = lw / 2, ix = lx + (i & 1) * cw, iy = y + 8 + (i >> 1) * 27; icon(i, ix + 10, iy, 24, 0xffffffff); text_fit(FY, 15, ix + 28, iy, cw - 34, AL, 0xd9cfc4ff, I[i]); }
    line_(lx, y + 92, lw, "Online, 2 to 6 people play one game: pick who to shoot, and be the last one standing in round 3.");
  }
  if (button(x, 412, 120, 42, "Previous", PLAIN, page > 0)) page--;
  ui_first(); if (button(gW / 2 - 110, 412, 220, 42, "Back", PLAIN, true) || back_()) scr = from;
  if (button(x + w - 120, 412, 120, 42, "Next", PLAIN, page < 2)) page++;
}
static bool small(float x, float y, float w, const char *t, bool on) { float g = 0; const bool hit = ui_hot(x, y, w, 36, &g, NULL); if (on) soft(x, y, w, 36, 9, GOLD); else frame(x, y, w, 36, 9, lerpc(LINE_, GOLD, g), 0xffffff10); text_fit(FY, 16, x + w / 2, y + 18, w - 10, AC, on ? 0x1a1205ff : INK_, t); if (hit) snd("ui", 1); return hit; }
static void settings(void) {
  const float w = fminf(560, gW - 60), x = gW / 2 - w / 2, r = x + w - 20; text(FX, 34, gW / 2, 86, AC, INK_, "Settings"); frame(x, 120, w, 200, 16, LINE_, PANEL);
  text(FY, 18, x + 20, 156, AL, INK_, "Volume");
  ui_first(); if (small(r - 256, 138, 40, "−", false) && R.vol >= 10) { R.vol -= 10; rr_keep(); }
  for (int i = 0; i < 10; i++) soft(r - 208 + i * 15.5f, 150, 12, 12, 3, i < R.vol / 10 ? GOLD : 0xffffff26);
  if (small(r - 40, 138, 40, "+", false) && R.vol < 100) { R.vol += 10; rr_keep(); }
  text(FY, 18, x + 20, 220, AL, INK_, "Camera shake"); static const char *const S[3] = {"Off", "Low", "Full"};
  for (int i = 0; i < 3; i++) if (small(r - 232 + i * 79, 202, 74, S[i], R.shake == i)) { R.shake = i; rr_keep(); }
  text_fit(FY, 18, x + 20, 284, w - 250, AL, INK_, "Reset streaks and stats");
  { float g = 0; const float bw = 190; const bool hit = ui_hot(r - bw, 266, bw, 36, &g, NULL); frame(r - bw, 266, bw, 36, 9, 0xff787859, lerpc(0xa0141e8c, 0xd0202cff, g)); text(FY, 16, r - bw / 2, 284, AC, 0xffffffff, asked ? "Done" : armed ? "Press again to reset" : "Reset");
    if (hit) { snd("ui", 1); if (!armed) armed = true; else { R.streak = R.best = R.wins = R.games = 0; R.bsStreak = R.bsBest = R.bsWins = R.bsGames = 0; rr_keep(); asked = true; armed = false; } } }
  if (button(gW / 2 - 160, 342, 320, 46, "Back", PLAIN, true) || back_()) scr = from;
}
static void tell(bool b, const char *f, ...) { va_list a; va_start(a, f); vsnprintf(status, sizeof status, f, a); va_end(a); bad = b; }
static void online(void) {
  if (typing) {
    char c[204]; const int k = kb_frame(c); if (k) typing = false;
    if (k == 1) { char q[6]; int n = 0; for (const char *s = c; *s && n < 6; s++) { const char u = *s >= 'a' && *s <= 'z' ? *s - 32 : *s; if ((u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9')) { if (n < 5) q[n] = u; n++; } } q[5] = 0; if (n != 5) tell(true, "A table code has 5 letters."); else { tell(false, "Joining table %s…", q); waiting = true; rn_join(q); } }
    return;
  }
  const bool on = signed_in(), lob = waiting && rn.party && rn.n_here && rn.joined; const float w = fminf(600, gW - 60), x = gW / 2 - w / 2; char b[60];
  text(FX, 34, gW / 2, 56, AC, INK_, "Play online");
  const bool bs = waiting ? rn.bs : R.bs; text_fit(FY, 16, gW / 2, 86, gW - 50, AC, MUTED, bs ? "Buckshot Roulette against real people. One shotgun, three rounds, 2 to 6 players." : "Russian Roulette against a real person. One revolver, one bullet, two players."); snprintf(b, sizeof b, "Mode: %s", MODES[bs]); pill(gW / 2, 114, b);
  if (!waiting) {
    frame(x, 138, w, 46, 14, LINE_, PANEL); text(FY, 16, x + 20, 161, AL, MUTED, "Your name"); text(FY, 18, x + w - 20, 161, AR, INK_, on ? save.name : "Not signed in");
    ui_first(); if (button(x, 196, w, 50, "Quick match", GOLDEN, on)) { waiting = true; tell(false, R.bs ? "Looking for players…" : "Looking for someone to play…"); rn_quick(R.bs); }
    const float h = (w - 12) / 2; if (button(x, 258, h, 46, "Create a private table", PLAIN, on)) { waiting = true; tell(false, "Setting up a table…"); rn_create(R.bs); }
    if (button(x + h + 12, 258, h, 46, "Join with a code", PLAIN, on)) { typing = true; kb_open("Table code", "", 5, KB_CODE); }
    text_wrap_mid(FY, 17, gW / 2, 336, w, 22, 3, bad ? 0xff8a8aff : on ? GOLDHI : MUTED, on ? status : "Sign in from The Arcade’s Settings first. Then you can sit down with people on the website and on other Wiis.");
    if (button(gW / 2 - 160, 396, 320, 46, "Back", PLAIN, true) || back_()) { scr = MAIN; status[0] = 0; }
    return;
  }
  float y = 196;
  if (lob) {                                      // who's at the table before the game starts
    if (rn.code[0]) snprintf(b, sizeof b, "Table %s · %d of 6 players", rn.code, rn.n_here); else snprintf(b, sizeof b, "%d of 6 players", rn.n_here);
    frame(x, 136, w, 142, 16, LINE_, PANEL); text(FX, 19, x + 20, 158, AL, INK_, b);
    for (int i = 0; i < rn.n_here && i < 6; i++) { const float cx = x + 20 + (i % 2) * (w / 2 - 10), cy = 188 + i / 2 * 30; const bool me = !strcmp(rn.here[i].id, rn.me); snprintf(b, sizeof b, "%d. %s%s", i + 1, rn.here[i].name, me ? " (you)" : ""); text_fit(FY, 17, cx, cy, w / 2 - 90, AL, INK_, b); if (!i) { const float tw = fminf(text_w(FY, 17, b), w / 2 - 90); soft(cx + tw + 8, cy - 9, 46, 18, 6, 0xe2b04a2e); spaced(FY, 11.5f, .1f, cx + tw + 31, cy, AC, GOLDHI, "HOST"); } }
    const char *h = rn.here[0].name;
    if (rn.quick) tell(false, "Sitting down…"); else if (!rn.host) tell(false, "Waiting for %s to start the game…", h); else if (rn.n_here < 2) tell(false, "Your table code is %s. Send it to friends (2 to 6 players), then wait here.", rn.code); else tell(false, "Press Start when everyone is here. Your table code is %s.", rn.code);
    y = 302;
  } else {
    ui_spinner(gW / 2, 166, 16, GOLD);
    if (rn.code[0] && rn.host) { spaced(FX, 44, .14f, gW / 2, 226, AC, GOLDHI, rn.code); y = 270; if (!lob && !rn.bs) tell(false, "Your table code is %s. Send it to a friend, then wait here.", rn.code); } else y = 214;
    if (rn.go_at && rn.waiting > 1) { const int s = ceilf(fmaxf(0, rn.go_at - now_ms()) / 1000); tell(false, "Found %d players. Waiting for more to join (up to 6)… Starting in %d.", rn.waiting, s); }
  }
  text_wrap_mid(FY, 17, gW / 2, y, w, 22, 3, bad ? 0xff8a8aff : GOLDHI, status);
  if (lob && rn.host && !rn.quick) { ui_first(); if (button(gW / 2 - 160, 340, 320, 50, "Start the game", GOLDEN, rn.n_here > 1)) rn_start(); if (!waiting || scr != ONLINE) return; }
  if (button(gW / 2 - 160, 402, 320, 46, "Cancel", PLAIN, true) || back_()) { rn_leave(); waiting = false; status[0] = 0; ui_refocus(); }
}
static void paused(void) {
  const bool net_ = rn.on; text(FX, 40, gW / 2, 96, AC, INK_, net_ ? "Menu" : "Paused");
  text_wrap_mid(FY, 16, gW / 2, 134, gW - 60, 20, 2, GOLDHI, net_ ? "The game keeps going online. Leaving the table now loses it." : R.in_game || R.bs_in_game ? "Leaving the table now counts as a loss and ends your win streak." : "");
  ui_first(); if (button(gW / 2 - 160, 166, 320, 52, "Resume", GOLDEN, true) || any.down & (B_B | B_PLUS | B_HOME)) { scr = NONE_; rr_paused = false; return; }
  if (button(gW / 2 - 160, 230, 320, 48, "How to play", PLAIN, true)) { scr = HOWTO; page = 0; }
  if (button(gW / 2 - 160, 290, 320, 48, "Settings", PLAIN, true)) { scr = SETTINGS; armed = asked = false; }
  if (button(gW / 2 - 160, 350, 320, 48, "Leave the table", PLAIN, true)) { rr_title(); waiting = false; scr = MAIN; }
}
static void ending(void) {
  const Col c = H.end.win ? GOLDHI : 0xff2b2bff; if (H.end.win) round_(behind_end); else rect(0, 0, gW, GH, 0x000000ff);
  float px = gW > 700 ? 86 : 66; while (spaced_w(FX, px, .03f, H.end.title) > gW - 50) px -= 1;
  spaced(FX, px, .03f, gW / 2, 134, AC, 0x000000ff, H.end.title); spaced(FX, px, .03f, gW / 2, 128, AC, c, H.end.title);
  rich(FY, 19, gW / 2, 200, fminf(600, gW - 50), 25, INK_, 0, H.end.text);
  const float sw = 112, t = H.end.n * (sw + 10) - 10; for (int i = 0; i < H.end.n; i++) stat(gW / 2 - t / 2 + i * (sw + 10), 250, sw, H.end.st[i].v, H.end.st[i].l);
  ui_first();
  if (button(gW / 2 - 160, 326, 320, 52, H.end.again, GOLDEN, !H.end.off)) {
    const bool net_ = rn.on || H.end.n == 2;
    if (!net_) { rr_again(); return; }
    if (rn_alone()) { rr_title(); waiting = false; scr = ONLINE; status[0] = 0; return; }
    H.end.off = true; rn_again();
  }
  if (button(gW / 2 - 160, 390, 320, 46, "Main menu", PLAIN, true)) { rr_title(); waiting = false; scr = MAIN; }
}
void rn_event(RnEvent e, const char *t) {
  const bool end = rr_state == ST_END;
  switch (e) {
    case RN_MATCHED: tell(false, "Found %s. Sitting down…", rn.opp.name); R.bs = rn.bs; rr_keep(); fresh_ = true; break;
    case RN_START: status[0] = 0; R.bs = 1; rr_keep(); fresh_ = true; break;
    case RN_LEFT: if (end) { snprintf(H.end.text, sizeof H.end.text, CU_ "%s\4 left the table.", rn.opp.name); strcpy(H.end.again, "Find a new match"); H.end.off = false; } else { scr = NONE_; rr_left(); } break;
    case RN_GONE: case RN_AGAIN:
      if (!end) break;
      if (!rn.party) { if (rn_both_again()) fresh_ = true; else if (!rn.left) snprintf(H.end.text, sizeof H.end.text, H.end.off ? "Waiting for " CU_ "%s\4…" : CU_ "%s\4 wants to play again.", rn.opp.name); break; }
      if (rn_alone()) { strcpy(H.end.text, "Everyone else has left the table."); strcpy(H.end.again, "Find a new match"); H.end.off = false; break; }
      { int r, n; rn_ready(&r, &n); if (H.end.off) snprintf(H.end.text, sizeof H.end.text, "Waiting for everyone to press Play again… " CU_ "%d of %d\4 ready.", r, n); else if (e == RN_GONE) snprintf(H.end.text, sizeof H.end.text, CU_ "%s\4 left the table.", t); else if (r) snprintf(H.end.text, sizeof H.end.text, CU_ "%d of %d\4 want to play again.", r, n); } break;
    case RN_ERROR: if (rr_state != ST_TITLE) { const bool g = rr_state == ST_GAME; rr_title(); if (g) scr = ONLINE; else scr = ONLINE; } waiting = false; tell(true, "%s", t); break;
    case RN_REQUEUE: tell(false, rn.bs ? "Still looking for players…" : "Still looking for someone to play…"); break;
    case RN_QUEUE:
      if (!rn.bs) tell(false, rn.waiting > 1 ? "Found someone. Sitting down…" : "Looking for someone to play… You’re the only one waiting right now. Keep this open, or send a friend a private table code.");
      else if (rn.waiting < 2) tell(false, "Looking for players… You’re the only one waiting right now. Keep this open, or make a private table and send friends the code.");
      else if (!rn.go_at) tell(false, "Found %d players. Sitting down…", rn.waiting);
      break;
    default: break;
  }
}

void rr_scene(void) {
  static u64 last; static u32 seen;
  if (seen + 1 != gFrame) left_ = false;
  seen = gFrame;
  if (!pack_use(pack_rr_bin)) { if (open_) rr3_free(); rect(0, 0, gW, GH, 0x050403ff); ui_spinner(gW / 2, GH / 2, 26, GOLD); open_ = false; return; }
  if (left_) { rect(0, 0, gW, GH, 0x050403ff); return; }
  const u64 t = gettime();
  if (!open_) {
    open_ = true; last = t; srand(t); pack_tex(&t_big, "big"); pack_tex(&t_small, "small"); pack_tex(&t_icon, "icons"); font_pack(FX, &t_big, pack_data("big.g", NULL)); font_pack(FY, &t_small, pack_data("small.g", NULL)); mask_tex(&t_grain, &t_splat);
    if (file_read("rr", &R, sizeof R) != sizeof R || R.magic != MAGIC || R.vol > 100 || R.shake > 2 || R.bs > 1) { memset(&R, 0, sizeof R); R.vol = 80; R.shake = 2; }
    if (!rr3_load()) { open_ = false; left_ = true; scene_go(shop_home); return; }
    rr_start(); scr = MAIN; from = MAIN; typing = waiting = false; status[0] = 0; now = 0; fresh_ = false;
  }
  float dt = ticks_to_microsecs(t - last) / 1e6f; last = t; if (dt > .05f) dt = .05f; now += dt;
  input_sideways(true); ui_nav(true); W.shake = R.shake * .5f;
#ifdef TRACE
  const u64 t0 = gettime();
#endif
  rn_update();
  if (fresh_) { fresh_ = false; scr = NONE_; typing = waiting = false; rr_online_start(); }
  if (scr == ONLINE && waiting && !rn.on) waiting = false;
  H.down = scr == NONE_ && !rr_paused && squeeze();
  rr_step(dt);
#ifdef TRACE
  static char code_[6]; if (strcmp(code_, rn.code)) { strcpy(code_, rn.code); SYS_Report("RRCODE %s\n", code_[0] ? code_ : "-"); }
  static int quick; if (any.down & B_MINUS) quick = quick ? 0 : 6;      // the tests don't have all day
  for (int i = 0; i < quick; i++) rr_step(dt);
  if (gFrame % 30 == 0 || H.opts) { static char was_[300]; char q[300]; int n = snprintf(q, sizeof q, "RRSAY %d|%s|%s|%s|%d|", rr_state, H.saying ? H.say : "", H.bigging ? H.big : "", H.ask, H.hold); for (int i = 0; i < H.opts; i++) n += snprintf(q + n, sizeof q - n, "%s;", H.opt[i].text); if (strcmp(q, was_)) { strcpy(was_, q); SYS_Report("%s\n", q); } }
  const u64 t1 = gettime();
#endif
  const bool dark = H.black > .995f || (rr_state == ST_END && !H.end.win);
  if (!dark) { rr3_shadows(); rr3_draw(dt, now); } else rect(0, 0, gW, GH, 0x000000ff);
#ifdef TRACE
  if (gFrame % 60 == 0) SYS_Report("RR rules %u drawing %u\n", (unsigned)ticks_to_microsecs(t1 - t0), (unsigned)ticks_to_microsecs(gettime() - t1));
#endif
  if (!dark) { const int k = gFrame / 4; const float ox = -(k * 37 % 128), oy = -(k * 71 % 128); for (float y = oy; y < GH; y += 128) for (float x = ox; x < gW; x += 128) mask_draw(t_grain, x, y, 128, 128, 0xffffff0e); round_(closing_in); }
  static int asks; const int a = scr == NONE_ ? H.opts + H.hold * 20 + rr_state * 40 : -scr * 2 - waiting; if (a != asks) { asks = a; ui_refocus(); }
  const bool menu = hud(scr == NONE_ && !rr_paused);
  splats();
  if (H.flash > 0) rect(0, 0, gW, GH, alpha(H.flash_col << 8 | 255, H.flash));
  if (H.black > 0) rect(0, 0, gW, GH, alpha(0x000000ff, H.black));
  if (scr == NONE_) {
    if (H.end.on) ending();
    else if (rr_state == ST_GAME && (menu || any.down & (B_PLUS | B_HOME))) { snd("ui", 1); scr = PAUSE; from = PAUSE; rr_paused = !rn.on; }
    return;
  }
  if (scr == MAIN) from = MAIN;
  if (rr_state == ST_GAME) rect(0, 0, gW, GH, 0x000000cc); else round_(behind_menu);
  switch (scr) {
    case MAIN: main_menu(); break;
    case MODE: mode_menu(); break;
    case ONLINE: online(); break;
    case WIP: wip(); break;
    case HOWTO: how(); break;
    case SETTINGS: settings(); break;
    case PAUSE: paused(); break;
  }
}
