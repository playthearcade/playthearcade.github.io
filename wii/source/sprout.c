// Sproutling, as on the website, on a TV: the sixty levels, rooms to clear them together with people on the website, the
// course maker and the gallery of everyone's courses. And up to four on this Wii. The rules are in sproutgame.c.
#include "assets.h"
#include "board.h"
#include "net.h"
#include "pack.h"
#include "save.h"
#include "shop.h"
#include "sproutart.h"
#include "sproutgame.h"
#include "sproutmusic.h"
#include "tune.h"
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OL    0x1a1626ffu
#define NIGHT 0x0d0b16ffu
#define YEL   0xffe066ffu
#define CREAM 0xffe9a8ffu
#define MINT  0x6fe3cbffu
#define LIME  0x7affa0ffu
#define H     240
#define T     SR_T
#define G     SG_
#define L     SL
#define P     SP_[0]
enum { TITLE, MAP, INTRO, PLAY, PAUSE, CLEAR, GAMEOVER, ENDING, EDIT };
enum { U_NONE, U_HUB, U_HOW, U_COOP, U_ROOM, U_MAKER, U_MDEL, U_UP, U_GAL, U_COURSE, U_GDEL, U_DONE, U_WAIT, U_SAY, U_TOOLS };

// ---------- what's kept ----------
#define KEEP_MAGIC 0x53505231u    // SPR1
static struct { u32 magic; s32 u, lives, score, gems, power; } K;
static void keep(void) { K.lives = G.lives; K.score = G.score; K.gems = G.gems; K.power = G.power; file_write("sprout", &K, sizeof K); }

// ---------- state ----------
static int W, st, st_t, frame_, sel, ui, world_, people_here, who[4];      // W: how many of the game's own pixels fit across
static bool left_, sides;
static double acc;
static int cam_x, sh_y;
static struct { int t, next; float v; } fade;              // next: what happens in the dark
enum { F_NONE, F_START, F_AGAIN, F_MAP, F_TITLE, F_MAPSEL, F_NEXT, F_ENDING, F_LOBBY, F_NETGO };
static void go(int f) { if (fade.next) return; fade.t = 1; fade.next = f; }
static Tex t_sky, t_bg[4], t_tile, t_spr, t_deco, t_hero, t_bits, t_spark, t_logo, t_font[3], t_big, t_small, t_dith[17];
static u8 dith[17][32] ATTRIBUTE_ALIGN(32);
typedef struct { float x, y, vx, vy, g; int t; u32 c; u8 s, kind; } Part;
static Part part[300];
static int nparts;
static struct { float x, y, p, s; u32 c; bool ash; } amb[64];
static int amb_w = -1;
static int arena_boss(void) { for (int i = 0; i < L.nen; i++) if (L.en[i].type == EN_BOSS) return i; return -1; }
static float frnd(float a, float b) { return a + (rand() / (RAND_MAX + 1.0f)) * (b - a); }
static double dice(void) { u32 r[2]; rand_bytes(r, 8); return (r[0] >> 5) * 67108864.0 / 9007199254740992.0 + (r[1] >> 6) / 9007199254740992.0; }
static void snd(const char *n) { pack_sfx(n, 150); }
static void song(int k) { sprout_music(k == 0 ? -1 : k == 2 ? 15 : L.wi); }
static void burst(double x, double y, int n, const unsigned *c, int nc, double sp, double g, int life) {
  for (int i = 0; i < n && nparts < 300; i++) { const float a = frnd(0, 6.2831853f), v = frnd(0, sp); part[nparts++] = (Part){x, y, cosf(a) * v, sinf(a) * v - sp * .3f, g, life + (int)frnd(0, 10), c[i % nc], frnd(0, 1) < .4f ? 2 : 1, 0}; }
}
static void bits(int k, double x, double y) {
  if (k == 0) { for (int i = 0; i < 4 && nparts < 300; i++) part[nparts++] = (Part){x + 4 + (i & 1) * 8, y + 4 + (i >> 1) * 8, i & 1 ? 1.4f : -1.4f, -4.5f + (i >> 1) * 1.5f, .3f, 60, 0, 4, 1}; }
  else if (nparts < 300) part[nparts++] = k == 1 ? (Part){x, y, 0, -4, .3f, 24, 0, 0, 2} : (Part){x, y, -.5f, -.3f, 0, 12, 0xffffffff, 1, 0};
}
static void parts_step(void) { int n = 0; for (int i = 0; i < nparts; i++) { Part *p = &part[i]; p->t--; p->vy += p->g; p->x += p->vx; p->y += p->vy; if (p->t > 0) part[n++] = *p; } nparts = n; }

