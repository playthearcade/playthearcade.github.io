#include "sproutgame.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define T SR_T
#define R SR_R
#define LH SR_LH
#define WHITE 0xffffffffu
#define GOLD 0xffd23fffu
#define FIRE 0xff7a1effu

SrLevel SL;
SrHero SP_[4];
int sr_n = 1;
SrGame SG_;
double sr_cam;
int sr_w = 320, sr_state, sr_boss_hp = 12;
double (*sr_random)(void);
void (*sr_sfx)(const char *);
void (*sr_burst)(double, double, int, const unsigned *, int, double, double, int);
void (*sr_bits)(int, double, double);
void (*sr_song)(int);
void (*sr_net)(const char *, int, int, int);
#define L SL
static SrHero *me = SP_;                       // the one it's about
#define P (*me)
#define G SG_
#define B (&sr_world[SL.wi])
#define COOP (G.mode == SR_COOP)
static SrKeys inp;
static double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int fl(double v) { return (int)floor(v); }

// ---------- the same dice as the website's ----------
static uint32_t seed_;
static double rng(void) { seed_ += 0x6D2B79F5u; uint32_t t = (seed_ ^ seed_ >> 15) * (1 | seed_); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0; }
static int ri(int n) { return (int)floor(rng() * n); }

// ---------- the levels ----------
static u8_ cols[512][R];
static int ncols, x, gy, wi_, li_;
static double diff;
static int last_pow, pows;
static void set(int cx, int y, int t) { if (cx < 0 || y < 0 || y >= R || cx >= 512) return; while (ncols <= cx) memset(cols[ncols++], 0, R); cols[cx][y] = t; }
static struct { short x, y; u8_ c; } cont[400];
static int ncont;
static void content(int cx, int y, int c) { if (ncont < 400) { cont[ncont].x = cx; cont[ncont].y = y; cont[ncont++].c = c; } }
static void col(int cx, int top, int tt) { for (int y = top > 0 ? top : 0; y < R; y++) set(cx, y, y == top && tt ? tt : 1); }
static void pit(int cx) { set(cx, R - 1, 0); if (sr_world[wi_].lava) { set(cx, 12, 8); set(cx, 13, 8); } }
static void spawn(int type, int tx, int ty) { if (L.nspawn < 440) { L.spawn[L.nspawn].type = type; L.spawn[L.nspawn].tx = tx; L.spawn[L.nspawn++].ty = ty; } }
static void en(int type, int tx, int ty) { if (tx >= 18) spawn(type, tx, ty); }
static int pick(void) { const SrWorld *w = &sr_world[wi_]; int n = 2 + li_ + wi_; return w->pool[ri(w->npool < n ? w->npool : n)]; }
static void plat_h(double x0, double x1, double y) { if (L.nplat < 404) L.plat[L.nplat++] = (SrPlat){.x = x0, .y = y, .a = x0, .b = x1, .dir = 1}; }
static void plat_v(double px, double y0, double y1) { if (L.nplat < 404) L.plat[L.nplat++] = (SrPlat){.v = true, .x = px, .y = y0, .a = y0, .b = y1, .dir = -1, .wait = 40}; }
static void flat(int n, bool ice, bool nodeco) {
  for (int i = 0; i < n; i++) { col(x + i, gy, ice ? 10 : 0); if (!nodeco && rng() < .3) { int k = ri(1000); if (L.ndeco < 440) { L.deco[L.ndeco].x = x + i; L.deco[L.ndeco].y = gy; L.deco[L.ndeco++].k = k; } } }
  x += n;
}
static int cn(void) {
  if (x - last_pow > 38 || (!pows && x > 16)) { last_pow = x; pows++; return IN_POW; }
  double r = rng();
  if (r < .05) return IN_LIFE;
  if (r < .12) { last_pow = x; return IN_POW; }
  return IN_COIN;
}
static int max_(int a, int b) { return a > b ? a : b; }
static void segment(int k) {
  const SrWorld *w = &sr_world[wi_];
  const int sx = x;
  int n, t;
  switch (k) {
  case SEG_FLAT: {
    n = 4 + ri(5);
    const bool ice = w->ice && rng() < .45;
    flat(n, ice, false);
    if (rng() < .45 + diff * .35) { int e = pick(), a = ri(n - 1); en(e, sx + 1 + a, gy - 1); }
    if (rng() < .3) for (int i = 1; i < (n < 5 ? n : 5); i++) set(sx + i, gy - 3, 11);
    break; }
  case SEG_GAP:
    n = 2 + ri(diff > .45 ? 4 : 3); if (n > 5) n = 5;
    for (int i = 0; i < n; i++) pit(x + i);
    if (w->lava && n >= 3) spawn(EN_EMBER, x + (n >> 1), 12);
    if (n >= 3 && rng() < .55) for (int i = 0; i < n; i++) set(x + i, gy - 3 - (int)floor(sin((i + .5) / n * M_PI) * 2 + .5), 11);
    x += n;
    if (n < 5 && rng() < .35) gy = clampi(gy - 1, 8, 12); else if (rng() < .3) gy = clampi(gy + 1, 8, 12);
    flat(2, false, false);
    break;
  case SEG_STEP: { const int s = rng() < .5 ? -1 : 1; gy = clampi(gy + s * (1 + ri(2)), 8, 12); flat(3 + ri(3), false, false); break; }
  case SEG_BLOCKS: {
    n = 7 + ri(5); flat(n, false, false);
    const int by = gy - 4, bl = 3 + ri(3), bx = sx + 1 + ri(max_(1, n - bl - 1));
    for (int i = 0; i < bl; i++) { const bool q = rng() < .45; set(bx + i, by, q ? 3 : 2); if (q) content(bx + i, by, cn()); else if (rng() < .1) content(bx + i, by, IN_MULTI); }
    if (rng() < .4 && by - 4 >= 1) { const int ux = bx + ri(bl); set(ux, by - 4, 3); content(ux, by - 4, cn()); }
    if (rng() < .6) { int e = pick(), a = ri(n); en(e, sx + a, gy - 1); }
    break; }
  case SEG_STAIRS: {
    const int h = 3 + ri(diff > .4 ? 2 : 1);
    for (int i = 0; i < h; i++) { col(x + i, gy, 0); for (int j = 1; j <= i + 1; j++) set(x + i, gy - j, 5); }
    x += h;
    if (rng() < .55) { const int g = 2 + ri(2); for (int i = 0; i < g; i++) pit(x + i); x += g; } else { col(x, gy, 0); for (int j = 1; j <= h; j++) set(x, gy - j, 5); x++; }
    for (int i = 0; i < h; i++) { col(x + i, gy, 0); for (int j = 1; j <= h - i; j++) set(x + i, gy - j, 5); }
    x += h; flat(2, false, false);
    break; }
  case SEG_PILLARS: {
    const int c = 2 + ri(2); int top = gy;
    for (int j = 0; j < c; j++) { const int g = 2 + ri(2); for (int i = 0; i < g; i++) pit(x + i); x += g; top = clampi(top + ri(3) - 1, 8, 12); const int pw = 2 + ri(2); for (int i = 0; i < pw; i++) col(x + i, top, 0); if (rng() < .35) set(x, top - 2, 11); x += pw; }
    for (int i = 0; i < 2; i++) pit(x + i);
    x += 2; gy = top; flat(2, false, false);
    break; }
  case SEG_PLATS:
    n = 7 + ri(4); for (int i = 0; i < n; i++) pit(x + i);
    if ((wi_ == 0 && li_ < 2) || rng() < .35) { const int h1 = gy - 2 - ri(2); for (int i = 0; i < 3; i++) set(sx + n / 2 - 1 + i, h1, 6); for (int i = 0; i < n; i += 2) if (rng() < .5) set(sx + i, h1 - 2, 11); }
    else plat_h(sx * T, (sx + n - 3) * T, gy * T);
    x += n; flat(2, false, false);
    break;
  case SEG_LIFT: for (int i = 0; i < 3; i++) pit(x + i); plat_v(sx * T, gy * T, (gy - 5) * T); x += 3; gy = max_(7, gy - 4); flat(3, false, false); break;
  case SEG_COINS: n = 6 + ri(4); flat(n, false, false); for (int i = 1; i < n - 1; i++) set(sx + i, gy - 2 - i % 2, 11); break;
  case SEG_SPIKES: {
    n = 8 + ri(3); flat(n, false, true);
    const int sp = 2 + ri(2), s0 = sx + 2 + ri(max_(1, n - sp - 3));
    for (int i = 0; i < sp; i++) set(s0 + i, gy - 1, 7);
    for (int i = 0; i < sp; i++) set(s0 + i, gy - 4, 11);
    break; }
  case SEG_SPRING: flat(3, false, false); set(sx + 1, gy - 1, 9); t = max_(1, gy - 6); for (int i = 0; i < 3; i++) { col(x + i, t, 0); set(x + i, t - 2, 11); } x += 3; flat(2, false, false); break;
  case SEG_ICICLES: {
    n = 8 + ri(3); flat(n, false, false);
    const int by = gy - 5;
    for (int i = 1; i < n - 1; i++) { set(sx + i, by, 5); if (rng() < .4) set(sx + i, by - 1, 11); }
    for (int i = 2; i < n - 2; i += 2 + ri(2)) spawn(EN_ICICLE, sx + i, by + 1);
    break; }
  case SEG_TURRET: { n = 6 + ri(3); flat(n, false, false); const int tx = sx + 2 + ri(n - 4); set(tx, gy - 1, 5); en(EN_SHOOTER, tx, gy - 2); break; }
  }
}
static int pick_seg(int last) {
  const SrWorld *w = &sr_world[wi_];
  double tot = 0;
  for (int i = 0; i < w->nsegs; i++) if (w->segs[i].k != last) tot += w->segs[i].w;
  double r = rng() * tot;
  for (int i = 0; i < w->nsegs; i++) if (w->segs[i].k != last) { r -= w->segs[i].w; if (r <= 0) return w->segs[i].k; }
  return SEG_FLAT;
}
void sr_gen(int wi, int li) {
  memset(&L, 0, sizeof L);
  L.wi = wi_ = wi; L.li = li_ = li; L.arena = -1; L.start[0] = -1;
  seed_ = 4242 + wi * 977 + li * 131;
  const bool boss = li == 3;
  const int w8 = wi < 8 ? wi : 8, len = boss ? 120 + w8 * 10 : 170 + w8 * 12 + li * 10;
  diff = fmin(1, (wi * 4 + li) / 17.0);
  ncols = ncont = pows = 0; x = 0; gy = 12; last_pow = -99;
  bool cp = false;
  int last = -1;
  flat(14, false, false);
  while (x < len) {
    if (!cp && x > len * .45) { cp = true; flat(1, false, false); spawn(EN_CP, x, gy - 1); flat(4, false, false); last = SEG_FLAT; continue; }
    const int k = pick_seg(last);
    last = k; segment(k);
  }
  if (!boss) {
    flat(5, false, false);
    for (int i = 0; i < 4; i++) { col(x + i, gy, 0); for (int k = 1; k <= i + 1; k++) set(x + i, gy - k, 5); }
    x += 4; L.has_goal = true; L.gx = x + 9; L.gy = gy - 1; flat(16, false, false);
  } else {
    flat(6, false, false); gy = 12;
    const int ax = x;
    flat(18, false, true);
    for (int i = 0; i < 3; i++) { set(ax + 3 + i, 8, 6); set(ax + 12 + i, 8, 6); }
    for (int i = 0; i < 6; i++) for (int y = 0; y < R; y++) set(x + i, y, 5);
    x += 6; L.arena = ax;
  }
  L.w = ncols < SR_MAXW ? ncols : SR_MAXW;
  for (int cx = 0; cx < L.w; cx++) for (int y = 0; y < R; y++) L.map[y * L.w + cx] = cols[cx][y];
  for (int i = 0; i < ncont; i++) L.in[cont[i].y * L.w + cont[i].x] = cont[i].c;
}
void sr_course(const SrCourse *c) {
  memset(&L, 0, sizeof L);
  const int w = c->w;
  L.wi = c->t; L.w = w; L.custom = true; L.arena = -1; L.start[0] = c->s[0]; L.start[1] = c->s[1];
  for (int i = 0; i < w * R; i++) { const int e = c->map[i]; L.map[i] = e == 12 || e == 13 ? 3 : e == 14 ? 2 : e; L.in[i] = e == 3 ? IN_COIN : e == 12 ? IN_POW : e == 13 ? IN_LIFE : e == 14 ? IN_MULTI : 0; }
  for (int i = 0; i < c->n; i++) {
    const int k = c->e[i].kind, ex = c->e[i].x, ey = c->e[i].y;
    if (k == EN_PLATH) { int b = ex + 5 < w - 3 ? ex + 5 : w - 3; if (b < ex + 1) b = ex + 1; plat_h(ex * T, b * T, ey * T); } else if (k == EN_PLATV) plat_v(ex * T, ey * T, max_(0, ey - 5) * T); else spawn(k, ex, ey);
  }
  seed_ = w * 7 + c->t * 13;
  for (int cx = 0; cx < w; cx++) for (int y = 1; y < R; y++) {
    const int t = L.map[y * w + cx];
    if (!t) continue;
    if ((t == 1 || t == 10) && !L.map[(y - 1) * w + cx] && rng() < .22) { const int k = (int)(rng() * 1000); if (L.ndeco < 440) { L.deco[L.ndeco].x = cx; L.deco[L.ndeco].y = y; L.deco[L.ndeco++].k = k; } }
    break;
  }
  L.has_goal = true; L.gx = c->g[0]; L.gy = c->g[1];
}

