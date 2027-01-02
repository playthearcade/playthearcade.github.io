// Space Strike, as on the website, on a TV: fly with the pointer, the + Pad or a stick. Up to four Wii Remotes fly together.
// The rules are in spacegame.c.
#include "assets.h"
#include "audio.h"
#include "board.h"
#include "net.h"
#include "pack.h"
#include "save.h"
#include "shop.h"
#include "spacegame.h"
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ACC    0x7ee7ffffu
#define PINK   0xff5fa2ffu
#define GOLD   0xffd166ffu
#define TEXT   0xdcecffffu
#define MUTE   0x8aa2c0ffu
#define PANEL  0x0a1529ffu
#define EDGE   0x244158ffu
#define INKY   0x04121fffu
#define K      (2 / 3.0f)                         // the website's 960 x 720 field on a 480 tall screen
enum { MENU, LEVELS, SETTINGS, HOWTO, PLAY, PAUSE, CLEAR, OVER };

// ---------- what's kept ----------
#define KEEP_MAGIC 0x53504331u    // SPC1
static struct { u32 magic; s32 unlocked, best, best_co; u8 vol, muted, still, diff, autofire, players, pad[2]; } P;
static void keep(void) { file_write("space", &P, sizeof P); }

// ---------- state ----------
static SpGame G;
static int scr, was, world, who[4], sure;
static double now;                                                // seconds
static float ox, quake, trail;
static Tex t_enemy, t_flash, t_boss, t_lit, t_ship, t_flame, t_shot, t_eshot, t_power, t_blob, t_vig, t_ring, t_title, t_win, t_final, t_lose, t_disp, t_body;
typedef struct { float x, y, vx, vy, life, max, size; Col c; } Bit;
static Bit bits[420];
static int nbits;
static struct { float x, y, r, a, sp, ph; Col c; } stars[140];
static float frnd(float a, float b) { return a + (rand() / (RAND_MAX + 1.0f)) * (b - a); }
static double dice(void) { u32 r[2]; rand_bytes(r, 8); return (r[0] >> 5) * 67108864.0 / 9007199254740992.0 + (r[1] >> 6) / 9007199254740992.0; }

static void play_(const char *n) { if (!P.muted) pack_sfx(n, P.vol * 330 / 100 > 255 ? 255 : P.vol * 330 / 100); }
static void sound(int k) {
  static const char *const n[] = {"shoot", "eshoot", "kill", "bigkill", "hit", "power_", "level"};
  static double at[7];
  if (now - at[k] < .04 && now >= at[k]) return;                  // the same one twice at once is only louder
  at[k] = now; play_(n[k]);
}
static void click(void) { play_("ui"); }
static void boom(double x, double y, unsigned c, int n, double power) {
  for (int i = 0; i < n; i++) {
    if (nbits == 420) return;
    float a = frnd(0, 6.2831853f), sp = frnd(40, 250) * power, l = frnd(.28f, .72f);
    bits[nbits++] = (Bit){x, y, cosf(a) * sp, sinf(a) * sp, l, l, frnd(1.4f, 3.4f), c};
  }
}
static void shake(double v) { if (!P.still) quake = quake + v > 22 ? 22 : quake + v; }