// ---------- its pictures ----------
static void pal(Tex *t, const char *n, bool rep) { tex_pal(t, pack_data(n, NULL), rep); }
static void world(int w) {                                        // one world's pictures at a time
  char n[16];
  if (w == world_) return;
  world_ = w;
  sprintf(n, "w%dsky", w); pal(&t_sky, n, false);
  for (int i = 0; i < 4; i++) { tex_pal_free(&t_bg[i]); if (sa_layer[w][i].h) { sprintf(n, "w%dbg%d", w, i); pal(&t_bg[i], n, true); } }
  sprintf(n, "w%dt", w); pal(&t_tile, n, false); sprintf(n, "w%ds", w); pal(&t_spr, n, false); sprintf(n, "w%dd", w); pal(&t_deco, n, false);
}
static void art_load(void) {
  static const u8 B[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  world_ = -1;
  pal(&t_hero, "hero", false); pal(&t_bits, "bits", false); pal(&t_spark, "spark", false); pal(&t_logo, W > 380 ? "logow" : "logon", false);
  for (int i = 0; i < 3; i++) { char n[8]; sprintf(n, "font%d", i + 1); pack_tex(&t_font[i], n); }
  pack_tex(&t_big, "big"); pack_tex(&t_small, "small");
  font_pack(FX, &t_big, pack_data("big.g", NULL)); font_pack(FY, &t_small, pack_data("small.g", NULL));
  for (int k = 0; k <= 16; k++) { for (int y = 0; y < 4; y++) for (int x = 0; x < 8; x++) dith[k][y * 8 + x] = B[y * 4 + (x & 3)] < k ? 255 : 0; tex_load(&t_dith[k], dith[k], 8, 4, T_I8); tex_tile(&t_dith[k], true); }
  DCFlushRange(dith, sizeof dith);
}
static void art_free(void) { Tex *t[] = {&t_sky, &t_bg[0], &t_bg[1], &t_bg[2], &t_bg[3], &t_tile, &t_spr, &t_deco, &t_hero, &t_bits, &t_spark, &t_logo}; for (int i = 0; i < 12; i++) tex_pal_free(t[i]); world_ = -1; }

// everything from here on is in the game's own pixels (gfx_push makes them two across)
#define FULL 0xffffffffu
static Col tint = FULL;
static void spr(Tex *t, float x, float y, int sx, int sy, int w, int h, bool flip, bool down) {
  const float k = 2.0f / t->w, m = 2.0f / t->h;
  Quad p = {x, y, w, h, sx * k, sy * m, (sx + w) * k, (sy + h) * m, tint};
  if (flip) { const float a = p.s0; p.s0 = p.s1; p.s1 = a; }
  if (down) { const float a = p.t0; p.t0 = p.t1; p.t1 = a; }
  tex_pieces(t, &p, 1);
}
// the small sprites of a world, standing on the bottom line of their cell
enum { S_BLOB, S_SQ = 2, S_BEETLE, S_SHELL = 5, S_SPIKY, S_BAT = 8, S_HOP = 10, S_SHOOT = 12, S_EMBER = 14, S_ICE = 17, S_ORB, S_PLAT, S_SPIKE, S_LAVA, S_SPRING = 25 };
static const u8 SPW[27] = {16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 12, 12, 12, 10, 10, 16, 16, 16, 16, 16, 16, 16, 16}, SPH[27] = {16, 16, 7, 16, 16, 8, 16, 16, 16, 16, 16, 16, 16, 16, 13, 13, 13, 16, 10, 16, 16, 16, 16, 16, 16, 16, 16};
static void cell(int i, float x, float y, bool flip, bool down) { spr(&t_spr, x, y, i % 15 * 18 + 1, i / 15 * 22 + 21 - SPH[i], SPW[i], SPH[i], flip, down); }
enum { B_GEM, B_CRYSTAL = 4, B_GEMICON = 7, B_LIFEICON, B_BERRY, B_FRUIT, B_HEART, B_CPON, B_CPOFF, B_PEDESTAL, B_SEED };
static const u8 BW[16] = {16, 16, 16, 16, 16, 16, 16, 7, 8, 16, 16, 16, 12, 12, 18, 6}, BH[16] = {16, 16, 16, 16, 20, 20, 20, 9, 8, 16, 16, 16, 32, 32, 8, 6};
static void bit(int i, float x, float y) { spr(&t_bits, x, y, i % 8 * 24 + 1, (i >> 3) * 36 + 35 - BH[i], BW[i], BH[i], false, false); }
static void hero_at(float x, float y, int ci, bool fire, bool big, int f, bool flip, bool down) { const int h = big ? 24 : 16; spr(&t_hero, x, y, ((big ? 4 : 0) + f) * 18 + 1, (ci * 2 + fire) * 26 + 25 - h, 16, h, flip, down); }

// its own letters: three pixels across and five down, sc times as thick. Not everything is in there
static int letter(const char **s) {
  static s8 idx[256];
  static bool made;
  if (!made) { made = true; memset(idx, -1, sizeof idx); int n = 0; for (const char *c = SA_CHARS; *c; c++) { if ((*c & 0xc0) == 0x80) continue; idx[(u8)*c] = n++; } }
  const u8 c = *(*s)++;
  while ((**s & 0xc0) == 0x80) (*s)++;
  return idx[c >= 'a' && c <= 'z' ? c - 32 : c];
}
static int letters(const char *s) { int n = 0; for (; *s; s++) n += (*s & 0xc0) != 0x80; return n; }
static int txt(const char *s, float x, float y, Col c, int sc, int al) {
  static Quad p[96];
  Tex *t = &t_font[sc - 1];
  const int w = letters(s) * 4 * sc - sc, cw = (3 * sc + 2) * 2 + 2, ch = (5 * sc + 3) * 2 + 2;
  int n = 0;
  x = floorf((al == AC ? x - (w >> 1) : al == AR ? x - w : x) + .5f); y = floorf(y + .5f);
  for (; *s && n < 96; x += 4 * sc) { const int i = letter(&s); if (i >= 0) p[n++] = (Quad){x - 1, y - 1, cw / 2 - 1, ch / 2 - 1, (i % 16 * cw + 1.0f) / t->w, (i / 16 * ch + 1.0f) / t->h, (i % 16 * cw + cw - 1.0f) / t->w, (i / 16 * ch + ch - 1.0f) / t->h, OL}; }
  duo_pieces(t, p, n, c);
  return w;
}
static void txtf(float x, float y, Col c, int sc, int al, const char *f, ...) __attribute__((format(printf, 6, 7)));
static void txtf(float x, float y, Col c, int sc, int al, const char *f, ...) { char b[96]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); txt(b, x, y, c, sc, al); }