// ---------- the ground ----------
bool sr_solid(int t) { return t < 16 && (0x6be >> t & 1); }        // 1 2 3 4 5 7 9 10
int sr_at(int tx, int ty) { return ty < 0 || ty >= R ? 0 : tx < 0 || tx >= L.w ? 5 : L.map[ty * L.w + tx]; }
static void put(int tx, int ty, int t) { if (tx >= 0 && tx < L.w && ty >= 0 && ty < R) L.map[ty * L.w + tx] = t; }
static int move_x(double *ex, double ey, double w, double h, double dx) {
  if (dx == 0) return 0;
  *ex += dx;
  const int t0 = fl(ey / T), t1 = fl((ey + h - .01) / T), tx = dx > 0 ? fl((*ex + w - .01) / T) : fl(*ex / T);
  for (int ty = t0; ty <= t1; ty++) { const int t = sr_at(tx, ty); if (sr_solid(t)) { *ex = dx > 0 ? tx * T - w : (tx + 1) * T; return t; } }
  return 0;
}
typedef struct { int d, t, tx, ty; } Hit;
static Hit move_y(double ex, double *ey, double w, double h, double dy) {
  Hit o = {0, 0, 0, 0};
  if (dy == 0) return o;
  const double pb = *ey + h;
  *ey += dy;
  const int l = fl(ex / T), r = fl((ex + w - .01) / T);
  if (dy > 0) {
    const int ty = fl((*ey + h - .01) / T);
    for (int tx = l; tx <= r; tx++) { const int t = sr_at(tx, ty); if (sr_solid(t) || (t == 6 && pb <= ty * T + .5)) { *ey = ty * T - h; return (Hit){1, t, tx, ty}; } }
  } else {
    const int ty = fl(*ey / T);
    const double cx = ex + w / 2;
    double bd = 99;
    for (int tx = l; tx <= r; tx++) { const int t = sr_at(tx, ty); if (sr_solid(t)) { const double d = fabs(tx * T + 8 - cx); if (d < bd) { bd = d; o = (Hit){-1, t, tx, ty}; } } }
    if (o.d) *ey = (ty + 1) * T;
  }
  return o;
}
static bool ov(double ax, double ay, double aw, double ah, double bx, double by, double bw, double bh) { return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by; }
#define OVP(ex, ey, ew, eh) ov(P.x, P.y, P.w, P.h, ex, ey, ew, eh)