// ---------- pieces ----------
static void soft(float x, float y, float w, float h, float r, Col c) { rrect(x, y, w, h, r, c, c); }
static void panel(float w, float h, float *x, float *y) {
  *x = gW / 2 - w / 2; *y = GH / 2 - h / 2;
  soft(*x - 6, *y + 4, w + 12, h + 8, 20, 0x00000050); soft(*x, *y, w, h, 15, EDGE); soft(*x + 1, *y + 1, w - 2, h - 2, 14, PANEL);
}
// words with room between the letters, as the website spaces them (em: how much, in letter heights)
static float wide_w(Font f, float px, float em, const char *s) { float w = text_w(f, px, s); for (const char *q = s; *q; q++) if ((*q & 0xc0) != 0x80) w += em * px; return w - em * px; }
static void spaced(Font f, float px, float em, float x, float y, Align a, Col c, const char *s) {
  float w = wide_w(f, px, em, s);
  x -= a == AC ? w / 2 : a == AR ? w : 0;
  while (*s) { char b[5] = {0}; int n = 1; b[0] = *s; while ((s[n] & 0xc0) == 0x80 && n < 4) { b[n] = s[n]; n++; } text(f, px, x, y, AL, c, b); x += text_w(f, px, b) + em * px; s += n; }
}
typedef enum { PRIMARY, PLAIN, GHOST } Look;
static bool button(float x, float y, float w, float h, const char *t, Look l) {
  float g = 0;
  bool hit = ui_hot(x, y, w, h, &g, NULL);
  if (l == PRIMARY) {
    soft(x - 3, y + 3, w + 6, h + 5, 10, 0x50beff22);
    rrect(x, y, w, h, 8, lerpc(0x7cdff8ff, 0xb5f0ffff, g), lerpc(0x3a92d0ff, 0x58b4f0ff, g));
  } else {
    soft(x, y, w, h, 8, lerpc(l == GHOST ? 0x1e2a40ff : 0x244158ff, 0x5aa5bdff, g)); soft(x + 1, y + 1, w - 2, h - 2, 7, lerpc(l == GHOST ? PANEL : 0x11223aff, 0x1d4058ff, g));
  }
  float px = l == GHOST ? 13 : 15, em = .12f, tw = wide_w(FX, px, em, t);
  if (tw > w - 16) { px *= (w - 16) / tw; }
  spaced(FX, px, em, x + w / 2, y + h / 2, AC, l == PRIMARY ? INKY : l == GHOST ? lerpc(MUTE, TEXT, g) : TEXT, t);
  if (hit) click();
  return hit;
}
static int seg(float x, float y, float w, float h, const char *const *t, int n, int on, u32 off) {
  int hit = -1; const float cw = w / n;
  soft(x, y, w, h, 8, 0x2a3a52ff); soft(x + 1, y + 1, w - 2, h - 2, 7, 0x0d1a30ff);
  for (int i = 0; i < n; i++) {
    float g = 0;
    bool o = off >> i & 1;
    if (!o && ui_hot(x + i * cw, y, cw, h, &g, NULL)) { hit = i; click(); }
    if (i == on) soft(x + i * cw + 2, y + 2, cw - 4, h - 4, 6, 0x78dbf3ff); else if (g > .02f) soft(x + i * cw + 2, y + 2, cw - 4, h - 4, 6, alpha(0xffffff18, g));
    text_fit(i == on ? FX : FY, 14, x + (i + .5f) * cw, y + h / 2, cw - 10, AC, i == on ? INKY : o ? 0x45546cff : lerpc(MUTE, TEXT, g), t[i]);
  }
  return hit;
}
static bool toggle(float x, float y, bool on) {
  float g = 0;
  bool hit = ui_hot(x, y, 76, 32, &g, NULL);
  soft(x, y, 76, 32, 16, on ? lerpc(ACC, 0xc4f4ffff, g) : 0x2f3d54ff); if (!on) soft(x + 1, y + 1, 74, 30, 15, lerpc(0x131f35ff, 0x22344fff, g));
  spaced(FX, 13.5f, .14f, x + 38, y + 16, AC, on ? INKY : MUTE, on ? "ON" : "OFF");
  return hit;
}
static void head(float x, float y, float w, const char *a, const char *b) { spaced(FX, 24, .12f, x + 26, y + 34, AL, 0xffffffff, a); spaced(FY, 12.5f, .14f, x + w - 26, y + 36, AR, MUTE, b); }
static bool back(void) { return (any.down & (B_B | B_HOME)) != 0; }
// one cell of a picture that's c cells across, turned a radians about (x, y) on the screen. half: from its middle to its edge
static void cell(Tex *t, int i, int across, float cw, float x, float y, float half, float a, Col c, bool lit, Col glow) {
  const float s0 = i % across * cw / t->w, t0 = i / across * cw / t->h, s1 = s0 + cw / t->w, t1 = t0 + cw / t->h, co = cosf(a) * half, si = sinf(a) * half;
  float p[4][2] = {{x - co + si, y - si - co}, {x + co + si, y + si - co}, {x + co - si, y + si + co}, {x - co - si, y - si + co}};
  if (lit) tex_duo_part(t, p, s0, t0, s1, t1, glow, 0xffffffff); else tex_part(t, p, s0, t0, s1, t1, c);
}
static int pads_on(int *out) { int n = 0; for (int i = 0; i < 4; i++) if (pads[i].on) { if (out) out[n] = i; n++; } return n; }