// ---------- the world ----------
static void sky(int w) { world(w); spr(&t_sky, (W - 428) / 2, 0, 0, 0, 428, 240, false, false); }
static void behind(int w, float cx) {
  const int base = H - 32;
  for (int i = 0; i < 4 && sa_layer[w][i].h; i++) {
    const int off = (int)floorf(cx * sa_layer[w][i].par + (sa_layer[w][i].drift ? frame_ * sa_layer[w][i].drift : 0)) % 512, h = t_bg[i].h / 2;
    const float y = sa_layer[w][i].top >= 0 ? floorf(H * sa_layer[w][i].top + .5f) : base - sa_layer[w][i].h + sa_layer[w][i].dy;
    Quad p = {0, y, W, h, off / 512.0f, 0, (off + W) / 512.0f, 1, FULL};
    tex_pieces(&t_bg[i], &p, 1);
    if (sa_layer[w][i].fill && y + sa_layer[w][i].h < H) rect(0, y + sa_layer[w][i].h, W, H - y - sa_layer[w][i].h, sa_layer[w][i].fill);
  }
}
static void ambient(int w, float cx) {
  const SrWorld *b = &sr_world[w];
  static Quad p[64];
  int n = 0;
  if (amb_w != w) { amb_w = w; for (int i = 0; i < 64; i++) { amb[i].x = frnd(0, W); amb[i].y = frnd(0, H); amb[i].p = frnd(0, 6.28f); amb[i].s = frnd(0, 1); amb[i].c = b->ambcol[i % b->ambc]; amb[i].ash = b->amb == 'e' && i % 3 == 2; } }
  for (int i = 0; i < b->namb && i < 64; i++) {
    float *x = &amb[i].x, *y = &amb[i].y; const float q = amb[i].p += .03f, s = amb[i].s;
    if (amb[i].p > 628.3185f) amb[i].p -= 628.3185f;
    switch (b->amb) {
      case 'd': *x -= .3f + s * .3f; *y += sinf(q) * .4f + .15f; break;
      case 's': *x -= 1.5f + s * 2; *y += sinf(q * 2) * .2f; break;
      case 'f': *y += .35f + s * .5f; *x += sinf(q) * .3f - .2f; break;
      case 'o': *x += sinf(q) * .3f; *y += cosf(q * .7f) * .25f; break;
      default: if (amb[i].ash) { *y += .3f; *x -= .2f; } else { *y -= .5f + s * .6f; *x += sinf(q) * .3f; }
    }
    if (*x < -4) *x += W + 8;
    if (*x > W + 4) *x -= W + 8;
    if (*y > H + 4) *y -= H + 8;
    if (*y < -4) *y += H + 8;
    if (b->amb == 'o' && sinf(q * 1.7f + s * 9) < 0) continue;
    int xx = (int)floorf(*x - cx * (.2f + s * .3f) + .5f) % W; if (xx < 0) xx += W;
    const int big = (b->amb == 'f' || b->amb == 'd') && s > .6f ? 2 : 1;
    p[n++] = (Quad){xx, floorf(*y + .5f), b->amb == 's' ? 3 : big, big, 0, 0, 0, 0, amb[i].c};
  }
  tex_pieces(NULL, p, n);
}
#define VT (SR_LH - H)
static int gem_f(void) { static const u8 f[5] = {0, 0, 1, 2, 1}; return f[(frame_ >> 3) % 5]; }
static void deco(void) {
  const int w = L.wi;
  for (int i = 0; i < L.ndeco; i++) { const int k = L.deco[i].k % sa_deco[w].n, dw = sa_deco[w].w[k], dh = sa_deco[w].h[k], x = L.deco[i].x * T - cam_x + ((T - dw) >> 1); if (x > -40 && x < W + 8) spr(&t_deco, x, L.deco[i].y * T - VT - dh + 1 + sh_y, 1 + k * 34, 47 - dh, dw, dh, false, false); }
}
static void tiles(void) {
  static Quad a[600], b[600], c[600], e[1200];
  int na = 0, nb = 0, nc = 0, ne = 0;
  const SrWorld *B = &sr_world[L.wi];
  const int w = L.w, x0 = cam_x < 0 ? 0 : cam_x / T, x1 = (cam_x + W) / T < w - 1 ? (cam_x + W) / T : w - 1, af = frame_ >> 3;
  for (int ty = 0; ty < SR_R; ty++) for (int tx = x0; tx <= x1; tx++) {
    const int t = L.map[ty * w + tx];
    if (!t) continue;
    const float sx = tx * T - cam_x; float sy = ty * T - VT + sh_y;
    bool sprung = false;
    for (int i = 0; i < L.nbump; i++) if (L.bump[i].tx == tx && L.bump[i].ty == ty) { if (L.bump[i].spring) sprung = true; else { sprung = false; sy = ty * T - VT + sh_y - floorf(sinf(L.bump[i].t / 8.0f * 3.14159f) * 4 + .5f); } }
    int m = -1, n = -1;
    if (t == 1) {
      const int up = sr_at(tx, ty - 1); const bool top = !(up == 1 || up == 10 || up == 5);
      m = top ? (tx * 7 + ty) % 2 : 2 + (tx * 3 + ty * 5) % 2;
      const u32 edge = top ? B->top[2] : B->dirt[2];
      if (tx > 0 && !sr_solid(sr_at(tx - 1, ty)) && ne < 1200) e[ne++] = (Quad){sx, sy, 1, 16, 0, 0, 0, 0, edge};
      if (tx < w - 1 && !sr_solid(sr_at(tx + 1, ty)) && ne < 1200) e[ne++] = (Quad){sx + 15, sy, 1, 16, 0, 0, 0, 0, edge};
    } else switch (t) {
      case 2: m = 8; break; case 3: m = 4 + (int[]){0, 1, 2, 1}[(frame_ >> 4) % 4]; break; case 4: m = 7; break; case 5: m = 9; break; case 10: m = 10; break;
      case 6: n = S_PLAT; break; case 7: n = S_SPIKE; break; case 8: if (sr_at(tx, ty - 1) == 8) m = 11 + af % 4; else n = S_LAVA + af % 4; break; case 9: n = S_SPRING + sprung; break;
      case 11: if (nc < 600) { const int i = B_GEM + gem_f(); c[nc++] = (Quad){sx, sy, 16, 16, (i * 24 + 1) / 192.0f, 19 / 72.0f, (i * 24 + 17) / 192.0f, 35 / 72.0f, FULL}; } break;
    }
    if (m >= 0 && na < 600) { const int u = m % 8 * 18 + 1, v = (m >> 3) * 18 + 1; a[na++] = (Quad){sx, sy, 16, 16, u / 144.0f, v / 36.0f, (u + 16) / 144.0f, (v + 16) / 36.0f, FULL}; }
    if (n >= 0 && nb < 600) { const int u = n % 15 * 18 + 1, v = n / 15 * 22 + 5; b[nb++] = (Quad){sx, sy, 16, 16, u / 272.0f, v / 92.0f, (u + 16) / 272.0f, (v + 16) / 92.0f, FULL}; }
  }
  tex_pieces(&t_tile, a, na); tex_pieces(NULL, e, ne); tex_pieces(&t_spr, b, nb); tex_pieces(&t_bits, c, nc);
}
static void platform(float x, float y) { for (int i = 0; i < 3; i++) cell(S_PLAT, x + i * 16, y, false, false); }
// where something of this height stands on the screen
static bool stand(const double ex, const double ey, const double eh, int hh, int ox, int oy, float *x, float *y) { *x = floor(ex + .5) + ox - cam_x; *y = floor(ey + eh + .5) - hh + oy - VT + sh_y; return *x <= W + 40 && *x >= -80; }

// ---------- together online ----------
#define ROOM_MAX 6
static const u32 PCOL[6][2] = {{0x2a9d8fff, 0x6fe3cbff}, {0xe8603cff, 0xffa66bff}, {0x8a5cd8ff, 0xc4a0ffff}, {0xe0b020ff, 0xfff070ff}, {0xe85aa0ff, 0xffaad0ff}, {0x3a7ae0ff, 0x90c0ffff}};
typedef struct { char n[24], r[10]; double t; bool host, play; int l; } Mate;
typedef struct { char n[24]; bool on, known, d, g, b; double x, y, tx, ty, vx, vy; int f, pw, fr, at; } Far;
static struct { Chan *ch, *lob; char code[6], me[24], run[10], listed[120]; double t; bool host, tracked, playing, create; int lvl, ls, wipe, n, nr, boss; double since; Mate m[8]; Far r[8]; char key[120], go_run[10]; int go_l; double go_cp; bool go_has; struct { char c[6], h[24]; int n, l; bool play; } room[24]; } N;
#define COOP (G.mode == SR_COOP && N.ch)
static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static double num(json_t *o, const char *k, double none) { json_t *j = json_object_get(o, k); return json_is_number(j) ? json_number_value(j) : none; }
static int within(double v, int a, int b) { return !(v >= a) ? a : v > b ? b : (int)v; }
static int my_ci(void) { for (int i = 0; i < N.n; i++) if (!strcmp(N.m[i].n, N.me)) return i % 6; return 0; }
static Far *far_(const char *n) { for (int i = 0; i < 8; i++) if (N.r[i].on && !strcmp(N.r[i].n, n)) return &N.r[i]; return NULL; }