// ---------- who's in it ----------
static const struct { double w, h, sp; bool smart; } EDEF[8] = {{12, 11, .45, false}, {14, 10, .55, true}, {12, 11, .35, true}, {12, 8, 0, false}, {12, 10, 0, false}, {12, 14, 0, false}, {10, 10, 0, false}, {8, 14, 0, false}};
static SrEnt *make(int type, int tx, int ty) {
  static SrEnt spare;
  SrEnt *e = L.nen < 460 ? &L.en[L.nen++] : &spare;
  memset(e, 0, sizeof *e);
  e->type = type; e->w = EDEF[type].w; e->h = EDEF[type].h; e->sp = EDEF[type].sp; e->smart = EDEF[type].smart; e->id = -1;
  e->x = tx * T + (T - e->w) / 2; e->y = (ty + 1) * T - e->h; e->dir = -1;
  if (type == EN_BAT) e->y = e->y0 = (ty - 3) * T;
  if (type == EN_EMBER) { e->y0 = ty * T + 2; e->y = e->y0 + 30; e->wait = 40 + (int)(sr_random() * 90); e->hidden = true; }
  if (type == EN_ICICLE) { e->y = ty * T; e->x = tx * T + 4; }
  if (type == EN_HOPPER) e->wait = 60;
  return e;
}
static void build(void) {
  for (int i = 0; i < L.nspawn; i++) {
    const SrSpawn *s = &L.spawn[i];
    if (s->type == EN_CP) { L.has_cp = true; L.cp_on = false; L.cpx = s->tx * T + 2; L.cpy = (s->ty + 1) * T - 32; continue; }
    if (L.custom) { SrEnt *e = make(s->type, s->tx, s->ty); if (s->type == EN_BAT) e->y = e->y0 = s->ty * T + 4; continue; }
    if (s->type == EN_EMBER || s->type == EN_ICICLE || s->type == EN_BAT) { make(s->type, s->tx, s->ty); continue; }
    const int a = sr_at(s->tx, s->ty), b = sr_at(s->tx, s->ty + 1);
    if (a == 0 && (b == 1 || b == 5 || b == 10)) make(s->type, s->tx, s->ty);
  }
  for (int i = 0; i < L.nen; i++) L.en[i].id = i;
  if (L.has_goal) { L.gx = L.gx * T; L.gy = (L.gy + 1) * T - 28; }
  int n = 0;
  for (int i = 0; i < L.ndeco; i++) { const int a = sr_at(L.deco[i].x, L.deco[i].y), b = sr_at(L.deco[i].x, L.deco[i].y - 1); if ((a == 1 || a == 10) && b == 0) L.deco[n++] = L.deco[i]; }
  L.ndeco = n;
}
static void pop(double px, double py, const char *s, int t) { if (L.npop < 40) { SrPop *p = &L.pop[L.npop++]; p->x = px; p->y = py; p->t = t; snprintf(p->s, sizeof p->s, "%s", s); } }
static void add_score(int n, double px, double py) { char b[12]; G.score += n; snprintf(b, sizeof b, "%d", n); pop(px, py, b, 40); }
static void add_gem(double px, double py) { G.gems++; G.score += 50; sr_sfx("coin"); if (G.gems >= 100) { G.gems -= 100; G.lives++; sr_sfx("life"); pop(px, py - 8, "1UP", 50); } }
static void set_power(int p, bool anim) { const double oh = P.h; const int from = P.power ? 1 : 0; P.power = p; P.h = p ? 22 : 14; P.y += oh - P.h; if (anim) { P.grow_t = 36; P.grow_from = from; } }
void sr_begin(bool from_cp) {
  build();
  if (!from_cp) G.has_cp = false;
  memset(SP_, 0, sizeof SP_);
  for (int i = sr_n; i--;) {
    me = &SP_[i];
    P.w = 12; P.h = 14; P.face = 1; P.plat = -1;
    set_power(i ? G.more[i - 1] : G.power, false);
    if (G.has_cp && L.has_cp) { L.cp_on = true; P.x = G.cp; P.y = L.cpy + 32 - P.h; }
    else if (L.start[0] >= 0) { P.x = L.start[0] * T + 2; P.y = (L.start[1] + 1) * T - P.h; }
    else { P.x = 3 * T; const int tx = fl((P.x + 6) / T); int ty = R - 1; while (ty > 0 && sr_solid(sr_at(tx, ty - 1))) ty--; P.y = ty * T - P.h; }
  }
  sr_cam = clampd(P.x - sr_w * .3, 0, max_(0, L.w * T - sr_w));
  G.time = 300; L.end_t = L.done_t = -1;
  sr_state = SR_PLAYING;
}
static void die(bool pit_);
static void hurt(void) { if (P.inv > 0 || P.dead || sr_state != SR_PLAYING) return; if (P.power > 0) { set_power(P.power - 1, true); P.inv = 120; sr_sfx("hurt"); } else die(false); }
static void die(bool pit_) { if (P.dead || P.at_goal) return; P.dead = true; P.dead_t = 0; P.vy = pit_ ? 0 : -5.5; P.pit = pit_; P.power = 0; if (me == SP_) G.power = 0; else G.more[me - SP_ - 1] = 0; if (!COOP && sr_n < 2) sr_song(0); sr_sfx("die"); }