// ---------- space ----------
static void stars_new(void) {
  for (int i = 0; i < 140; i++) {
    float l = frnd(0, 1);
    stars[i].x = frnd(0, 854); stars[i].y = frnd(0, GH); stars[i].r = l < .6f ? 1 : l < .92f ? 1.3f : 1.8f; stars[i].a = frnd(.18f, .73f); stars[i].sp = (9 + l * 62) * K; stars[i].ph = frnd(0, 6.28f); stars[i].c = l > .9f ? 0xcfeaffff : 0x9fc4e8ff;
  }
}
static void space(float dt, float speed) {
  const SpLevel *l = &sp_level[G.level];
  const float t = now;
  vgrad(-20, -20, gW + 40, GH + 40, l->bg[0], l->bg[1]);
#define BLOB(x, y, r, c) mask_draw(&t_blob, ox + (x) * K - (r) * K, (y) * K - (r) * K, (r) * 2 * K, (r) * 2 * K, c)
  BLOB(240 + sinf(t * .14f) * 70, 202, 400, 0x583cc821); BLOB(787 + cosf(t * .11f) * 80, 475, 340, 0x00b4dc1a); BLOB(480 + sinf(t * .07f) * 120, 648, 300, 0xc83c8c0f);
  mask_draw(&t_vig, 0, 0, gW, GH, 0x0000008c);
  for (int i = 0; i < 140; i++) {
    if (stars[i].x > gW) continue;
    stars[i].y += stars[i].sp * speed * dt;
    if (stars[i].y > GH + 3) { stars[i].y = -3; stars[i].x = frnd(0, 854); }
    rect(stars[i].x, stars[i].y, stars[i].r, stars[i].r, alpha(stars[i].c, stars[i].a * (.65f + .35f * sinf(t * 2 + stars[i].ph))));
  }
}
static void bits_step(float dt) {
  float drag = 1 - 2.4f * dt;
  for (int i = nbits - 1; i >= 0; i--) { Bit *b = &bits[i]; b->life -= dt; if (b->life <= 0) { bits[i] = bits[--nbits]; continue; } b->x += b->vx * dt; b->y += b->vy * dt; b->vx *= drag; b->vy *= drag; }
}
static void field(void) {
  for (int i = 0; i < G.npu; i++) { const SpPower *u = &G.pu[i]; float a = sinf(u->t * 2) * .25f, co = cosf(a) * 21.33f, si = sinf(a) * 21.33f, x = ox + u->x * K, y = u->y * K, s = u->type / 3.0f, p[4][2] = {{x - co + si, y - si - co}, {x + co + si, y + si - co}, {x + co - si, y + si + co}, {x - co - si, y - si + co}}; tex_part(&t_power, p, s, 0, s + 1 / 3.0f, 1, 0xffffffff); }
  for (int i = 0; i < G.nen; i++) {
    const SpEnemy *e = &G.en[i];
    if (!e->alive || e->state == EN_WAIT) continue;
    const SpType *t = &sp_type[e->type];
    const float x = ox + e->x * K, y = e->y * K;
    if (e->flash > 0) cell(&t_flash, t->shape, 14, 72, x, y, 36 * K * (t->r > 17 ? 1.15f : 1), e->angle, 0, true, t->color); else cell(&t_enemy, e->type, 14, 72, x, y, 36 * K, e->angle, 0xffffffff, false, 0);
    if (t->hp > 1 && e->hp < t->hp) { rect(x - 12, y - 19, 24, 2.5f, 0x00000080); rect(x - 12, y - 19, 24.0f * e->hp / t->hp, 2.5f, t->color); }
  }
  if (G.boss.on) {
    const float x = ox + G.boss.x * K, y = G.boss.y * K, s = 1 + sinf(now * 3) * .02f, h = 82.67f * K * s;
    cell(&t_boss, sp_level[G.level].world, 8, 124, x, y, h, 0, 0xffffffff, false, 0);
    mask_draw(&t_blob, x - 9, y - 9, 18, 18, alpha(0xffffffff, .5f + .4f * sinf(now * 6)));
    if (G.boss.flash > 0) cell(&t_lit, 0, 1, 124, x, y, h, 0, 0, true, 0xffffffff);
  }
  for (int i = 0; i < G.nb; i++) tex_draw(&t_shot, ox + (G.b[i].x - 16) * K, (G.b[i].y - 26) * K, 32 * K, 48 * K, 0xffffffff);
  for (int i = 0; i < G.ne; i++) { const float x = ox + G.e[i].x * K, y = G.e[i].y * K, h = 16 * K * 1.15f; float p[4][2] = {{x - h, y - h}, {x + h, y - h}, {x + h, y + h}, {x - h, y + h}}; tex_duo(&t_eshot, p, G.e[i].c, 0xffffffff); }
  for (int i = 0; i < G.n; i++) {
    const SpShip *p = &G.ship[i];
    if (p->dead) continue;
    const float x = ox + p->x * K, y = p->y * K;
    if (!(p->invuln > 0 && (int)(p->invuln * 12) % 2 == 0)) {
      tex_draw(&t_flame, x - 8 * K, y + 12 * K, 16 * K, (14 + 8 * frnd(.7f, 1.2f)) * K, 0xffffffff);
      cell(&t_ship, i, 4, 80, x, y, 40 * K, 0, 0xffffffff, false, 0);
    }
    if (p->shield) mask_draw(&t_ring, x - 27 * K, y - 27 * K, 54 * K, 54 * K, alpha(ACC, .6f + .25f * sinf(now * 7)));
  }
}
static void bits_draw(void) { for (int i = 0; i < nbits; i++) { const Bit *b = &bits[i]; float a = b->life / b->max, s = b->size * (.4f + a * .9f) * K + .3f; rect(ox + b->x * K - s / 2, b->y * K - s / 2, s, s, alpha(b->c, a)); } }
static void hud(void) {
  const SpLevel *l = &sp_level[G.level];
  const float lx = gW > 700 ? 30 : 26, rx = gW - lx;
  char b[64];
  spaced(FY, 12, .14f, lx, 30, AL, MUTE, "SCORE"); snprintf(b, sizeof b, "%06d", G.score); spaced(FX, 19, .05f, lx, 48, AL, 0xffffffff, b);
  snprintf(b, sizeof b, "LEVEL %d · %s", G.level + 1, l->name);
  for (char *q = b; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
  spaced(FX, 14, .12f, gW / 2, 31, AC, ACC, b);
  if (G.boss.on) { float w = 176, x = gW / 2 - w / 2, f = G.boss.hp / G.boss.max * w; soft(x, 44, w, 6, 3, 0xffffff1f); if (f > 1) { rect(x, 44, f, 6, PINK); grad4(x, 44, f, 6, PINK, lerpc(PINK, GOLD, f / w), lerpc(PINK, GOLD, f / w), PINK); } }
  spaced(FY, 12, .14f, rx, 30, AR, MUTE, "SHIPS");
  for (int i = 0; i < G.lives && i < 5; i++) { float x = rx - 7 - i * 17; tri(x - 6.5f, 54, x + 6.5f, 54, x, 42, ACC); }
  if (G.lives > 5) textf(FX, 15, rx - 92, 48, AR, ACC, "+%d", G.lives - 5);
}

// ---------- playing ----------
static void go(int level) {
  int on[4], n = pads_on(on);
  if (n < 1) { n = 1; on[0] = 0; }
  if (P.players > n) P.players = n;
  if (P.players < 1) P.players = 1;
  for (int i = 0; i < 4; i++) who[i] = on[i < n ? i : 0];
  nbits = 0; quake = 0;
  sp_run(&G, level, P.diff, P.players);
  scr = PLAY;
}
static void next(void) { nbits = 0; quake = 0; if (G.level + 1 >= SP_LEVELS) sp_run(&G, 0, P.diff, G.n); else sp_start(&G, G.level + 1); scr = PLAY; }
static void steer(const Pad *p, SpKeys *k) {
  if (p->held & (B_A | B_B | B_1 | B_2 | B_C | B_Z)) k->fire = true;
  const float m = p->sx * p->sx + p->sy * p->sy;
  const u32 d = p->held & (B_LEFT | B_RIGHT | B_UP | B_DOWN);
  if (m > .01f) { const float s = m > 1 ? 1 / sqrtf(m) : 1; k->ax = p->sx * s; k->ay = p->sy * s; k->aim = false; }
  else if (d) {
    k->ax = !!(d & B_RIGHT) - !!(d & B_LEFT); k->ay = !!(d & B_DOWN) - !!(d & B_UP); k->aim = false;
    if (k->ax && k->ay) { k->ax *= .7071; k->ay *= .7071; }
  } else if (p->ir && !p->stick && !k->ax && !k->ay) { k->aim = true; k->tx = (p->x - ox) / K; k->ty = p->y / K + 26; }
}
static void finish(void) {
  s32 *best = G.n > 1 ? &P.best_co : &P.best;
  if (G.score > *best) *best = G.score;
  if (G.state == SP_CLEAR) { int u = G.level + 2; if (u > SP_LEVELS) u = SP_LEVELS; if (u > P.unlocked) P.unlocked = u; scr = CLEAR; } else { play_("over"); scr = OVER; }
  keep();
}
static void play_frame(float dt) {
  SpKeys k[4];
  memset(k, 0, sizeof k);
  bool lost = false;
  const int lives = G.lives;
  for (int i = 0; i < G.n; i++) {
    k[i].fire = P.autofire;
    if (G.n > 1) { steer(&pads[who[i]], &k[i]); lost |= !pads[who[i]].on; } else for (int j = 0; j < 4; j++) if (pads[j].on) steer(&pads[j], &k[0]);
  }
  lost |= !pads_on(NULL);
  bool dead[4]; for (int i = 0; i < 4; i++) dead[i] = G.ship[i].dead;
  sp_step(&G, dt, k);
  if (G.lives < lives) for (int i = 0; i < G.n; i++) if (G.ship[i].dead && !dead[i]) rumble(who[i], 20);
  trail -= dt;
  if (trail <= 0) { trail = .045f; for (int i = 0; i < G.n; i++) if (!G.ship[i].dead && nbits < 420) bits[nbits++] = (Bit){G.ship[i].x + frnd(-3, 3), G.ship[i].y + 16, frnd(-22, 22), frnd(40, 110), .3f, .3f, frnd(1.4f, 2.8f), 0x7ee7ffbf}; }
  if (G.state != SP_PLAYING) finish();
  else if (any.down & (B_PLUS | B_HOME) || lost) { scr = PAUSE; click(); }
}

// ---------- the other screens ----------
static void dim(float a) { rect(0, 0, gW, GH, alpha(0x03060eff, a)); mask_draw(&t_blob, gW / 2 - 330, 153 - 250, 660, 500, alpha(0x1a3a70ff, a * .55f)); }
static void menu(void) {
  static const char *const num_[4] = {"1", "2", "3", "4"};
  const int on = pads_on(NULL);
  const bool many = on > 1;
  float x, y; const float w = 420, h = many ? 432 : 404;
  dim(.72f); panel(w, h, &x, &y);
  tex_draw(&t_title, gW / 2 - 170, y + 8, 340, 132, 0xffffffff);
  spaced(FY, 12.5f, .32f, gW / 2, y + 150, AC, MUTE, "TOP-DOWN SPACE SHOOTER");
  char b[32]; snprintf(b, sizeof b, "%d", P.best);
  const char *hs = "HIGH SCORE"; float a = wide_w(FY, 12.5f, .2f, hs), c = text_w(FX, 17, b), sx = gW / 2 - (a + 10 + c) / 2;
  spaced(FY, 12.5f, .2f, sx, y + 178, AL, MUTE, hs); text(FX, 17, sx + a + 10, y + 177, AL, GOLD, b);
  float yy = y + 200;
  const float bx = x + 36, bw = w - 72;
  if (many) {
    u32 off = 0; for (int i = on; i < 4; i++) off |= 1u << i;
    if (P.players > on) P.players = on;
    spaced(FY, 12.5f, .14f, bx + 2, yy + 15, AL, MUTE, "PLAYERS");
    int v = seg(bx + 110, yy, bw - 110, 30, num_, 4, P.players - 1, off);
    if (v >= 0) { P.players = v + 1; keep(); }
    yy += 40;
  } else P.players = 1;
  ui_first();
  if (button(bx, yy, bw, 46, "PLAY", PRIMARY)) { go(P.unlocked - 1); return; }
  if (button(bx, yy + 55, bw, 38, "LEVELS", PLAIN)) { world = (P.unlocked - 1) / 10; scr = LEVELS; }
  if (button(bx, yy + 101, bw, 38, "SETTINGS", PLAIN)) { scr = SETTINGS; sure = 0; }
  if (button(bx, yy + 147, bw / 2 - 5, 34, "HOW TO PLAY", GHOST)) scr = HOWTO;
  if (button(bx + bw / 2 + 5, yy + 147, bw / 2 - 5, 34, "LEAVE", GHOST) || back()) scene_go(shop_home);
}
static void levels(void) {
  float x, y; const float w = 604, h = 428;
  char b[64];
  dim(.72f); panel(w, h, &x, &y);
  snprintf(b, sizeof b, "%d / %d UNLOCKED", P.unlocked, SP_LEVELS); head(x, y, w, "LEVELS", b);
  const int top = (P.unlocked - 1) / 10;
  for (int i = 0; i < 10; i++) {
    float g = 0, bx = x + 26 + i * 55.8f, by = y + 58;
    if (ui_hot(bx, by, 50, 34, &g, NULL)) { world = i; click(); }
    soft(bx, by, 50, 34, 7, i == world ? ACC : lerpc(0x24344dff, 0x4f93abff, g)); if (i != world) soft(bx + 1, by + 1, 48, 32, 6, lerpc(0x101d34ff, 0x1d3a52ff, g));
    textf(FX, 15, bx + 25, by + 17, AC, i == world ? INKY : i > top ? 0x4c5d78ff : lerpc(MUTE, 0xffffffff, g), "%d", i + 1);
  }
  int done = P.unlocked - 1 - world * 10;
  done = done < 0 ? 0 : done > 10 ? 10 : done;
  snprintf(b, sizeof b, "WORLD %d", world + 1); spaced(FX, 12.5f, .2f, x + 28, y + 112, AL, sp_world[world].accent, b);
  float tw = wide_w(FX, 12.5f, .2f, b);
  snprintf(b, sizeof b, "%s", sp_world[world].name); for (char *q = b; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
  spaced(FX, 15, .08f, x + 42 + tw, y + 111, AL, 0xe8f4ffff, b);
  snprintf(b, sizeof b, "%d / 10 CLEARED", done); spaced(FY, 12.5f, .12f, x + w - 28, y + 112, AR, MUTE, b);
  for (int i = 0; i < 10; i++) {
    const int n = world * 10 + i;
    const SpLevel *l = &sp_level[n];
    const bool open = n < P.unlocked, nx = n == P.unlocked - 1;
    const float cw = 103, bx = x + 26 + i % 5 * (cw + 9.25f), by = y + 128 + i / 5 * 116;
    float g = 0;
    if (nx) ui_first();
    if (open && ui_hot(bx, by, cw, 106, &g, NULL)) { click(); go(n); return; }
    gfx_push(0, 0, 1, open ? 1 : .4f);
    soft(bx, by, cw, 106, 8, lerpc(nx ? 0x4b8ba4ff : 0x22304aff, 0x7ee7ffff, g * .7f)); soft(bx + 1, by + 1, cw - 2, 104, 7, lerpc(0x121f36ff, 0x1c3a52ff, g));
    textf(FX, 20, bx + 11, by + 20, AL, open ? ACC : MUTE, "%02d", n + 1);
    if (open && strchr(l->name, ' ')) text_wrap(FY, 14, bx + 11, by + 45, cw - 16, 16, 2, 0xe8f4ffff, l->name); else text_fit(FY, 14, bx + 11, by + 45, cw - 18, AL, 0xe8f4ffff, open ? l->name : "Locked");
    spaced(FY, 12, .16f, bx + 11, by + 89, AL, l->boss ? PINK : MUTE, l->boss ? "BOSS" : "WAVE");
    gfx_pop();
  }
  if (button(gW / 2 - 90, y + h - 52, 180, 34, "BACK", GHOST) || back()) scr = MENU;
}
static void settings(void) {
  static const char *const df[3] = {"Relaxed", "Normal", "Arcade"}, *const fr[2] = {"Hold", "Automatic"}, *const nm[6] = {"Volume", "Sound effects", "Difficulty", "Screen shake", "Firing", "Progress"};
  float x, y; const float w = 540, h = 418;
  dim(.72f); panel(w, h, &x, &y); head(x, y, w, "SETTINGS", "AUDIO & GAMEPLAY");
  int v;
  for (int i = 0; i < 6; i++) { float yy = y + 62 + i * 48; spaced(FY, 15, .05f, x + 30, yy + 24, AL, 0xcfe4ffff, nm[i]); if (i < 5) rect(x + 26, yy + 47, w - 52, 1, 0xffffff0f); }
  const float r = x + w - 30;
  float yy = y + 62 + 8;
  for (int d = 0; d < 2; d++) {                                   // - and +
    float g = 0, bx = d ? r - 76 : r - 268;
    if (ui_hot(bx, yy, 34, 32, &g, NULL)) { int n = P.vol + (d ? 5 : -5); P.vol = n < 0 ? 0 : n > 100 ? 100 : n; if (P.vol && P.muted) P.muted = 0; click(); keep(); }
    soft(bx, yy, 34, 32, 8, lerpc(0x1a2c48ff, 0x2d5f78ff, g)); rect(bx + 11, yy + 15, 12, 2, ACC); if (d) rect(bx + 16, yy + 10, 2, 12, ACC);
  }
  soft(r - 226, yy + 13, 142, 6, 3, 0xffffff24); if (P.vol > 2) soft(r - 226, yy + 13, 142 * P.vol / 100.0f, 6, 3, ACC);
  circle(r - 226 + 142 * P.vol / 100.0f, yy + 16, 8, 0x4bb8e0ff); circle(r - 226 + 142 * P.vol / 100.0f, yy + 16, 6, 0xeafaffff);
  textf(FX, 15, r, yy + 16, AR, ACC, "%d", P.vol);
  if (toggle(r - 76, yy + 48, !P.muted)) { P.muted ^= 1; click(); keep(); }
  if ((v = seg(r - 270, yy + 95, 270, 34, df, 3, P.diff, 0)) >= 0) { P.diff = v; keep(); }
  if (toggle(r - 76, yy + 144, !P.still)) { P.still ^= 1; click(); keep(); }
  if ((v = seg(r - 210, yy + 191, 210, 34, fr, 2, P.autofire, 0)) >= 0) { P.autofire = v; keep(); }
  if (button(r - 190, yy + 239, 190, 34, sure == 1 ? "PRESS AGAIN" : sure == 2 ? "DONE" : "RESET", PLAIN)) { if (sure == 1) { P.unlocked = 1; P.best = P.best_co = 0; keep(); sure = 2; } else sure = 1; }
  text_fit(FY, 13, x + 112, yy + 256, w - 340, AL, sure == 1 ? PINK : MUTE, sure == 1 ? "Levels and high score go" : "");
  ui_first();
  if (button(gW / 2 - 90, y + h - 54, 180, 36, "BACK", GHOST) || back()) scr = MENU;
}
static void key(float x, float y, const char *k, const char *t) { float w = text_w(FX, 14, k) + 18; soft(x, y - 14, w, 29, 6, 0x3a4a63ff); soft(x + 1, y - 13, w - 2, 26, 5, 0x1d2b43ff); text(FX, 14, x + w / 2, y, AC, 0xeaf6ffff, k); text(FY, 14.5f, x + w + 10, y, AL, 0xc6dbffff, t); }
static void howto(void) {
  float x, y; const float w = 604, h = 420;
  dim(.72f); panel(w, h, &x, &y); head(x, y, w, "HOW TO PLAY", "CONTROLS");
  const float a = x + 28, b = x + w / 2 + 10;
  key(a, y + 78, "Point", "Your ship flies there"); key(b, y + 78, "A", "Hold to fire (or B)");
  key(a, y + 114, "+ Pad", "Fly, remote sideways"); key(b, y + 114, "2", "Hold to fire (or 1)");
  key(a, y + 150, "Stick", "Fly with a Nunchuk"); key(b, y + 150, "Z", "Hold to fire (or A, B)");
  key(a, y + 186, "+", "Pause"); key(b, y + 186, "2+ remotes", "Fly together");
  rect(x + 26, y + 212, w - 52, 1, 0xffffff12);
  text_wrap(FY, 14.5f, x + 28, y + 232, w - 56, 20, 2, MUTE, "Hostiles dive out of formation and shoot back: keep moving and clear them before they regroup.");
  static const struct { int t; const char *s; } u[3] = {{0, "upgrades your cannon"}, {1, "adds a shield"}, {2, "an extra ship"}};
  float ux = x + 20;
  for (int i = 0; i < 3; i++) { float p[4][2] = {{ux, y + 266}, {ux + 42, y + 266}, {ux + 42, y + 308}, {ux, y + 308}}, s = u[i].t / 3.0f; tex_part(&t_power, p, s, 0, s + 1 / 3.0f, 1, 0xffffffff); text(FY, 14.5f, ux + 42, y + 287, AL, 0xc6dbffff, u[i].s); ux += 42 + text_w(FY, 14.5f, u[i].s) + 18; }
  text_wrap(FY, 14.5f, x + 28, y + 322, w - 56, 20, 2, MUTE, "10 worlds of 10 levels. Clearing a level unlocks the next, and each world's boss waits on levels 4, 7 and 10.");
  ui_first();
  if (button(gW / 2 - 90, y + h - 52, 180, 36, "BACK", GHOST) || back()) scr = MENU;
}
static void pause_(void) {
  float x, y; const float w = 330, h = 272;
  rect(0, 0, gW, GH, 0x03060e9e); panel(w, h, &x, &y);
  spaced(FY, 12.5f, .4f, gW / 2, y + 34, AC, MUTE, "PAUSED"); spaced(FX, 27, .1f, gW / 2, y + 62, AC, 0xffffffff, "STAND BY");
  bool lost = false;
  for (int i = 0; i < G.n; i++) lost |= G.n > 1 ? !pads[who[i]].on : !pads_on(NULL);
  if (lost) text(FY, 14, gW / 2, y + 88, AC, GOLD, "A controller has gone. Turn it on to go on.");
  ui_first();
  if (button(x + 30, y + 104, w - 60, 44, "RESUME", PRIMARY) || (!lost && any.down & (B_B | B_PLUS))) { if (!lost) scr = PLAY; }
  if (button(x + 30, y + 157, w - 60, 38, "RESTART LEVEL", PLAIN)) { go(G.level); return; }
  if (button(x + 30, y + 204, w - 60, 36, "QUIT TO MENU", GHOST)) scr = MENU;
}
static void clear(void) {
  const bool final = G.level == SP_LEVELS - 1;
  float x, y; const float w = 440, h = 318;
  char b[3][16];
  rect(0, 0, gW, GH, 0x03060e9e); panel(w, h, &x, &y);
  spaced(FY, 12.5f, .4f, gW / 2, y + 32, AC, MUTE, final ? "CAMPAIGN COMPLETE" : "LEVEL CLEAR");
  tex_draw(final ? &t_final : &t_win, gW / 2 - 186, y + 44, 372, 44, 0xffffffff);
  char s[16]; snprintf(s, sizeof s, "%06d", G.score); text(FX, 42, gW / 2, y + 118, AC, 0xffffffff, s);
  snprintf(b[0], 16, "%d", G.kills); snprintf(b[1], 16, "%d%%", (int)(G.hits * 100.0 / (G.shots ? G.shots : 1) + .5)); snprintf(b[2], 16, "%d", G.lives > 0 ? G.lives : 0);
  static const char *const n[3] = {"KILLS", "ACCURACY", "SHIPS LEFT"};
  for (int i = 0; i < 3; i++) { float cw = (w - 56 - 20) / 3, cx = x + 28 + i * (cw + 10); soft(cx, y + 152, cw, 72, 8, 0x24324aff); soft(cx + 1, y + 153, cw - 2, 70, 7, 0x131f35ff); spaced(FY, 12, .1f, cx + cw / 2, y + 171, AC, MUTE, n[i]); text(FX, 22, cx + cw / 2, y + 200, AC, ACC, b[i]); }
  ui_first();
  if (button(x + 28, y + h - 68, 176, 44, final ? "PLAY AGAIN" : "NEXT LEVEL", PRIMARY)) { next(); return; }
  if (button(x + 212, y + h - 68, 104, 44, "REPLAY", PLAIN)) { go(G.level); return; }
  if (button(x + 324, y + h - 68, 88, 44, "MENU", GHOST) || back()) scr = MENU;
}
static void over(void) {
  float x, y; const float w = 400, h = 270;
  char b[48];
  rect(0, 0, gW, GH, 0x03060e9e); panel(w, h, &x, &y);
  spaced(FY, 12.5f, .4f, gW / 2, y + 34, AC, MUTE, "SIGNAL LOST"); tex_draw(&t_lose, gW / 2 - 186, y + 46, 372, 44, 0xffffffff);
  snprintf(b, sizeof b, "%06d", G.score); text(FX, 42, gW / 2, y + 122, AC, 0xffffffff, b);
  snprintf(b, sizeof b, "%d", G.n > 1 ? P.best_co : P.best);
  const char *l = G.n > 1 ? "BEST TOGETHER" : "BEST"; float a = wide_w(FY, 12.5f, .2f, l), c = text_w(FX, 17, b), sx = gW / 2 - (a + 10 + c) / 2;
  spaced(FY, 12.5f, .2f, sx, y + 163, AL, MUTE, l); text(FX, 17, sx + a + 10, y + 162, AL, GOLD, b);
  ui_first();
  if (button(x + 28, y + h - 70, 212, 46, "RETRY", PRIMARY)) { go(G.level); return; }
  if (button(x + 250, y + h - 70, 122, 46, "MENU", GHOST) || back()) scr = MENU;
}

void space_scene(void) {
  static bool open;
  static u64 last;
  if (!pack_use(pack_space_bin)) { rect(0, 0, gW, GH, 0x03050cff); ui_spinner(gW / 2, GH / 2, 26, ACC); open = false; return; }
  const u64 t = gettime();
  if (!open) {
    open = true; last = t;
    const struct { Tex *t; const char *n; } T[] = {{&t_enemy, "enemy"}, {&t_flash, "flash"}, {&t_boss, "boss"}, {&t_lit, "bosslit"}, {&t_ship, "ship"}, {&t_flame, "flame"}, {&t_shot, "shot"}, {&t_eshot, "eshot"}, {&t_power, "power"}, {&t_blob, "blob"}, {&t_vig, "vig"}, {&t_ring, "ring"}, {&t_title, "title"}, {&t_win, "win"}, {&t_final, "final"}, {&t_lose, "lose"}, {&t_disp, "disp"}, {&t_body, "body"}};
    for (int i = 0; i < (int)(sizeof T / sizeof *T); i++) pack_tex(T[i].t, T[i].n);
    font_pack(FX, &t_disp, pack_data("disp.g", NULL)); font_pack(FY, &t_body, pack_data("body.g", NULL));
    sp_random = dice; sp_sound = sound; sp_boom = boom; sp_shake = shake; sp_init();
    if (file_read("space", &P, sizeof P) != sizeof P || P.magic != KEEP_MAGIC || P.unlocked < 1 || P.unlocked > SP_LEVELS || P.diff > 2 || P.vol > 100) { memset(&P, 0, sizeof P); P.magic = KEEP_MAGIC; P.unlocked = 1; P.vol = 55; P.diff = SP_NORMAL; }
    if (P.players < 1 || P.players > 4) P.players = 1;
    stars_new(); memset(&G, 0, sizeof G); nbits = 0; quake = 0; scr = was = MENU; now = 0;
  }
  float dt = ticks_to_microsecs(t - last) / 1e6f;
  last = t;
  if (dt > .06f) dt = .06f;
  now += dt;
  ox = (gW - 640) / 2;
  input_sideways(true); input_sticks(scr == PLAY);
  if (scr != was) { ui_refocus(); was = scr; }
  ui_nav(scr != PLAY);
  if (scr == PLAY) { input_no_hands(); play_frame(dt); }
#ifdef TRACE
  if (any.held & B_1 && any.down & B_MINUS) { if (scr == PLAY) { if (G.boss.on) G.boss.hp = 6; for (int i = 0; i < G.nen - 1; i++) if (G.en[i].alive && G.en[i].state != EN_WAIT) { G.en[i].alive = false; boom(G.en[i].x, G.en[i].y, GOLD, 20, 1); } G.ship[0].power = 2; G.ship[0].shield = true; } else P.unlocked = 100; }
#endif
  quake = quake > 42 * dt ? quake - 42 * dt : 0;
  bits_step(dt);
  const bool sh = quake > .4f;
  if (sh) gfx_push(frnd(-1, 1) * quake * K, frnd(-1, 1) * quake * K, 1, 1);
  space(dt, scr == PLAY ? 1.15f : scr >= PAUSE ? .2f : .55f);
  if (scr >= PLAY) field();
  bits_draw();
  if (sh) gfx_pop();
  if (scr >= PLAY && ox > 1) { rect(0, 0, ox, GH, 0x03050c8c); rect(gW - ox, 0, ox, GH, 0x03050c8c); rect(ox - 1, 0, 1.4f, GH, 0x7ee7ff26); rect(gW - ox - .4f, 0, 1.4f, GH, 0x7ee7ff26); }
  if (scr == PLAY || scr == PAUSE) hud();
  switch (scr) { case MENU: menu(); break; case LEVELS: levels(); break; case SETTINGS: settings(); break; case HOWTO: howto(); break; case PAUSE: pause_(); break; case CLEAR: clear(); break; case OVER: over(); break; }
}