// ---------- drawing a level ----------
static void hud_mates(void) {
  float y = 24;
  for (int i = 0; i < N.n; i++) {
    const Far *r = far_(N.m[i].n); const bool mine = !strcmp(N.m[i].n, N.me), g = mine ? P.at_goal : r && r->g, d = mine ? P.dead : r && r->d;
    rect(13, y - 1, 6, 6, OL); rect(14, y, 4, 4, PCOL[i % 6][0]);
    txtf(22, y, g ? LIME : d ? 0xff8a8aff : FULL, 1, AL, "%s%s", N.m[i].n, g ? " - GOAL" : d ? " - DOWN" : ""); y += 8;
  }
  if (P.at_goal || (P.dead && P.dead_t > 80)) { int n = P.at_goal; for (int i = 0; i < N.n; i++) { const Far *r = far_(N.m[i].n); n += r && r->g; } if (P.at_goal) txtf(W / 2, H - 24, YEL, 1, AC, "WAITING FOR YOUR TEAM %d/%d", n, N.n); else txt("WAITING TO RESPAWN...", W / 2, H - 24, YEL, 1, AC); }
}
static char *time_s(long ms) { static char b[4][16]; static int i; i = (i + 1) & 3; if (ms < 0) ms = 0; snprintf(b[i], 16, "%ld:%02ld.%02ld", ms / 60000, ms / 1000 % 60, ms / 10 % 100); return b[i]; }
static long run_ms(void) { return floor((G.run_t + (L.end_t >= 0 ? L.end_t : L.t)) * 1000.0 / 60 + .5); }
static char course_name[34], course_by[24], course_id[8];
static void hud(void) {
  const float x = 13, y = 12;
  if (G.mode == SR_TEST || G.mode == SR_COURSE) { txt(G.mode == SR_TEST ? "TEST PLAY" : course_name, x, y, FULL, 1, AL); txtf(W - x, y, CREAM, 1, AR, "TIME %s", time_s(run_ms())); return; }
  if (G.mode == SR_COOP) { hud_mates(); txtf(W / 2, y, FULL, 1, AC, "WORLD %d-%d", G.wi + 1, G.li + 1); bit(B_GEMICON, W - x - 34, y - 2); txtf(W - x, y, 0xbff4ffff, 1, AR, "\xc3\x97%02d", G.gems); return; }
  bit(B_LIFEICON, x, y - 2); txtf(x + 10, y, FULL, 1, AL, "\xc3\x97%d", G.lives); bit(B_GEMICON, x + 34, y - 2); txtf(x + 43, y, 0xbff4ffff, 1, AL, "\xc3\x97%02d", G.gems);
  txtf(W / 2, y, FULL, 1, AC, "WORLD %d-%d", G.wi + 1, G.li + 1); txtf(W - x - 38, y, FULL, 1, AR, "%07d", G.score); txtf(W - x, y, G.time <= 100 && frame_ & 16 ? 0xff6a6aff : CREAM, 1, AR, "T%03d", G.time);
}
static void ring(float x, float y, float r, Col c) { float p[25][2]; for (int i = 0; i < 25; i++) { p[i][0] = x + cosf(i * .2618f) * r; p[i][1] = y + sinf(i * .2618f) * r; } stroke(p, 25, 1, c, NULL); }
static void hero_draw(int i) {
  const SrHero *p = &SP_[i];
  float x, y;
  if (p->at_goal && st != CLEAR) return;
  if ((COOP && p->dead && p->dead_t > 80) || (p->inv > 0 && frame_ & 4 && !p->dead)) return;
  bool big = p->power > 0;
  if (p->grow_t > 0 && p->grow_t >> 2 & 1) big = p->grow_from == 1;
  const int fr = p->dead || !p->ground ? 3 : fabs(p->vx) > .2 ? (int[]){1, 0, 2, 0}[(int)floor(p->anim) & 3] : 0;
  if (stand(p->x, p->y, p->h, big ? 24 : 16, -2, 0, &x, &y)) hero_at(x, y, COOP ? my_ci() : i, p->power == 2, big, fr, p->face < 0, p->dead && p->dead_t > 30);
  if (sr_n > 1 && p->bubble && p->inv > 0) ring(x + 8, y + (big ? 12 : 8), big ? 17 : 13, 0xc8f0ffcc);
}
static void mates(void) {
  if (!COOP) return;
  for (int i = 0; i < N.n; i++) {
    const Far *r = far_(N.m[i].n);
    if (!r || !r->known || r->g) continue;
    const int big = r->pw > 0, hh = big ? 24 : 16; float x, y;
    if (!stand(r->x, r->y, big ? 22 : 14, hh, -2, 0, &x, &y) || x < -30 || x > W + 30) continue;
    if (r->d || !(r->b && frame_ & 4)) hero_at(x, y, i % 6, r->pw == 2, big, r->d ? 3 : r->fr, r->f < 0, r->d);
    if (r->b) ring(x + 8, y + hh / 2, hh / 2 + 5, 0xc8f0ffcc);
    txt(r->n, x + 8, y - 8, PCOL[i % 6][1], 1, AC);
  }
}
static void level_draw(void) {
  const SrWorld *B = &sr_world[L.wi];
  float x, y;
  cam_x = floor(sr_cam + .5); sh_y = 0;
  if (L.shake > 0) { cam_x += (int)frnd(0, 4) - 2; sh_y = (int)frnd(0, 4) - 2; }
  sky(L.wi); behind(L.wi, cam_x < 0 ? 0 : cam_x); ambient(L.wi, cam_x); deco();
  for (int i = 0; i < L.nitem; i++) if (stand(L.item[i].x, L.item[i].y, 12, 16, -2, 1, &x, &y)) bit(B_BERRY + L.item[i].type, x, y);
  tiles();
  for (int i = 0; i < L.nplat; i++) if (L.plat[i].x > cam_x - 60 && L.plat[i].x < cam_x + W + 8) platform(floor(L.plat[i].x + .5) - cam_x, floor(L.plat[i].y + .5) - VT + sh_y);
  if (L.has_cp) bit(L.cp_on ? B_CPON : B_CPOFF, L.cpx - 1 - cam_x, L.cpy - VT + sh_y);
  if (L.has_goal) {
    const float gx = L.gx - cam_x, gy = floor(L.gy + .5) - VT + sh_y, bob = floorf(sinf(frame_ % 6283 * .08f) * 2 + .5f), r = 12 + (frame_ >> 3 & 1);
    bit(B_PEDESTAL, gx - 1, gy + 20);
    if (!L.goal_fall) rect(gx + 8 - r, gy + 8 - r + bob, r * 2, r * 2, 0x8ff7ff2e);
    bit(B_CRYSTAL + (frame_ >> 4) % 3, gx, gy - 2 + bob);
  }
  for (int i = 0; i < L.nen; i++) {
    const SrEnt *e = &L.en[i];
    if (!e->active) continue;
    const int f = e->t >> 3 & 1; const bool l = e->dir <= 0;
    int k = -1, ox = -2, oy = 0; bool dn = e->dead;
    switch (e->type) {
      case EN_BLOB: k = e->squash ? S_SQ : S_BLOB + f; break;
      case EN_BEETLE: k = S_BEETLE + f; ox = -1; oy = 1; break;
      case EN_SHELL: k = S_SHELL; ox = -1 + (!e->kick && e->wake < 90 && e->t & 4 ? 1 : 0); break;
      case EN_SPIKY: k = S_SPIKY + f; break;
      case EN_BAT: k = S_BAT + (e->t >> 2 & 1); oy = 4; break;
      case EN_HOPPER: k = S_HOP + !e->ground; break;
      case EN_SHOOTER: k = S_SHOOT + (e->mouth > 0); oy = 2; break;
      case EN_EMBER: if (!e->hidden) { k = S_EMBER + (e->t >> 2) % 3; ox = -1; oy = 1; dn = e->vy > 0; } break;
      case EN_ICICLE: k = S_ICE; ox = e->shake && !e->fall && e->t & 2 ? -2 : -1; oy = 1; dn = false; break;
      case EN_BOSS: if (stand(e->x, e->y, e->h, 32, -2, 1, &x, &y)) spr(&t_spr, x, y, 1 + (f + (e->inv > 0 && e->t & 4 ? 2 : 0)) * 34, 56, 32, 32, l, e->dead && e->vy > 0); break;
    }
    if (k >= 0 && stand(e->x, e->y, e->h, SPH[k], ox, oy, &x, &y)) cell(k, x, y, l && k < S_EMBER, dn);
  }
  mates();
  for (int i = sr_n; i--;) hero_draw(i);
  for (int i = 0; i < L.nfire; i++) if (stand(L.fire[i].x, L.fire[i].y, 8, 8, 0, 0, &x, &y)) spr(&t_spark, x, y, (L.fire[i].t >> 2 & 1) * 12 + 1, 3, 8, 8, false, false);
  for (int i = 0; i < L.nshot; i++) { const SrShot *s = &L.shot[i]; if (s->seed) { if (stand(s->x, s->y, s->h, 6, 0, 0, &x, &y)) bit(B_SEED, x, y); } else if (stand(s->x, s->y, s->h, 10, 0, 0, &x, &y)) cell(S_ORB, x, y, false, false); }
  for (int i = 0; i < nparts; i++) {
    const Part *p = &part[i]; x = floorf(p->x + .5f) - cam_x; y = floorf(p->y + .5f) - VT + sh_y;
    if (p->kind == 2) bit(B_GEM + (p->t >> 1) % 4, x, y); else if (p->kind) { rect(x, y, 4, 4, p->t & 4 ? B->brick[0] : B->brick[2]); rect(x, y + 3, 4, 1, OL); } else rect(x, y, p->s, p->s, p->c);
  }
  for (int i = 0; i < L.npop; i++) txt(L.pop[i].s, floor(L.pop[i].x + .5) - cam_x, floor(L.pop[i].y + .5) - VT, strcmp(L.pop[i].s, "1UP") ? FULL : LIME, 1, AC);
  hud();
  const int b = arena_boss();
  if (b >= 0 && !L.en[b].dead) { const float bw = 80, bx = (W - 80) / 2, by = 34, n = floorf(bw * L.en[b].hp / 12 + .5f); txt(B->boss, W / 2, by - 9, 0xffd0d8ff, 1, AC); rect(bx - 2, by - 1, bw + 4, 7, OL); rect(bx - 1, by, bw + 2, 5, 0x4a1020ff); rect(bx, by + 1, n, 3, B->bosscol[0]); rect(bx, by + 1, n, 1, B->bosscol[1]); }
  if (L.banner > 0 && L.banner < 140) { txt(B->boss, W / 2, H * .36f, FULL, 2, AC); txt("STOMP IT 3 TIMES!", W / 2, H * .36f + 16, 0xffd23fff, 1, AC); }
}