// ---------- blocks and what's in them ----------
static void pop_gem(int tx, int ty, bool mine) { sr_bits(1, tx * T + 4, ty * T - 12); if (!mine) return; add_gem(tx * T + 8, ty * T); pop(tx * T + 8, ty * T - 16, "50", 30); }
static void item(int type, int tx, int ty) { if (L.nitem < 40) L.item[L.nitem++] = (SrItem){.type = type, .x = tx * T + 2, .y = ty * T + 2, .emerge = 28, .tx = tx, .ty = ty}; }
static void bump_add(int tx, int ty, int t, bool spring) { if (L.nbump < 40) L.bump[L.nbump++] = (SrBump){tx, ty, t, spring}; }
void sr_kill(SrEnt *e, int dir) {
  if (e->dead) return;
  if (COOP && e->id >= 0 && e->type != EN_BOSS) sr_net("k", e->id, 0, 0);
  e->dead = true; e->vy = -3.5; e->vx = (dir ? dir : 1) * 1.2; sr_sfx("kick"); add_score(200, e->x + e->w / 2, e->y);
}
static void bump_kill(int tx, int ty, bool mine) {
  for (int i = 0; i < L.nen; i++) { SrEnt *e = &L.en[i]; if (!e->active || e->dead || e->type == EN_BOSS || e->type == EN_EMBER || e->type == EN_ICICLE) continue; if (fabs(e->y + e->h - ty * T) < 3 && e->x + e->w > tx * T && e->x < tx * T + T) sr_kill(e, P.face); }
  if (sr_at(tx, ty - 1) == 11) { put(tx, ty - 1, 0); pop_gem(tx, ty - 1, mine); }
  for (int i = 0; i < L.nitem; i++) { SrItem *t = &L.item[i]; if (fabs(t->y + 12 - ty * T) < 3 && t->x + 12 > tx * T && t->x < tx * T + T) { t->vy = -4; t->vx = (t->vx != 0 ? fabs(t->vx) : 1) * (t->x + 6 < tx * T + 8 ? -1 : 1); } }
}
void sr_bump(int tx, int ty, int pw, bool mine) {
  if (tx < 0 || tx >= L.w || ty < 0 || ty >= R) { sr_sfx("bump"); return; }
  const int i = ty * L.w + tx, t = L.map[i];
  if (mine && COOP && (t == 2 || t == 3)) sr_net("bk", tx, ty, pw);
  if (t == 3 || (t == 2 && L.in[i])) {
    const int c = L.in[i] ? L.in[i] : IN_COIN;
    if (c == IN_MULTI) { L.multi[i]++; pop_gem(tx, ty, mine); if (L.multi[i] >= 6) { L.map[i] = 4; L.in[i] = 0; } }
    else { L.map[i] = 4; L.in[i] = 0; if (c == IN_COIN) pop_gem(tx, ty, mine); else { item(c == IN_LIFE ? IT_LIFE : pw == 0 ? IT_BERRY : IT_FRUIT, tx, ty); sr_sfx("sprout"); } }
    bump_add(tx, ty, 8, false); bump_kill(tx, ty, mine);
  } else if (t == 2) {
    if (pw > 0) { L.map[i] = 0; sr_sfx("brk"); if (mine) G.score += 50; sr_bits(0, tx * T, ty * T); } else { bump_add(tx, ty, 8, false); sr_sfx("bump"); }
    bump_kill(tx, ty, mine);
  } else sr_sfx("bump");
}
static void stomp(SrEnt *e) {
  static const int pts[8] = {100, 200, 400, 800, 1000, 2000, 4000, 8000};
  P.chain++;
  if (P.chain > 8) { G.lives++; sr_sfx("life"); pop(e->x + 6, e->y, "1UP", 50); } else add_score(pts[P.chain - 1 < 7 ? P.chain - 1 : 7], e->x + e->w / 2, e->y);
  sr_sfx("stomp");
  if (e->type == EN_BEETLE) { if (COOP) sr_net("sh", e->id, 0, 0); e->type = EN_SHELL; e->h = 10; e->kick = 0; e->wake = 420; return; }
  if (COOP && e->type != EN_SHELL) sr_net("k", e->id, 0, 0);
  if (e->type == EN_SHELL) { if (e->kick) { e->kick = 0; e->wake = 420; } else { e->kick = P.x + P.w / 2 < e->x + e->w / 2 ? 1 : -1; e->grace = 10; } return; }
  if (e->type == EN_BLOB) { e->squash = 30; return; }
  e->remove = true;
  const unsigned c[2] = {WHITE, B->ecol[e->type]};
  sr_burst(e->x + e->w / 2, e->y + e->h / 2, 10, c, 2, 1.8, .05, 18);
}

// ---------- the boss ----------
static void shot_at(double sx, double sy, double vx, double vy, double g, double r) { if (L.nshot < 96) L.shot[L.nshot++] = (SrShot){.x = sx - r, .y = sy - r, .w = r * 2, .h = r * 2, .vx = vx, .vy = vy, .g = g}; }
void sr_boss_die(SrEnt *e) {
  e->dead = true; e->vy = -5; e->vx = e->dir * -.6; add_score(5000, e->x + 14, e->y); sr_song(0); sr_sfx("bossDie"); L.shake = 30; L.nshot = 0;
  for (int i = 0; i < L.nen; i++) if (&L.en[i] != e && !L.en[i].dead) sr_kill(&L.en[i], 1);
}
static void boss(SrEnt *e) {
  const int wi = L.wi;
  e->t++; e->st_t++;
  if (e->inv > 0) e->inv--;
  if (e->dead) {
    static const unsigned c[3] = {GOLD, FIRE, WHITE};
    e->vy += .25; e->y += e->vy; e->x += e->vx;
    if (e->t % 6 == 0) sr_burst(e->x + 14, e->y + 14, 6, c, 3, 2.5, .05, 20);
    if (e->y > LH + 60 && !L.has_goal) { L.has_goal = L.goal_fall = true; L.gx = (L.arena + 8) * T; L.gy = -40; L.gvy = 0; e->remove = true; }
    return;
  }
  e->vy = fmin(e->vy + .35, 7);
  const double px = P.x + P.w / 2, ex = e->x + e->w / 2, rage = (12 - e->hp) / 12.0, sp = .6 + (wi < 6 ? wi : 6) * .12 + rage * .5;
  const int face = px < ex ? -1 : 1;
  if (e->st == BO_INTRO) { e->vx = 0; if (e->st_t > 70) { e->st = BO_WALK; e->st_t = 0; } }
  else if (e->st == BO_WALK) {
    e->dir = face; e->vx = sp * e->dir;
    if (e->st_t > 70 + e->t * 13 % 60) {
      const double r = e->t * 7919 % 100 / 100.0;
      e->st_t = 0;
      if (r < .45) { e->st = BO_JUMP; e->vy = -6.2 - rage * 1.2; e->vx = face * (1.4 + rage); e->ground = false; } else if (r < .8) e->st = BO_SHOOT;
    }
  } else if (e->st == BO_JUMP) {
    if (e->ground && e->st_t > 5) {
      const unsigned c[2] = {WHITE, B->dirt[1]};
      e->st = BO_WALK; e->st_t = 0; e->vx = 0; L.shake = 14; sr_sfx("thud"); sr_burst(ex, e->y + e->h, 12, c, 2, 2, .1, 20);
      if (wi == 2 || wi == 4) for (int i = 0; i < 2 + (rage > .5 ? 1 : 0); i++) shot_at(sr_cam + 30 + sr_random() * (sr_w - 60), -10, 0, 1, .12, 4);
      int blobs = 0;
      for (int i = 0; i < L.nen; i++) blobs += L.en[i].type == EN_BLOB && !L.en[i].dead;
      if (wi == 0 && blobs < 2) { SrEnt *b = make(EN_BLOB, fl(ex / T), 11); b->active = true; b->dir = face; b->y = e->y; }
    }
  } else {
    e->vx = 0;
    if (e->st_t == 30) {
      sr_sfx("shot");
      const int n = wi == 3 || wi == 4 ? 5 : 3;
      for (int i = 0; i < n; i++) if (wi == 3) shot_at(ex, e->y + 4, face * (.4 + i * .35), -2.2 - i * .2, .05, 4); else shot_at(ex, e->y + 8, face * (1 + i * .75), -3.6 - i * .35, .16, 4);
    }
    if (e->st_t > 56) { e->st = BO_WALK; e->st_t = 0; }
  }
  if (move_x(&e->x, e->y, e->w, e->h, e->vx)) e->vx = -e->vx * .3;
  const Hit r = move_y(e->x, &e->y, e->w, e->h, e->vy);
  if (r.d) { if (r.d == 1) e->ground = true; e->vy = 0; }
}