// ---------- starting, and what comes after ----------
static SrCourse play_c;                                            // the course being played
static void level_start(bool cp) {
  const bool cust = G.mode == SR_TEST || G.mode == SR_COURSE;
  sr_w = W; nparts = 0; sr_boss_hp = N.boss;
  sr_n = G.mode == SR_STORY ? people_here : 1;
  if (cust) sr_course(&play_c); else sr_gen(G.wi, G.li);
  if (!cp) G.has_cp = false;
  sr_begin(cp); st_t = 0;
  if (cust) { st = PLAY; sprout_music(L.wi); } else { st = INTRO; if (G.mode != SR_COOP) sprout_music(-1); }
}
static void coop_screen(void);
static void ed_open(void);
static void ed_step(void);
static bool typing;
static void dither(void);
static void leave(void);
static void dark(int f) {
  st_t = 0;
  switch (f) {
    case F_START: level_start(false); break;
    case F_AGAIN: level_start(G.has_cp); break;
    case F_MAPSEL: sel = K.u < SR_NL - 1 ? K.u : SR_NL - 1;       // and then the same
    case F_MAP: st = MAP; G.mode = SR_STORY; if (f == F_MAP) sel = G.wi * 4 + G.li; sprout_music(sel >> 2); break;
    case F_NEXT: st = MAP; sel = G.wi * 4 + G.li + 1; sprout_music(sel >> 2); break;
    case F_TITLE: st = TITLE; sprout_music(0); break;
    case F_ENDING: st = ENDING; sprout_music(0); break;
    case F_LOBBY: st = TITLE; sprout_music(G.wi); coop_screen(); break;
    case F_NETGO: level_start(G.has_cp); break;
  }
}
static void course_done(long ms);
static void finish(void) {
  if (G.mode == SR_TEST) { ed_open(); return; }
  if (G.mode == SR_COURSE) { course_done(run_ms()); return; }
  const int i = G.wi * 4 + G.li;
  if (i + 1 > K.u) K.u = i + 1;
  G.power = P.power; for (int k = 0; k < 3; k++) G.more[k] = SP_[k + 1].power;
  keep();
  if (G.mode == SR_COOP) { go(F_LOBBY); return; }
  go(i >= SR_NL - 1 ? F_ENDING : F_NEXT);
}
static void died(void) {
  if (G.mode == SR_TEST || G.mode == SR_COURSE) { G.power = 0; G.run_t += L.t; go(F_AGAIN); return; }
  G.lives--; G.power = 0; memset(G.more, 0, sizeof G.more);
  if (G.lives < 0) { G.lives = 0; st = GAMEOVER; st_t = 0; sprout_music(-1); } else { keep(); go(F_AGAIN); }
}