// ---------- the hero ----------
static double sign(double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
void sr_set_power(int i, int p, bool anim) { me = &SP_[i]; set_power(p, anim); me = SP_; }
void sr_bubble(int i, double bx, double by) { me = &SP_[i]; P.dead = P.gone = P.pit = false; P.dead_t = 0; set_power(0, false); P.x = bx; P.y = fmin(by - 26, LH - 60); P.vx = 0; P.vy = -2; P.inv = 150; P.bubble = true; P.ground = false; P.plat = -1; me = SP_; }
// together on one Wii: somebody who's still up and not at the crystal yet, the furthest along
static SrHero *leader(void) { SrHero *h = NULL; for (int i = 0; i < sr_n; i++) if (!SP_[i].dead && !SP_[i].at_goal && (!h || SP_[i].x > h->x)) h = &SP_[i]; return h; }
static SrHero *near(const SrEnt *e) { SrHero *h = SP_; double d = 1e9; if (sr_n > 1) for (int i = 0; i < sr_n; i++) if (!SP_[i].dead && !SP_[i].at_goal && fabs(SP_[i].x - e->x) < d) { d = fabs(SP_[i].x - e->x); h = &SP_[i]; } return h; }
static void hero(void) {
  if (P.at_goal) return;
  if (P.dead) {
    P.dead_t++;
    if (!P.pit && P.dead_t > 30) { P.vy += .3; P.y += P.vy; }
    if (COOP) return;                                            // the scene brings them back
    if (sr_n > 1) {
      SrHero *h = leader();
      if (h) { if (P.dead_t > 80) { const double bx = h->x, by = h->y; SrHero *m = me; sr_bubble(m - SP_, bx, by); me = m; } return; }
      for (int i = 0; i < sr_n; i++) if (!SP_[i].dead) return;   // the rest are at the crystal
    }
    if (P.dead_t > (G.mode == SR_STORY ? 150 : 70) && !P.gone) { P.gone = true; sr_state = SR_DIED; }
    return;
  }
  const bool slip = P.ground && P.gtile == 10, run = inp.run;
  const double max = run ? 2.8 : 1.6, acc = P.ground ? (slip ? .05 : .13) : .09, dec = P.ground ? (slip ? .018 : .16) : .05;
  if (inp.l && !inp.r) { if (P.vx > 0) P.vx -= dec * 1.5; if (P.vx > -max) P.vx = fmax(-max, P.vx - acc); P.face = -1; }
  else if (inp.r && !inp.l) { if (P.vx < 0) P.vx += dec * 1.5; if (P.vx < max) P.vx = fmin(max, P.vx + acc); P.face = 1; }
  else P.vx = P.vx > 0 ? fmax(0, P.vx - dec) : fmin(0, P.vx + dec);
  if (fabs(P.vx) > max) P.vx = sign(P.vx) * fmax(max, fabs(P.vx) - .08);
  if (inp.p_jump) P.jbuf = 7; else if (P.jbuf > 0) P.jbuf--;
  if (P.ground) P.coyote = 6; else if (P.coyote > 0) P.coyote--;
  if (P.jbuf > 0 && P.coyote > 0) { P.vy = -(4.95 + fabs(P.vx) * .2); P.jbuf = 0; P.coyote = 0; P.ground = false; P.plat = -1; P.spring = false; sr_sfx("jump"); }
  if (inp.p_run && P.power == 2 && L.nfire < 2) { L.fire[L.nfire++] = (SrShot){.x = P.x + (P.face > 0 ? P.w : -8), .y = P.y + 6, .w = 8, .h = 8, .vx = P.face * 3.8, .vy = 1.5}; sr_sfx("fire"); P.throw_t = 8; }
  if (P.throw_t > 0) P.throw_t--;
  const double gm = B->grav, g = (P.vy < 0 ? (inp.jump || P.spring ? .2 : .55) : .4) * gm;
  P.vy = fmin(P.vy + g, 6.2 * (gm < 1 ? .8 : 1));
  if (P.vy >= 0) P.spring = false;
  if (P.plat >= 0) { move_x(&P.x, P.y, P.w, P.h, L.plat[P.plat].dx); P.y += L.plat[P.plat].dy; }
  const int hx = move_x(&P.x, P.y, P.w, P.h, P.vx);
  if (hx == 7) hurt();
  if (hx) P.vx = 0;
  const double pb = P.y + P.h;
  P.ground = false; P.plat = -1;
  const Hit ry = move_y(P.x, &P.y, P.w, P.h, P.vy);
  if (ry.d == 1) {
    P.vy = 0; P.ground = true; P.gtile = ry.t; P.chain = 0;
    if (ry.t == 7) hurt();
    if (ry.t == 9) { P.vy = -6.9; P.spring = true; P.ground = false; sr_sfx("spring"); bump_add(ry.tx, ry.ty, 10, true); }
  } else if (ry.d) { P.vy = 1; sr_bump(ry.tx, ry.ty, P.power, true); }
  if (P.vy >= 0) for (int i = 0; i < L.nplat; i++) {
    const SrPlat *p = &L.plat[i];
    if (P.x + P.w > p->x + 1 && P.x < p->x + 48 - 1 && pb <= p->y + 1 - fmin(0, p->dy) + .5 && P.y + P.h >= p->y) { P.y = p->y - P.h; P.vy = 0; P.ground = true; P.plat = i; P.gtile = 6; P.chain = 0; }
  }
  const int l = fl(P.x / T), r = fl((P.x + P.w - .01) / T), t0 = fl(P.y / T), t1 = fl((P.y + P.h - .01) / T);
  for (int ty = t0; ty <= t1; ty++) for (int tx = l; tx <= r; tx++) {
    const int t = sr_at(tx, ty);
    if (t == 11) { static const unsigned c[2] = {0xe6fdffffu, 0x4ad8ffffu}; put(tx, ty, 0); if (COOP) sr_net("gm", tx, ty, 0); add_gem(tx * T + 8, ty * T); sr_burst(tx * T + 8, ty * T + 8, 5, c, 2, 1.2, .02, 14); }
    else if (t == 8 && P.y + P.h > ty * T + 6) die(false);
  }
  if (P.y > LH + 8) die(true);
  if (P.x < 0) P.x = 0;
  if (P.ground) P.anim += fabs(P.vx) * .11;
  if (P.inv > 0) P.inv--;
  if (P.ground && fabs(P.vx) > 2.4 && L.t % 5 == 0) sr_bits(2, P.x + 6, P.y + P.h - 1);
}

// ---------- the others ----------
static void enemy(SrEnt *e) {
  Hit r;
  e->t++;
  if (e->dead && e->type != EN_BOSS) { e->vy += .3; e->y += e->vy; e->x += e->vx; if (e->y > LH + 64) e->remove = true; return; }
  if (e->squash) { if (--e->squash <= 0) e->remove = true; return; }
  switch (e->type) {
  case EN_BLOB: case EN_BEETLE: case EN_SPIKY:
    e->vy = fmin(e->vy + .3, 5);
    if (e->smart && e->ground) { const double ax = e->dir > 0 ? e->x + e->w + 1 : e->x - 1; if (!sr_solid(sr_at(fl(ax / T), fl((e->y + e->h + 2) / T)))) e->dir *= -1; }
    if (move_x(&e->x, e->y, e->w, e->h, e->sp * e->dir)) e->dir *= -1;
    r = move_y(e->x, &e->y, e->w, e->h, e->vy); e->ground = r.d == 1; if (r.d) e->vy = 0;
    break;
  case EN_SHELL:
    e->vy = fmin(e->vy + .3, 5); if (e->grace > 0) e->grace--;
    if (e->kick) {
      if (move_x(&e->x, e->y, e->w, e->h, 4 * e->kick)) { e->kick *= -1; sr_sfx("bump"); }
      for (int i = 0; i < L.nen; i++) { SrEnt *o = &L.en[i]; if (o != e && o->active && !o->dead && o->type != EN_BOSS && o->type != EN_EMBER && o->type != EN_ICICLE && ov(e->x, e->y, e->w, e->h, o->x, o->y, o->w, o->h)) { sr_kill(o, e->kick); P.chain++; } }
    } else if (--e->wake <= 0) { e->type = EN_BEETLE; e->dir = -1; }
    r = move_y(e->x, &e->y, e->w, e->h, e->vy); if (r.d) e->vy = 0;
    break;
  case EN_BAT: {
    const double dx = P.x - e->x;
    if (fabs(dx) < 130) { e->x += sign(dx) * .65; e->dir = dx > 0 ? 1 : -1; e->y0 += sign(P.y - e->y0) * .15; } else e->x += e->dir * .3;
    e->y = e->y0 + sin(e->t * .06) * 12;
    break; }
  case EN_HOPPER:
    e->vy = fmin(e->vy + .25, 5);
    if (e->ground) { e->vx = 0; if (--e->wait <= 0) { e->dir = P.x < e->x ? -1 : 1; e->vx = e->dir * 1.1; e->vy = -4.6; e->wait = 70 + e->t % 40; } }
    if (move_x(&e->x, e->y, e->w, e->h, e->vx)) { e->vx = -e->vx; e->dir *= -1; }
    r = move_y(e->x, &e->y, e->w, e->h, e->vy); e->ground = r.d == 1; if (r.d) e->vy = 0;
    break;
  case EN_SHOOTER:
    e->dir = P.x < e->x ? -1 : 1;
    if (e->t % 140 == 70 && fabs(P.x - e->x) < 230) { e->mouth = 20; if (L.nshot < 96) L.shot[L.nshot++] = (SrShot){.x = e->x + (e->dir > 0 ? e->w : -6), .y = e->y + 4, .w = 6, .h = 6, .vx = e->dir * 1.7, .vy = -2.4, .g = .08, .seed = true}; sr_sfx("shot"); }
    if (e->mouth > 0) e->mouth--;
    break;
  case EN_EMBER:
    if (e->hidden) { if (--e->wait <= 0) { static const unsigned c[2] = {GOLD, FIRE}; e->hidden = false; e->y = e->y0; e->vy = -6.6; sr_burst(e->x + 5, e->y0 + 4, 6, c, 2, 1.5, .1, 16); } }
    else { e->y += e->vy; e->vy += .17; if (e->y > e->y0 + 4 && e->vy > 0) { e->hidden = true; e->wait = 80 + e->t * 31 % 80; } }
    break;
  case EN_ICICLE:
    if (!e->fall) { if (fabs(P.x + 6 - e->x - 4) < 30 && P.y > e->y) { e->shake++; if (e->shake == 1) sr_sfx("crack"); if (e->shake > 28) e->fall = true; } }
    else { e->vy = fmin(e->vy + .3, 6); e->y += e->vy; if (sr_solid(sr_at(fl((e->x + 4) / T), fl((e->y + e->h) / T)))) { static const unsigned c[2] = {WHITE, 0xbfe8ffffu}; e->remove = true; sr_burst(e->x + 4, e->y + e->h, 10, c, 2, 2, .2, 20); sr_sfx("crack"); } }
    break;
  case EN_BOSS: boss(e); break;
  }
  if (e->y > LH + 40 && e->type != EN_BOSS) e->remove = true;
}
static void meet(SrEnt *e) {
  if (!OVP(e->x, e->y, e->w, e->h)) return;
  if (e->type == EN_BOSS) {
    if (e->dead) return;
    if (P.vy > 0 && P.y + P.h - P.vy <= e->y + 10) {
      P.vy = -6; P.spring = true;
      if (e->inv == 0) {
        const unsigned c[2] = {WHITE, B->bosscol[0]};
        e->hp -= 4; e->inv = 80; if (COOP) sr_net("bh", e->hp, 0, 0);
        sr_sfx("bossHit"); L.shake = 8; sr_burst(e->x + 14, e->y, 12, c, 2, 2.5, .1, 20);
        if (e->hp <= 0) sr_boss_die(e); else { e->st = BO_WALK; e->st_t = 0; }
      }
      return;
    }
    if (e->inv > 50) return;
    hurt(); return;
  }
  if (e->type == EN_SHELL && !e->kick) { e->kick = P.x + P.w / 2 < e->x + e->w / 2 ? 1 : -1; e->grace = 12; sr_sfx("kick"); add_score(200, e->x + 7, e->y); return; }
  if (e->type == EN_EMBER && e->hidden) return;
  if ((e->type == EN_BLOB || e->type == EN_BEETLE || e->type == EN_BAT || e->type == EN_HOPPER || e->type == EN_SHOOTER || e->type == EN_SHELL) && P.vy > 0 && P.y + P.h - P.vy <= e->y + 6) { stomp(e); P.vy = inp.jump ? -5.6 : -3.8; P.spring = inp.jump; return; }
  if (e->type == EN_SHELL && e->grace > 0) return;
  hurt();
}
static void plats(void) {
  for (int i = 0; i < L.nplat; i++) {
    SrPlat *p = &L.plat[i];
    const double ox = p->x, oy = p->y;
    if (p->wait > 0) p->wait--;
    else if (!p->v) { p->x += .8 * p->dir; if (p->x >= p->b) { p->x = p->b; p->dir = -1; p->wait = 30; } if (p->x <= p->a) { p->x = p->a; p->dir = 1; p->wait = 30; } }
    else { p->y += .7 * p->dir; if (p->y <= p->b) { p->y = p->b; p->dir = 1; p->wait = 40; } if (p->y >= p->a) { p->y = p->a; p->dir = -1; p->wait = 50; } }
    p->dx = p->x - ox; p->dy = p->y - oy;
  }
}
static void camera(void) {
  const int most = max_(0, L.w * T - sr_w);
  if (sr_n > 1) {
    me = leader(); if (!me) { me = SP_; for (int i = 0; i < sr_n; i++) if (SP_[i].x > me->x) me = &SP_[i]; }
    // whoever falls behind, or can't be kept on the screen, floats up to the one in front
    for (int i = 0; i < sr_n; i++) { SrHero *h = &SP_[i], *m = me; if (h != m && !h->dead && !h->at_goal && !m->dead && h->x < sr_cam - 20) { const double bx = m->x, by = m->y; const int pw = h->power; sr_bubble(i, bx, by); sr_set_power(i, pw, false); me = m; } }
  }
  if (L.boss_on && !(COOP && (P.at_goal || P.dead))) { const double tx = clampd((L.arena + 9) * T - sr_w / 2.0, 0, L.w * T - sr_w); sr_cam += (tx - sr_cam) * .08; return; }
  const double pc = P.x + P.w / 2;
  if (!(COOP && (P.at_goal || P.dead))) { if (pc > sr_cam + sr_w * .5) sr_cam = pc - sr_w * .5; if (pc < sr_cam + sr_w * .3) sr_cam = pc - sr_w * .3; }
  sr_cam = clampd(sr_cam, 0, most);
}
static void pops_bumps(void) { int n = 0; for (int i = 0; i < L.npop; i++) { L.pop[i].y -= .6; if (--L.pop[i].t > 0) L.pop[n++] = L.pop[i]; } L.npop = n; }
#define SWEEP(a, cnt, dead_) do { int n_ = 0; for (int i_ = 0; i_ < (cnt); i_++) if (!(a)[i_].dead_) { if (n_ != i_) (a)[n_] = (a)[i_]; n_++; } (cnt) = n_; } while (0)
void sr_step(const SrKeys *k) {
  me = SP_;
  bool grow = false;
  for (int i = 0; i < sr_n; i++) if (SP_[i].grow_t > 0) { SP_[i].grow_t--; grow = true; }
  if (grow) return;
  L.t++; if (L.shake > 0) L.shake--;
  if (L.banner > 0) L.banner--;
  if (G.mode == SR_STORY && !(sr_n < 2 && P.dead) && L.t % 24 == 0) { G.time--; if (G.time == 100) sr_sfx("hurry"); if (G.time <= 0) { G.time = 0; for (int i = 0; i < sr_n; i++) { me = &SP_[i]; die(false); } } }
  plats();
  for (int i = 0; i < sr_n; i++) { me = &SP_[i]; inp = k[i]; hero(); }
  me = SP_;
  camera();
  for (int i = 0; i < L.nen; i++) {
    SrEnt *e = &L.en[i];
    if (!e->active) { if (e->x < sr_cam + sr_w + 24 && e->x + e->w > sr_cam - 48) e->active = true; else continue; }
    if (e->type != EN_BOSS && (e->x < sr_cam - 200 || e->x > sr_cam + sr_w + 200)) continue;
    me = near(e); enemy(e);
  }
  short ws[460]; int nw = 0;
  for (int i = 0; i < L.nen; i++) { const SrEnt *e = &L.en[i]; if (e->active && !e->dead && !e->squash && e->type <= EN_SPIKY) ws[nw++] = i; }
  for (int i = 0; i < nw; i++) for (int j = i + 1; j < nw; j++) { SrEnt *a = &L.en[ws[i]], *b = &L.en[ws[j]]; if (ov(a->x, a->y, a->w, a->h, b->x, b->y, b->w, b->h)) { a->dir = a->x < b->x ? -1 : 1; b->dir = -a->dir; } }
  for (int j = 0; j < sr_n; j++) { me = &SP_[j]; inp = k[j]; if (!P.dead && !(sr_n > 1 && P.at_goal)) for (int i = 0; i < L.nen; i++) { SrEnt *e = &L.en[i]; if (e->active && !e->dead && !e->squash && !e->remove) meet(e); } }
  me = SP_;
  for (int i = 0; i < L.nfire; i++) {
    static const unsigned hot[2] = {GOLD, FIRE}, lit[2] = {GOLD, WHITE};
    SrShot *f = &L.fire[i];
    f->t++; f->vy = fmin(f->vy + .35, 5);
    if (move_x(&f->x, f->y, 8, 8, f->vx)) { f->dead = true; sr_burst(f->x + 4, f->y + 4, 5, hot, 2, 1, .02, 10); }
    const Hit r = move_y(f->x, &f->y, 8, 8, f->vy);
    if (r.d) f->vy = r.d == 1 ? -3.2 : 1;
    if (f->t > 150 || f->x < sr_cam - 20 || f->x > sr_cam + sr_w + 20 || f->y > LH) f->dead = true;
    for (int j = 0; j < L.nen; j++) {
      SrEnt *e = &L.en[j];
      if (f->dead || !e->active || e->dead || e->squash || e->type == EN_EMBER || e->type == EN_ICICLE || !ov(f->x, f->y, 8, 8, e->x, e->y, e->w, e->h)) continue;
      f->dead = true; sr_burst(f->x + 4, f->y + 4, 6, lit, 2, 1.5, .02, 12);
      if (e->type == EN_BOSS) { if (e->inv == 0) { e->hp--; e->inv = 14; if (COOP) sr_net("bh", e->hp, 0, 0); sr_sfx("bump"); if (e->hp <= 0) sr_boss_die(e); } } else sr_kill(e, sign(f->vx));
    }
  }
  SWEEP(L.fire, L.nfire, dead);
  for (int i = 0; i < L.nshot; i++) {
    SrShot *s = &L.shot[i];
    s->t++; s->vy += s->g; s->x += s->vx; s->y += s->vy;
    if (s->t > 5 && sr_solid(sr_at(fl((s->x + s->w / 2) / T), fl((s->y + s->h / 2) / T)))) { const unsigned c[2] = {s->seed ? 0xc09a5affu : B->shot, WHITE}; s->dead = true; sr_burst(s->x + s->w / 2, s->y + s->h / 2, 5, c, 2, 1, .05, 12); }
    if (s->y > LH + 20 || s->t > 600) s->dead = true;
    for (int j = 0; j < sr_n; j++) { me = &SP_[j]; if (!P.dead && !s->dead && !(sr_n > 1 && P.at_goal) && OVP(s->x + 1, s->y + 1, s->w - 2, s->h - 2)) { hurt(); s->dead = true; } }
  }
  me = SP_;
  SWEEP(L.shot, L.nshot, dead);
  for (int i = 0; i < L.nitem; i++) {
    SrItem *t = &L.item[i];
    if (t->emerge > 0) { t->emerge--; t->y -= .5; if (!t->emerge && t->type != IT_FRUIT) t->vx = P.x < t->x ? 1 : -1; continue; }
    if (t->type != IT_FRUIT) { t->vy = fmin(t->vy + .3, 5); if (move_x(&t->x, t->y, 12, 12, t->vx * (t->type == IT_LIFE ? 1.3 : 1))) t->vx = -t->vx; if (move_y(t->x, &t->y, 12, 12, t->vy).d) t->vy = 0; }
    if (t->y > LH) t->dead = true;
    for (int j = 0; j < sr_n && !t->dead; j++) { me = &SP_[j]; if (!P.dead && !P.at_goal && OVP(t->x, t->y, 12, 12)) {
      t->dead = true; if (COOP) sr_net("it", t->tx, t->ty, 0);
      if (t->type == IT_BERRY) { if (P.power == 0) { set_power(1, true); sr_sfx("power"); } else sr_sfx("coin"); add_score(1000, t->x + 6, t->y); }
      else if (t->type == IT_FRUIT) { if (P.power != 2) { set_power(2, true); sr_sfx("power"); } add_score(1000, t->x + 6, t->y); }
      else { G.lives++; sr_sfx("life"); pop(t->x + 6, t->y, "1UP", 50); }
    } }
  }
  me = SP_;
  SWEEP(L.item, L.nitem, dead);
  pops_bumps();
  { int n = 0; for (int i = 0; i < L.nbump; i++) if (--L.bump[i].t > 0) L.bump[n++] = L.bump[i]; L.nbump = n; }
  SWEEP(L.en, L.nen, remove);
  for (int j = 0; j < sr_n; j++) { me = &SP_[j]; if (L.has_cp && !L.cp_on && !P.dead && OVP(L.cpx, L.cpy, 10, 32)) { static const unsigned c[3] = {GOLD, WHITE, 0x3fbf4affu}; L.cp_on = G.has_cp = true; G.cp = L.cpx - 2; if (COOP) sr_net("cp", 0, 0, 0); sr_sfx("cp"); sr_burst(L.cpx + 6, L.cpy + 6, 14, c, 3, 2, .08, 26); } }
  me = SP_;
  for (int j = 1; j < sr_n; j++) if (!SP_[j].dead && SP_[j].x > me->x) me = &SP_[j];
  if (L.arena >= 0 && !L.boss_on && P.x > (L.arena + 2) * T) {
    for (int j = 0; j < sr_n; j++) if (&SP_[j] != me && !SP_[j].dead && SP_[j].x < L.arena * T) { const double bx = P.x, by = P.y; SrHero *m = me; sr_bubble(j, bx, by); me = m; }      // nobody's left outside
    L.boss_on = true;
    for (int y = 0; y < 12; y++) put(L.arena - 1, y, 5);
    const int hp = COOP ? sr_boss_hp : 12;
    if (hp > 0 && L.nen < 460) { SrEnt *b = &L.en[L.nen++]; memset(b, 0, sizeof *b); b->type = EN_BOSS; b->w = b->h = 28; b->x = (L.arena + 13) * T; b->y = 12 * T - 28; b->dir = -1; b->hp = hp; b->active = true; b->id = -1; }
    else { L.has_goal = L.goal_fall = true; L.gx = (L.arena + 8) * T; L.gy = -40; L.gvy = 0; }
    sr_song(2); L.banner = 150; L.shake = 10; sr_sfx("thud");
  }
  if (L.has_goal) {
    static const unsigned c[3] = {0x8ff7ffffu, WHITE, GOLD};
    if (L.goal_fall) { L.gvy = fmin(L.gvy + .2, 4); L.gy += L.gvy; if (L.gy >= 12 * T - 28) { L.gy = 12 * T - 28; L.goal_fall = false; L.shake = 8; sr_sfx("thud"); sr_burst(L.gx + 8, 12 * T, 16, c, 2, 2.5, .1, 26); } }
    else for (int j = 0; j < sr_n; j++) { me = &SP_[j]; if (!P.dead && !P.at_goal && OVP(L.gx, L.gy, 16, 28)) {
      P.vx = 0;
      if (COOP) { P.at_goal = true; sr_net("p", 0, 0, 0); sr_sfx("cp"); sr_burst(L.gx + 8, L.gy + 8, 20, c, 3, 3, .06, 30); }
      else if (sr_n > 1 && (P.at_goal = true, leader())) { sr_sfx("cp"); sr_burst(L.gx + 8, L.gy + 8, 20, c, 3, 3, .06, 30); }      // the rest still have to
      else { sr_state = SR_CLEARED; L.end_t = L.t; sr_song(0); sr_sfx("goal"); sr_burst(L.gx + 8, L.gy + 8, 30, c, 3, 3, .06, 40); }
    } }
  }
  me = SP_;
}
void sr_after(void) {
  L.t++; pops_bumps();
  for (int i = 0; i < sr_n; i++) { me = &SP_[i]; if (P.dead) continue; P.vy = fmin(P.vy + .4, 6); if (move_y(P.x, &P.y, P.w, P.h, P.vy).d == 1) { P.vy = 0; P.ground = true; } }
  me = SP_;
}