// ---------- the room's messages: the website's, so a browser and a Wii can play together ----------
static void say(const char *ev, json_t *p) {
  if (!N.ch || chan_state(N.ch) != CH_JOINED) { json_decref(p); return; }
  json_object_set_new(p, "r", json_string(N.run)); json_object_set_new(p, "n", json_string(N.me));
  chan_send(N.ch, json_pack("{s:s,s:s,s:o}", "t", "b", "e", ev, "p", p));
}
static void tell(const char *e, int a, int b, int c) {             // what the rules say the others have to know
  if (!strcmp(e, "k") || !strcmp(e, "sh")) say(e, json_pack("{s:i}", "i", a));
  else if (!strcmp(e, "bk")) say(e, json_pack("{s:i,s:i,s:i}", "tx", a, "ty", b, "pw", c));
  else if (!strcmp(e, "gm") || !strcmp(e, "it")) say(e, json_pack("{s:i,s:i}", "tx", a, "ty", b));
  else if (!strcmp(e, "bh")) say(e, json_pack("{s:i}", "hp", a));
  else if (!strcmp(e, "cp")) say(e, json_object());
  else N.ls = -99;                                                 // at the crystal: say so at once
}
static void lobby_list(void) {                                     // the list of open rooms says who's the host, and how many are in
  if (!N.lob || chan_state(N.lob) != CH_JOINED) return;
  char k[120] = "";
  if (N.ch && N.host) snprintf(k, sizeof k, "%s %d %d %d", N.code, N.n, N.playing, N.lvl);
  if (!strcmp(k, N.listed)) return;
  strcpy(N.listed, k);
  if (!k[0]) chan_send(N.lob, json_pack("{s:s}", "t", "untrack"));
  else chan_send(N.lob, json_pack("{s:s,s:{s:s,s:s,s:i,s:s,s:i}}", "t", "track", "p", "c", N.code, "h", N.me, "n", N.n ? N.n : 1, "st", N.playing ? "play" : "lobby", "l", N.lvl));
}
static void track(void) {
  if (N.ch && chan_state(N.ch) == CH_JOINED) chan_send(N.ch, json_pack("{s:s,s:{s:s,s:f,s:i,s:s,s:i,s:s}}", "t", "track", "p", "n", N.me, "t", N.t, "host", N.host ? 1 : 0, "st", N.playing ? "play" : "lobby", "l", N.lvl, "r", N.run));
  lobby_list();
}
static void leave_room(void) {
  if (N.ch) chan_close(N.ch);
  N.ch = NULL; N.n = 0; N.run[0] = 0; N.host = N.playing = N.tracked = false; memset(N.r, 0, sizeof N.r);
  if (G.mode == SR_COOP) G.mode = SR_STORY;
  lobby_list();
}
static struct { char title[40], text[200]; int back; } note;
static void tell_user(const char *t, const char *s, int back) { ui = U_SAY; snprintf(note.title, sizeof note.title, "%s", t); snprintf(note.text, sizeof note.text, "%s", s); note.back = back; }
static void net_go(int l, const char *run, bool has, double cp) {
  snprintf(N.run, sizeof N.run, "%s", run); N.playing = true; N.lvl = l; memset(N.r, 0, sizeof N.r); N.boss = 12; N.wipe = 0; N.ls = 0;
  G.mode = SR_COOP; G.wi = l >> 2; G.li = l & 3; G.has_cp = has; G.cp = cp; ui = U_NONE; track();
  fade.t = 1; fade.next = F_NETGO;
}
static void clear_(void) { static const unsigned c[3] = {0x8ff7ffffu, FULL, 0xffd23fffu}; if (st != PLAY && st != PAUSE) return; st = CLEAR; st_t = 0; P.vx = 0; sprout_music(-1); snd("goal"); if (L.has_goal) burst(L.gx + 8, L.gy + 8, 30, c, 3, 3, .06, 40); }
static void people(json_t *s) {
  const char *k; json_t *l, *m;
  Mate a[16]; int n = 0, mine = -1;
  json_object_foreach(s, k, l) {
    m = json_array_get(l, 0);
    if (!*str(m, "n") || n == 16) continue;
    Mate b = {.t = num(m, "t", 0), .host = num(m, "host", 0) != 0, .play = !strcmp(str(m, "st"), "play"), .l = within(num(m, "l", 0), 0, SR_NL - 1)};
    snprintf(b.n, sizeof b.n, "%s", str(m, "n")); snprintf(b.r, sizeof b.r, "%s", str(m, "r"));
    int at = n++; while (at && a[at - 1].t > b.t) { a[at] = a[at - 1]; at--; }
    a[at] = b;
  }
  for (int i = 0; i < n; i++) if (!strcmp(a[i].n, N.me)) mine = i;
  if (n > ROOM_MAX && mine >= ROOM_MAX) { leave_room(); tell_user("ROOM FULL", "That room already has 6 players.", U_COOP); return; }
  N.n = n < 8 ? n : 8; memcpy(N.m, a, N.n * sizeof *a);
  int h = 0; for (int i = N.n; i--;) if (N.m[i].host) h = i;
  if (N.n && h == mine && !N.host) { N.host = true; track(); }
  if (N.n && !N.host) { N.lvl = N.m[h].l; if (N.m[h].play && N.m[h].r[0] && strcmp(N.run, N.m[h].r)) net_go(N.m[h].l, N.m[h].r, false, 0); }
  for (int i = 0; i < 8; i++) if (N.r[i].on) { bool in = false; for (int j = 0; j < N.n; j++) in |= !strcmp(N.m[j].n, N.r[i].n); if (!in) N.r[i].on = false; }
  lobby_list();
}
static void heard(const char *e, json_t *p) {
  if (!strcmp(e, "go")) { const char *r = str(p, "run"); if (*r && strcmp(r, N.run)) { json_t *c = json_object_get(p, "cp"); net_go(within(num(p, "l", 0), 0, SR_NL - 1), r, json_is_number(c), json_is_number(c) ? json_number_value(c) : 0); } return; }
  if (!*str(p, "r") || strcmp(str(p, "r"), N.run) || G.mode != SR_COOP || fade.next == F_NETGO) return;
  const int tx = num(p, "tx", -1), ty = num(p, "ty", -1);
  if (!strcmp(e, "p")) {
    const char *n = str(p, "n");
    Far *r = far_(n);
    for (int i = 0; i < 8 && !r; i++) if (!N.r[i].on) { r = &N.r[i]; memset(r, 0, sizeof *r); r->on = true; snprintf(r->n, sizeof r->n, "%s", n); r->x = num(p, "x", 0); r->y = num(p, "y", 0); }
    if (!r || !strcmp(n, N.me)) return;
    r->known = true; r->tx = num(p, "x", 0); r->ty = num(p, "y", 0); r->vx = num(p, "vx", 0); r->vy = num(p, "vy", 0); r->f = num(p, "f", 1) < 0 ? -1 : 1; r->pw = within(num(p, "pw", 0), 0, 2); r->fr = within(num(p, "fr", 0), 0, 3); r->d = num(p, "d", 0) != 0; r->g = num(p, "g", 0) != 0; r->b = num(p, "b", 0) != 0; r->at = frame_;
    return;
  }
  SrEnt *q = NULL;
  const int id = num(p, "i", -1);
  for (int i = 0; i < L.nen; i++) if (id >= 0 && L.en[i].id == id) q = &L.en[i];
  if (!strcmp(e, "k")) { if (q && !q->dead && !q->remove && q->type != EN_BOSS) { const unsigned c[2] = {FULL, q->type < 6 ? sr_world[L.wi].ecol[q->type] : FULL}; q->remove = true; burst(q->x + q->w / 2, q->y + q->h / 2, 8, c, 2, 1.6, .05, 16); } }
  else if (!strcmp(e, "sh")) { if (q && q->type == EN_BEETLE) { q->type = EN_SHELL; q->kick = 0; q->wake = 420; } }
  else if (!strcmp(e, "bk")) sr_bump(tx, ty, within(num(p, "pw", 0), 0, 2), false);
  else if (!strcmp(e, "gm")) { if (sr_at(tx, ty) == 11) L.map[ty * L.w + tx] = 0; }
  else if (!strcmp(e, "it")) { for (int i = 0; i < L.nitem; i++) if (L.item[i].tx == tx && L.item[i].ty == ty) { L.item[i].dead = true; break; } }
  else if (!strcmp(e, "cp")) { if (L.has_cp && !L.cp_on) { L.cp_on = G.has_cp = true; G.cp = L.cpx - 2; } }
  else if (!strcmp(e, "bh")) { const int hp = num(p, "hp", 12), b = arena_boss(); if (hp < N.boss) N.boss = sr_boss_hp = hp; if (b >= 0 && !L.en[b].dead && L.en[b].hp > hp) { L.en[b].hp = hp; L.en[b].inv = 60; if (hp <= 0) sr_boss_die(&L.en[b]); } }
  else if (!strcmp(e, "clr")) clear_();
}
static void new_run(bool cp) {                                     // the host: off we go
  char r[8]; rand_id(r, 6);
  json_t *p = json_pack("{s:i,s:s}", "l", N.lvl, "run", r);
  if (cp && G.has_cp) json_object_set_new(p, "cp", json_real(G.cp)); else if (cp) json_object_set_new(p, "cp", json_null());
  say("go", p);
  net_go(N.lvl, r, cp && G.has_cp, G.cp);
}
static void net_tick(void) {                                       // once for every step of a level
  if (!COOP) return;
  const int fr = !P.ground ? 3 : fabs(P.vx) > .2 ? (int[]){1, 0, 2, 0}[(int)floor(P.anim) & 3] : 0;
  char k[120];
  const int x = floor(P.x + .5), y = floor(P.y + .5); const double vx = floor(P.vx * 10 + .5) / 10, vy = floor(P.vy * 10 + .5) / 10;
  snprintf(k, sizeof k, "%d %d %.1f %.1f %d %d %d %d%d%d", x, y, vx, vy, P.face, P.power, fr, P.dead, P.at_goal, P.bubble && P.inv > 0);
  if ((strcmp(k, N.key) && frame_ - N.ls >= 7) || frame_ - N.ls >= 60) {
    N.ls = frame_; strcpy(N.key, k);
    say("p", json_pack("{s:i,s:i,s:f,s:f,s:i,s:i,s:i,s:i,s:i,s:i}", "x", x, "y", y, "vx", vx, "vy", vy, "f", P.face, "pw", P.power, "fr", fr, "d", P.dead ? 1 : 0, "g", P.at_goal ? 1 : 0, "b", P.bubble && P.inv > 0 ? 1 : 0));
  }
  for (int i = 0; i < 8; i++) {
    Far *r = &N.r[i];
    if (!r->on || !r->known) continue;
    const int age = frame_ - r->at < 10 ? frame_ - r->at : 10; const double gx = r->tx + r->vx * age, gy = r->ty + (r->d ? 0 : r->vy * (age < 4 ? age : 4));
    r->x += (gx - r->x) * .3; r->y += (gy - r->y) * .3;
    if (fabs(gx - r->x) > 80 || fabs(gy - r->y) > 80) { r->x = gx; r->y = gy; }
  }
  if (N.host && st == PLAY && N.n) {
    bool all = true, up = false;
    for (int i = 0; i < N.n; i++) { const Far *r = far_(N.m[i].n); const bool mine = !strcmp(N.m[i].n, N.me), g = mine ? P.at_goal : r && r->g, d = mine ? P.dead : r && r->d, known = mine || r; all &= known && g; up |= known && !d && !g; }
    if (all) { say("clr", json_object()); clear_(); return; }
    if (up) N.wipe = 0; else if (++N.wipe > 120) { N.wipe = 0; new_run(true); }
  }
  if (P.dead && P.dead_t > 80) { const Far *b = NULL; for (int i = 0; i < 8; i++) { const Far *r = &N.r[i]; if (r->on && r->known && !r->d && !r->g && frame_ - r->at < 240 && (!b || r->x > b->x)) b = r; } if (b) sr_bubble(0, b->x, b->y); }
  if ((P.at_goal || P.dead) && !fade.next) {                       // watch the others
    for (int i = 0; i < N.n; i++) { const Far *r = far_(N.m[i].n); if (r && r->known && !r->d && !r->g) { const double pc = r->x + 6; if (pc > sr_cam + W * .5) sr_cam = pc - W * .5; if (pc < sr_cam + W * .3) sr_cam = pc - W * .3; const double most = L.w * T - W; sr_cam = sr_cam < 0 ? 0 : sr_cam > most ? most : sr_cam; break; } }
  }
}
static void net_frame(void) {
  json_t *m;
  if (N.lob) {
    if (chan_state(N.lob) == CH_LOST) { chan_close(N.lob); N.lob = NULL; N.nr = 0; N.listed[0] = 0; }
    else { lobby_list(); while ((m = chan_recv(N.lob))) { if (!strcmp(str(m, "t"), "state")) { const char *k; json_t *l; N.nr = 0; json_object_foreach(json_object_get(m, "s"), k, l) { json_t *o = json_array_get(l, 0); if (strlen(str(o, "c")) == 5 && num(o, "n", 9) < 6 && N.nr < 24) { snprintf(N.room[N.nr].c, 6, "%s", str(o, "c")); snprintf(N.room[N.nr].h, 24, "%s", str(o, "h")); N.room[N.nr].n = num(o, "n", 1); N.room[N.nr].l = within(num(o, "l", 0), 0, SR_NL - 1); N.room[N.nr++].play = !strcmp(str(o, "st"), "play"); } } } json_decref(m); } }
  }
  if (!N.ch) return;
  const ChanState s = chan_state(N.ch);
  if (s == CH_LOST || (!N.tracked && ticks_to_millisecs(gettime()) - N.since > 15000)) {
    const int h = chan_http(N.ch); const bool was = N.tracked;
    leave_room(); if (st != TITLE) { st = TITLE; st_t = 0; fade.next = F_NONE; fade.t = 0; sprout_music(0); }
    tell_user(was ? "CONNECTION LOST" : "COULD NOT CONNECT", h == 403 ? "The Arcade's server isn't letting Wiis in yet." : was ? "The connection to the room was lost." : "Could not reach the server. Check your Internet.", U_COOP);
    return;
  }
  if (s == CH_JOINED && !N.tracked) { N.tracked = true; track(); if (ui == U_WAIT) ui = U_ROOM; }
  while (N.ch && (m = chan_recv(N.ch))) {
    const char *t = str(m, "t");
    if (!strcmp(t, "state")) people(json_object_get(m, "s")); else if (!strcmp(t, "b")) heard(str(m, "e"), json_object_get(m, "p"));
    json_decref(m);
  }
}
static void wait_(const char *t) { ui = U_WAIT; snprintf(note.title, sizeof note.title, "%s", t); }
static void room_open(const char *code, bool create) {
  char t[32];
  if (!signed_in()) return;
  leave_room();
  snprintf(N.code, sizeof N.code, "%s", code); snprintf(N.me, sizeof N.me, "%s", save.name); snprintf(t, sizeof t, "sprout-room-%s", N.code);
  N.t = floor(net_now()); N.host = create; N.lvl = K.u < SR_NL - 1 ? K.u : SR_NL - 1; N.since = ticks_to_millisecs(gettime());
  N.ch = chan_open(t, N.me);
  wait_("CONNECTING...");
}
static void coop_screen(void) {                                    // back in the room after a level
  N.playing = false; N.run[0] = 0;
  const int next = G.wi * 4 + G.li + 1;
  if (N.host) N.lvl = next < SR_NL - 1 ? (next < K.u ? next : K.u) : SR_NL - 1;
  track();
  if (N.ch) ui = U_ROOM; else { G.mode = SR_STORY; ui = U_COOP; }
}

static bool was_j[4], was_r[4];
static void fresh(void) { for (int i = 0; i < 4; i++) was_j[i] = was_r[i] = true; }      // the button that started this doesn't jump as well
#include "sproutui.h"

// ---------- one sixtieth of a second ----------
static void keys(int i, SrKeys *k) {                               // one controller
  const Pad *p = &pads[i];
  if (!p->on) return;
  const bool nun = p->stick && p->ir;
  k->l |= p->held & B_LEFT || p->sx < -.4f; k->r |= p->held & B_RIGHT || p->sx > .4f;
  k->jump |= (p->held & (B_2 | B_A)) != 0 || (nun && p->held & B_C);
  k->run |= (p->held & (B_1 | B_B | B_MINUS | B_Z)) != 0 || (!nun && p->held & B_C);
}
static void step(void) {
  frame_++;
  if (fade.t) { fade.v += .08f; if (fade.v >= 1) { const int f = fade.next; fade.v = 1; fade.t = 0; fade.next = F_NONE; dark(f); } } else fade.v = fade.v > .08f ? fade.v - .08f : 0;
  const bool held = fade.next != F_NONE;
  switch (st) {
    case INTRO: if (!held && ++st_t > 100) { st = PLAY; sprout_music(G.wi); } break;
    case PAUSE: if (G.mode != SR_COOP) break;                      // the others play on
    case PLAY: {
      if (held && G.mode == SR_COOP) break;
      SrKeys k[4]; memset(k, 0, sizeof k);
      if (st == PLAY && !ui && !held) { if (sr_n > 1) for (int i = 0; i < sr_n; i++) keys(who[i], &k[i]); else for (int i = 0; i < 4; i++) keys(i, &k[0]); }
      for (int i = 0; i < 4; i++) { k[i].p_jump = k[i].jump && !was_j[i]; k[i].p_run = k[i].run && !was_r[i]; was_j[i] = k[i].jump; was_r[i] = k[i].run; }
      if (held) break;
      sr_step(k); parts_step(); net_tick();
      if (sr_state == SR_DIED) { sr_state = SR_PLAYING; died(); } else if (sr_state == SR_CLEARED && st == PLAY) { st = CLEAR; st_t = 0; }
      break; }
    case CLEAR:
      st_t++; sr_after(); parts_step();
      if (held) break;
      if (G.mode == SR_TEST || G.mode == SR_COURSE) { if (st_t > 80) finish(); break; }
      if (st_t > 70 && G.time > 0) { const int d = G.time < 3 ? G.time : 3; G.time -= d; G.score += d * 50; if (st_t % 4 == 0) snd("tick"); if (!G.time) L.done_t = st_t; }
      if (!G.time && L.done_t >= 0 && st_t > L.done_t + 100) finish(); else if (!G.time && L.done_t < 0) L.done_t = st_t;
      break;
    case ENDING: st_t++; if (H - st_t * .45f + 14 * 14 < H * .5f) st_t--; break;
    case EDIT: if (!ui) ed_step(); break;
    default: st_t++;
  }
}
static void dither(void) {
  if (fade.v <= 0) return;
  const int k = (int)(fade.v * 16 + .5f);
  mask_part(&t_dith[k], 0, 0, W, H, 0, 0, W / 8.0f, H / 4.0f, NIGHT);
}
static bool aims(void) { for (int i = 0; i < 4; i++) if (pads[i].ir) return true; return false; }
static void leave(void) { leave_room(); if (N.lob) { chan_close(N.lob); N.lob = NULL; } tune_end(); art_free(); left_ = true; input_sideways(false); input_sticks(false); ui_nav(true); scene_go(shop_home); }
void sprout_scene(void) {
  static bool open;
  static u64 last;
  static int was;
  if (!pack_use(pack_sprout_bin)) { rect(0, 0, gW, GH, NIGHT); ui_spinner(gW / 2, GH / 2, 26, MINT); open = false; return; }
  const u64 t = gettime();
  if (left_ && open) { left_ = open = false; }
  if (!open) {
    open = true; last = t; W = (int)(gW / 2); acc = 0;
    sr_random = dice; sr_sfx = snd; sr_burst = burst; sr_bits = bits; sr_song = song; sr_net = tell;
    art_load(); memset(&G, 0, sizeof G); memset(&N, 0, sizeof N); N.boss = 12; nparts = 0; amb_w = -1; memset(&fade, 0, sizeof fade);
    if (file_read("sprout", &K, sizeof K) != sizeof K || K.magic != KEEP_MAGIC || K.u < 0 || K.u > SR_NL || K.power < 0 || K.power > 2 || K.lives < 0) { memset(&K, 0, sizeof K); K.magic = KEEP_MAGIC; K.lives = 5; }
    G.lives = K.lives; G.score = K.score; G.gems = K.gems; G.power = K.power;
    people_here = 1; who[0] = 0; st = was = TITLE; ui = U_NONE; st_t = frame_ = 0; courses_load(); sprout_music(0);
  }
  double dt = ticks_to_microsecs(t - last) / 1e6;
  last = t;
  if (fabs(dt - 1 / 60.0) < .004) dt = 1 / 60.0;                   // a frame on a 60 Hz TV
  acc += dt > .1 ? .1 : dt;
  net_frame(); tune_frame();
  const bool playing = (st == PLAY || st == INTRO || st == CLEAR) && !ui, edit = st == EDIT && !ui;
  input_sideways(!edit || !aims()); input_sticks(playing || (st == MAP && !ui)); ui_nav(typing || ui || !(playing || edit || st == MAP));
  if (playing || (st == MAP && !ui)) input_no_hands();
  sides = false; for (int i = 0; i < 4; i++) if (pads[i].on && pads[i].side) sides = true;
  for (int i = 0; i < 4 && acc >= 1 / 60.0 - 1e-6; i++) { step(); acc -= 1 / 60.0; }
  if (acc > .1) acc = 0;
  if (st * 32 + ui != was) { was = st * 32 + ui; ui_refocus(); }
  screens();
}
