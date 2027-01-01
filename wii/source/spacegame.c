#include "spacegame.h"
#include <math.h>
#include <string.h>

double (*sp_random)(void);
void (*sp_sound)(int);
void (*sp_boom)(double, double, unsigned, int, double);
void (*sp_shake)(double);
SpLevel sp_level[SP_LEVELS];

// ---------- the website's tables ----------
const SpWorld sp_world[10] = {
  {"Sol Frontier", 0x7ee7ffffu, 0xff8fbdffu, 0x8a2350ffu, 0x2a0a1cffu, 0xffd166ffu, 0xff5fa2bfu, 0xffc8578cu},
  {"Crimson Reach", 0xff9f5fffu, 0xffc08fffu, 0x8a3a16ffu, 0x2a0f06ffu, 0x7ee7ffffu, 0xff8c3cbfu, 0xff78468cu},
  {"Void Spire", 0xc4a2ffffu, 0xc9b0ffffu, 0x4b2a8affu, 0x140a2affu, 0x9dffcfffu, 0xa578ffccu, 0xa0c8ff80u},
  {"Amber Verge", 0xffcf5cffu, 0xffd88fffu, 0x8a5a16ffu, 0x2a1c06ffu, 0x8fe7ffffu, 0xffc85abfu, 0xffdc8c8cu},
  {"Glacier Belt", 0x9fe8ffffu, 0xcfeeffffu, 0x2f5f8affu, 0x0a1830ffu, 0x9fe8ffffu, 0x82d2ffccu, 0xc8f0ff8cu},
  {"Toxic Bloom", 0xa6ff6effu, 0xc8ff8fffu, 0x2f6a2affu, 0x08180affu, 0xd0ff5cffu, 0x96ff6ebfu, 0xbeff7880u},
  {"Ember Rift", 0xff7a45ffu, 0xffb07affu, 0x8a2a10ffu, 0x2a0a04ffu, 0xffd166ffu, 0xff783cccu, 0xffa0508cu},
  {"Phantom Expanse", 0xbdb0ffffu, 0xd8ccffffu, 0x4a3c8affu, 0x120c2affu, 0xbfa8ffffu, 0xb496ffccu, 0xd2beff80u},
  {"Circuit Grid", 0x4dffd2ffu, 0xa8ffe8ffu, 0x14606affu, 0x04141cffu, 0x4dffd2ffu, 0x50ffd2ccu, 0x8cffe680u},
  {"Absolute Zero", 0xeaf7ffffu, 0xeaf7ffffu, 0x3a6a9affu, 0x08131fffu, 0xfff3c4ffu, 0xc8ebffd9u, 0xfff3c48cu},
};
static const SpLevel FIRST[30] = {
  {0, 6, 2, 1, {0}, "First Contact", 150, 3.2, 190, {0x0b1e3effu, 0x050a18ffu}, 0},
  {0, 7, 2, 2, {0, 1}, "Swarm Line", 165, 2.9, 200, {0x101a44ffu, 0x050a18ffu}, 0},
  {0, 6, 3, 3, {0, 1, 2}, "Breakthrough", 178, 2.6, 215, {0x1a1240ffu, 0x050a18ffu}, 0},
  {0, 5, 1, 1, {0}, "Hive Guardian", 188, 3.0, 225, {0x2a0f34ffu, 0x07060fffu}, 16},
  {0, 7, 3, 2, {1, 0}, "Meteor Run", 205, 2.2, 235, {0x0d2c34ffu, 0x050a18ffu}, 0},
  {0, 8, 3, 3, {1, 2, 0}, "Twin Fangs", 215, 2.0, 245, {0x2b1030ffu, 0x050a18ffu}, 0},
  {0, 5, 2, 2, {2, 0}, "Void Warden", 228, 2.6, 255, {0x0f1030ffu, 0x05050fffu}, 26},
  {0, 8, 4, 4, {1, 0, 2, 0}, "Storm Front", 240, 1.8, 265, {0x0b2440ffu, 0x050a18ffu}, 0},
  {0, 8, 4, 4, {2, 1, 2, 0}, "Last Stand", 250, 1.6, 275, {0x301a10ffu, 0x0a0608ffu}, 0},
  {0, 6, 2, 2, {2, 1}, "Nebula Core", 265, 2.0, 290, {0x1a0b2effu, 0x05050fffu}, 44},
  {1, 7, 3, 3, {3, 4, 3}, "Iron Curtain", 270, 2.4, 300, {0x3a1a12ffu, 0x0a0608ffu}, 0},
  {1, 8, 3, 3, {4, 3, 5}, "Scrap Belt", 278, 2.3, 305, {0x2e1a24ffu, 0x0a0608ffu}, 0},
  {1, 7, 4, 4, {5, 3, 4, 3}, "Furnace Line", 284, 2.2, 312, {0x38140fffu, 0x0a0608ffu}, 0},
  {1, 5, 1, 1, {3}, "Forge Tyrant", 292, 2.8, 318, {0x45180effu, 0x0a0608ffu}, 50},
  {1, 8, 4, 4, {4, 4, 3, 5}, "Ashen Swarm", 300, 2.0, 325, {0x331a18ffu, 0x0a0608ffu}, 0},
  {1, 9, 3, 3, {3, 5, 4}, "Rusted Sky", 308, 1.9, 332, {0x2b1a1affu, 0x0a0608ffu}, 0},
  {1, 5, 2, 2, {5, 3}, "Iron Warden", 316, 2.4, 340, {0x3d1c12ffu, 0x0a0608ffu}, 62},
  {1, 9, 4, 4, {4, 3, 5, 4}, "Cinder Storm", 324, 1.8, 348, {0x38181cffu, 0x0a0608ffu}, 0},
  {1, 8, 4, 4, {5, 4, 3, 5}, "Molten Core", 332, 1.7, 356, {0x421508ffu, 0x0a0608ffu}, 0},
  {1, 6, 2, 2, {5, 4}, "Crucible King", 340, 1.9, 365, {0x4d1a0cffu, 0x0a0608ffu}, 76},
  {2, 7, 3, 3, {6, 7, 6}, "Pale Gate", 348, 2.1, 372, {0x1a0f38ffu, 0x05050fffu}, 0},
  {2, 8, 3, 3, {7, 6, 8}, "Whisper Field", 356, 2.0, 380, {0x1d1140ffu, 0x05050fffu}, 0},
  {2, 8, 4, 4, {6, 6, 7, 8}, "Hollow Choir", 364, 1.9, 390, {0x231245ffu, 0x05050fffu}, 0},
  {2, 5, 2, 2, {6, 7}, "Spire Sentinel", 372, 2.2, 398, {0x2a1450ffu, 0x05050fffu}, 88},
  {2, 9, 4, 4, {6, 7, 6, 8}, "Rift Walkers", 380, 1.8, 408, {0x1c1148ffu, 0x05050fffu}, 0},
  {2, 9, 4, 4, {7, 8, 6, 7}, "Ghost Fleet", 388, 1.7, 418, {0x241055ffu, 0x05050fffu}, 0},
  {2, 6, 2, 2, {8, 6}, "Hollow Crown", 396, 2.0, 428, {0x2b1258ffu, 0x05050fffu}, 100},
  {2, 9, 4, 4, {8, 6, 7, 6}, "Event Horizon", 404, 1.6, 438, {0x181048ffu, 0x05050fffu}, 0},
  {2, 9, 4, 4, {7, 8, 6, 7}, "Final Choir", 412, 1.5, 448, {0x2f1360ffu, 0x05050fffu}, 0},
  {2, 6, 3, 3, {8, 7, 6}, "Void Sovereign", 420, 1.8, 460, {0x3a1470ffu, 0x05050fffu}, 118},
};
static const struct { double speed, step, bullet, bstep, dive, boss; unsigned bg[2]; const char *names[10]; } PLAN[7] = {
  {430, 7, 470, 9, 1.75, 110, {0x2a1c08ffu, 0x0a0703ffu}, {"Sunlit Gate", "Dust Run", "Golden Fangs", "Scarab Queen", "Dune Drift", "Amber Storm", "Hornet Nest", "Burning Sands", "Goldfall", "Sovereign Scarab"}},
  {442, 7, 482, 9, 1.7, 118, {0x0e2436ffu, 0x040a12ffu}, {"Icefall", "Frozen Drift", "Rime Line", "Glacier Warden", "Whiteout", "Frostbite", "Ice Vault", "Shard Storm", "Deep Cold", "Winter Throne"}},
  {452, 7, 492, 9, 1.75, 124, {0x12240fffu, 0x050a06ffu}, {"Sporefall", "Acid Rain", "Bloom Line", "Maw Mother", "Toxic Drift", "Verdant Ruin", "Gut Warden", "Poison Sky", "Overgrowth", "Bloom Sovereign"}},
  {462, 7, 502, 9, 1.65, 130, {0x2a0d08ffu, 0x0a0403ffu}, {"Ash Gate", "Cinder Run", "Ember Line", "Rift Tyrant", "Flame Drift", "Magma Field", "Furnace Warden", "Pyre", "Molten Sky", "Ember Sovereign"}},
  {472, 7, 512, 9, 1.6, 136, {0x1a1234ffu, 0x06040fffu}, {"Pale Drift", "Shade Line", "Hollow Gate", "Phantom Lord", "Silent Drift", "Specter Field", "Ghost Warden", "Cold Echo", "Hollow Sky", "Phantom Sovereign"}},
  {482, 6, 522, 9, 1.6, 142, {0x08202affu, 0x03090cffu}, {"Cold Boot", "Data Stream", "Glitch Line", "Firewall Tyrant", "Packet Storm", "Grid Drift", "Kernel Warden", "Overclock", "Bit Storm", "Grid Sovereign"}},
  {492, 6, 534, 8, 1.55, 150, {0x101c2effu, 0x04070cffu}, {"Last Light", "Final Drift", "Throne Line", "Seraph Guard", "Silent Choir", "Zero Point", "Herald Warden", "Terminal Sky", "End of All", "The Absolute"}},
};
// grunt, wasp, tank, drone, slicer, orb, wraith, spitter, jugg, hexpad, dart, diamond, crescent, manta, claw, blade, pod, ringed, star, chevron
static const struct { int shape[3]; unsigned c[3]; } FAMILY[7] = {
  {{9, 10, 15}, {0xffcf5cffu, 0xff9d3fffu, 0xe8a13cffu}},
  {{11, 12, 9}, {0x9fe8ffffu, 0xcfefffffu, 0x7fb8e8ffu}},
  {{16, 14, 13}, {0xa6ff6effu, 0xd0ff5cffu, 0x7de8a0ffu}},
  {{10, 12, 17}, {0xff7a45ffu, 0xff4d6dffu, 0xffb347ffu}},
  {{13, 15, 18}, {0xbdb0ffffu, 0x8f86c8ffu, 0xd8d0ffffu}},
  {{9, 11, 17}, {0x4dffd2ffu, 0xff5cf0ffu, 0x8dffa0ffu}},
  {{18, 12, 19}, {0xfff3c4ffu, 0xd8f6ffffu, 0xbfe8ffffu}},
};
SpType sp_type[SP_TYPES] = {
  {1, 15, 100, 0x6ee7ffffu, 0xff6faeffu, 0, false, false, false, .9, 2.0, .11, 0, 0},
  {1, 14, 150, 0xff6faeffu, 0xff6faeffu, 1, false, false, false, .8, 1.8, .11, 190, 0},
  {3, 18, 220, 0xffc857ffu, 0xffd166ffu, 2, false, true, false, 1.1, 2.2, .28, 0, .9},
  {1, 14, 130, 0x5ce1a0ffu, 0x5ce1a0ffu, 3, false, false, true, 1.4, 2.4, .11, 0, 1.18},
  {1, 15, 170, 0xb48bffffu, 0xc9a4ffffu, 4, false, false, false, 1.8, 3.0, .11, 245, 0},
  {3, 19, 260, 0xffab5effu, 0xffab5effu, 5, true, true, false, 1.2, 2.0, .3, 0, .8},
  {1, 14, 200, 0xe0a6ffffu, 0xe0a6ffffu, 6, false, false, false, 1.0, 1.9, .12, 215, 0},
  {2, 16, 280, 0x8dff6effu, 0x8dff6effu, 7, true, false, false, 1.0, 1.8, .2, 0, .9},
  {6, 22, 420, 0x9fd8ffffu, 0x9fd8ffffu, 8, false, true, true, 1.2, 2.1, .38, 0, .62},
};
static const SpType KIND[3] = {
  {1, 14, 170, 0, 0, 0, false, false, false, 1.1, 2.1, .11, 200, 1.08},
  {2, 16, 250, 0, 0, 0, false, false, false, .95, 1.9, .16, 235, .95},
  {5, 21, 400, 0, 0, 0, true, true, false, 1.1, 1.9, .34, 0, .66},
};
const int sp_lives[3] = {4, 3, 2};
static const struct { double enemy, bullet, dive; } DIFF[3] = {{.78, .82, 1.35}, {1, 1, 1}, {1.22, 1.18, .72}};

void sp_init(void) {
  memcpy(sp_level, FIRST, sizeof FIRST);
  for (int f = 0; f < 7; f++) {
    for (int k = 0; k < 3; k++) {
      SpType *t = &sp_type[9 + f * 3 + k];
      *t = KIND[k];
      t->color = t->bullet = FAMILY[f].c[k]; t->shape = FAMILY[f].shape[k];
      t->score = (int)floor(KIND[k].score * (1 + f * .12) + .5);
    }
    for (int k = 0; k < 10; k++) {
      SpLevel *l = &sp_level[30 + f * 10 + k];
      const bool boss = k == 3 || k == 6 || k == 9;
      const int a = 9 + f * 3, c = 6 + (k + 1) / 2;
      *l = (SpLevel){f + 3, c < 9 ? c : 9, boss ? (k == 9 ? 2 : 1) : k < 3 ? 3 : 4, 4, {a, a + 1, a + 2, a}, PLAN[f].names[k],
        PLAN[f].speed + k * PLAN[f].step, fmax(1.15, PLAN[f].dive - k * .05), PLAN[f].bullet + k * PLAN[f].bstep, {PLAN[f].bg[0], PLAN[f].bg[1]},
        boss ? (int)floor(PLAN[f].boss * (k == 9 ? 1.4 : k == 6 ? 1.2 : 1) + .5) : 0};
    }
  }
}

// ---------- helpers ----------
static double rnd(double a, double b) { return a + sp_random() * (b - a); }
static double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double dist2(double ax, double ay, double bx, double by) { double x = ax - bx, y = ay - by; return x * x + y * y; }
static double sq(double v) { return v * v; }
static SpShip *near_(SpGame *g, double x, double y) {             // the closest ship still flying; if there's none, the first
  SpShip *best = NULL;
  for (int i = 0; i < 4; i++) if (g->ship[i].on && !g->ship[i].dead && (!best || dist2(x, y, g->ship[i].x, g->ship[i].y) < dist2(x, y, best->x, best->y))) best = &g->ship[i];
  return best ? best : &g->ship[0];
}
static double home_x(const SpGame *g, int i) { return SP_W / 2 + (i - (g->n - 1) / 2.0) * 110; }

// ---------- a level ----------
void sp_start(SpGame *g, int level) {
  const SpLevel *c = &sp_level[level];
  const int lives = g->lives, diff = g->diff, n = g->n, score = g->score;
  memset(g, 0, sizeof *g);
  g->level = level; g->lives = lives; g->diff = diff; g->n = n; g->score = score;
  for (int i = 0; i < n; i++) g->ship[i] = (SpShip){.x = home_x(g, i), .y = SP_H - 92, .invuln = 1.6, .on = true};
  g->dive = 1.8;
  const double sx = fmin(80, 640.0 / (c->cols > 2 ? c->cols - 1 : 1)), x0 = SP_W / 2 - (c->cols - 1) * sx / 2;
  for (int r = 0; r < c->rows; r++) for (int k = 0; k < c->cols; k++) {
    SpEnemy *e = &g->en[g->nen];
    const int i = g->nen++;
    const double fx = x0 + k * sx, fy = 112 + r * 66.0;
    e->type = c->types[r % c->ntypes]; e->hp = sp_type[e->type].hp; e->alive = true; e->fx = fx; e->fy = fy;
    if (i % 4 == 0) {
      e->p[0].x = fx + rnd(-90, 90); e->p[0].y = -90;
      e->p[1].x = fx + rnd(-190, 190); e->p[1].y = fy - rnd(80, 150);
      e->p[2].x = fx + rnd(-120, 120); e->p[2].y = fy - rnd(10, 50);
    } else {
      const bool left = i % 2 == 0;
      e->p[0].x = left ? -90 : SP_W + 90; e->p[0].y = rnd(80, 330);
      e->p[1].x = SP_W * (left ? .22 : .78); e->p[1].y = rnd(30, 120);
      e->p[2].x = SP_W * (left ? .66 : .34); e->p[2].y = fy + rnd(60, 160);
    }
    e->x = e->p[0].x; e->y = e->p[0].y;
    e->dur = rnd(.85, 1.2);
    e->delay = i * .075 + rnd(0, .08);
    e->phase = rnd(0, 6.28);
    e->fire = rnd(.5, 1.6);
    e->delay += fabs(k - (c->cols - 1) / 2.0) * .4;
  }
  if (c->boss) { g->boss.on = true; g->boss.x = SP_W / 2; g->boss.y = 150; g->boss.hp = g->boss.max = c->boss; g->boss.dir = 1; g->boss.fire = 1.6; g->boss.entering = 1.2; }
}
void sp_run(SpGame *g, int level, int diff, int ships) { g->score = 0; g->diff = diff; g->n = ships; g->lives = sp_lives[diff] * ships; sp_start(g, level); }

// ---------- shooting ----------
static void my_shot(SpGame *g, double x, double y, double vx, double vy) { g->shots++; if (g->nb < 192) g->b[g->nb++] = (SpShot){x, y, vx, vy, 2.4, 0}; }
static void shoot(SpGame *g, const SpShip *p) {
  const double vy = -880;
  if (p->power == 0) my_shot(g, p->x, p->y - 20, 0, vy);
  else if (p->power == 1) { my_shot(g, p->x - 9, p->y - 18, 0, vy); my_shot(g, p->x + 9, p->y - 18, 0, vy); }
  else {
    my_shot(g, p->x - 10, p->y - 16, 0, vy); my_shot(g, p->x + 10, p->y - 16, 0, vy);
    my_shot(g, p->x - 4, p->y - 22, -150, vy * 1.02); my_shot(g, p->x + 4, p->y - 22, 150, vy * 1.02);
  }
  sp_sound(SP_SHOOT);
}
static void their_shot(SpGame *g, double x, double y, double vx, double vy, unsigned c) { if (g->ne < 512) g->e[g->ne++] = (SpShot){x, y, vx, vy, 5, c}; }
static void enemy_fire(SpGame *g, const SpEnemy *e) {
  const SpShip *p = near_(g, e->x, e->y);
  if (p->dead) return;
  const SpType *t = &sp_type[e->type];
  const double sp = sp_level[g->level].bullet * DIFF[g->diff].bullet;
  double dx = p->x - e->x, dy = p->y - e->y, len = hypot(dx, dy);
  if (len == 0) len = 1;
  dx /= len; dy /= len;
  if (t->spread) { const double base = atan2(dy, dx); for (int i = -1; i <= 1; i++) { double a = base + i * .28; their_shot(g, e->x, e->y + 12, cos(a) * sp, sin(a) * sp, t->bullet); } }
  else their_shot(g, e->x, e->y + 12, dx * sp, dy * sp, t->bullet);
  sp_sound(SP_ESHOOT);
}

// ---------- hits ----------
static void check_clear(SpGame *g) {
  if (g->done || g->state != SP_PLAYING || g->boss.on) return;
  for (int i = 0; i < g->nen; i++) if (g->en[i].alive) return;
  g->done = true; g->clear_in = 1.15;
  sp_sound(SP_LEVEL);
}
static void hit_ship(SpGame *g, SpShip *p) {
  if (p->dead || p->invuln > 0) return;
  if (p->shield) { p->shield = false; p->invuln = 1; sp_boom(p->x, p->y, 0x7ee7ffffu, 16, .7); sp_shake(6); sp_sound(SP_KILL); return; }
  p->dead = true; p->respawn = 1.5;
  sp_boom(p->x, p->y, 0xff9ec7ffu, 34, 1.4); sp_shake(16); sp_sound(SP_HIT);
  g->lives--;
  g->ne = 0;
  if (g->lives <= 0) g->over_in = .9;
}
static void kill_enemy(SpGame *g, SpEnemy *e) {
  if (!e->alive) return;
  e->alive = false;
  const SpType *t = &sp_type[e->type];
  g->score += t->score; g->kills++;
  sp_boom(e->x, e->y, t->color, t->big ? 26 : 16, t->big ? 1.2 : .9); sp_shake(t->big ? 5 : 3); sp_sound(SP_KILL);
  if (sp_random() < t->drop) {
    const double roll = sp_random();
    if (g->npu < 40) g->pu[g->npu++] = (SpPower){e->x, e->y, 0, 12, roll > .82 ? PU_LIFE : roll > .52 ? PU_SHIELD : PU_POWER};
  }
  check_clear(g);
}
static void collect(SpGame *g, SpShip *p, const SpPower *u) {
  if (u->type == PU_POWER) { if (p->power < 2) p->power++; } else if (u->type == PU_SHIELD) p->shield = true; else g->lives++;
  sp_boom(u->x, u->y, u->type == PU_LIFE ? 0xffd166ffu : u->type == PU_SHIELD ? 0x7ee7ffffu : 0xb3a1ffffu, 18, .7);
  sp_sound(SP_POWER);
}
static void hit_boss(SpGame *g) {
  g->boss.hp--; g->boss.flash = .1;
  if (g->boss.hp <= 0) {
    g->score += 2000 + g->level * 250; g->kills++;
    sp_boom(g->boss.x, g->boss.y, 0xffd166ffu, 70, 2.2); sp_boom(g->boss.x, g->boss.y, 0xff5fa2ffu, 50, 1.6); sp_shake(20); sp_sound(SP_BIGKILL);
    g->boss.on = false;
    check_clear(g);
  } else { const double x = g->boss.x + rnd(-24, 24), y = g->boss.y + rnd(-18, 18); sp_boom(x, y, 0xffd166ffu, 4, .5); sp_sound(SP_KILL); }
}

// ---------- moving ----------
static void ships(SpGame *g, double dt, const SpKeys *keys) {
  int flying = 0;
  for (int i = 0; i < g->n; i++) flying += !g->ship[i].dead;
  for (int i = 0; i < g->n; i++) {
    SpShip *p = &g->ship[i];
    const SpKeys *k = &keys[i];
    if (p->dead) {
      p->respawn -= dt;
      if (p->respawn <= 0 && g->lives > flying) { *p = (SpShip){.x = home_x(g, i), .y = SP_H - 92, .invuln = 2, .on = true}; flying++; }      // as many as there are lives
      continue;
    }
    p->invuln = fmax(0, p->invuln - dt);
    p->x += k->ax * 445 * dt; p->y += k->ay * 445 * dt;
    if (k->aim) { const double f = fmin(1, dt * 16); p->x += (k->tx - p->x) * f; p->y += (k->ty - 26 - p->y) * f; }
    p->x = clamp(p->x, 28, SP_W - 28); p->y = clamp(p->y, SP_H * .42, SP_H - 34);
    p->cd -= dt;
    if (k->fire && p->cd <= 0) { p->cd = p->power > 0 ? .15 : .17; shoot(g, p); }
  }
}
static void start_dive(SpGame *g, SpEnemy *e) {
  const double s = sp_type[e->type].scale;
  e->state = EN_DIVE; e->t = 0;
  e->phase = rnd(0, 6.28);
  e->speed = sp_level[g->level].speed * DIFF[g->diff].enemy * rnd(.85, 1.15) * (s ? s : 1);
  e->fire = rnd(.35, .9);
  e->angle = M_PI;
}
static void enemies(SpGame *g, double dt) {
  const double sway = sin(g->phase) * 26;
  int form[36], n = 0;
  for (int i = 0; i < g->nen; i++) {
    SpEnemy *e = &g->en[i];
    if (!e->alive) continue;
    if (e->flash > 0) e->flash = fmax(0, e->flash - dt);
    if (e->delay > 0) { e->delay -= dt; continue; }
    if (e->state == EN_WAIT) { e->state = EN_ENTER; e->t = 0; }
    if (e->state == EN_ENTER) {
      e->t += dt / e->dur;
      const double t = fmin(1, e->t), u = 1 - t, uu = u * u, tt = t * t;
      e->x = uu * u * e->p[0].x + 3 * uu * t * e->p[1].x + 3 * u * tt * e->p[2].x + tt * t * e->fx;
      e->y = uu * u * e->p[0].y + 3 * uu * t * e->p[1].y + 3 * u * tt * e->p[2].y + tt * t * e->fy;
      e->angle = 0;
      if (t >= 1) e->state = EN_FORM;
    } else if (e->state == EN_FORM) {
      const double tx = e->fx + sway, ty = e->fy + sin(g->phase * 1.4 + e->phase) * 4, k = fmin(1, dt * 9);
      e->x += (tx - e->x) * k; e->y += (ty - e->y) * k;
      e->angle = sin(g->phase + e->phase) * .06;
      form[n++] = i;
    } else if (e->state == EN_DIVE) {
      const SpType *t = &sp_type[e->type];
      const SpShip *p = near_(g, e->x, e->y);
      e->t += dt;
      const double homing = p->dead ? 0 : (p->x - e->x) * .5, weave = t->straight ? 0 : t->weave ? t->weave : 165, wob = sin(e->t * 3.2 + e->phase) * weave;
      e->x += (wob + homing) * dt; e->y += e->speed * dt;
      e->angle = weave ? M_PI + cos(e->t * 3.2 + e->phase) * .32 : M_PI;
      e->fire -= dt;
      if (e->fire <= 0 && e->y < SP_H - 110) { e->fire = rnd(t->fmin, t->fmax); enemy_fire(g, e); }
      if (e->y > SP_H + 50) { e->state = EN_RETURN; e->x = e->fx + rnd(-150, 150); e->y = -70; e->rett = 0; }
    } else {
      e->rett += dt / .95;
      const double t = fmin(1, e->rett), ease = 1 - (1 - t) * (1 - t) * (1 - t);
      e->x = lerp(e->x, e->fx + sway, fmin(1, dt * 6));
      e->y += (e->fy - e->y) * fmin(1, dt * (1.2 + ease * 5));
      e->angle = lerp(M_PI, 0, fmin(1, e->rett * 1.4));
      if (e->y > e->fy - 6 && fabs(e->y - e->fy) < 10) { e->state = EN_FORM; e->angle = 0; }
    }
  }
  if (g->done || !n || (g->dive -= dt) > 0) return;
  g->dive = sp_level[g->level].dive * rnd(.7, 1.25) / DIFF[g->diff].dive;
  const int pick = form[(int)(sp_random() * n)];
  start_dive(g, &g->en[pick]);
  if (sp_random() < .22 && n > 2) { const int second = form[(int)(sp_random() * n)]; if (second != pick) start_dive(g, &g->en[second]); }
}
static void boss(SpGame *g, double dt) {
  if (!g->boss.on) return;
  g->boss.flash = fmax(0, g->boss.flash - dt);
  if (g->boss.entering > 0) { g->boss.entering -= dt; g->boss.y = lerp(-120, 150, clamp(1 - g->boss.entering / 1.2, 0, 1)); return; }
  g->boss.phase += dt;
  const double en = DIFF[g->diff].enemy;
  const bool mad = g->boss.hp / g->boss.max < .4;
  g->boss.x += 110 * en * g->boss.dir * (mad ? 1.5 : 1) * dt;
  if (g->boss.x > SP_W - 150) { g->boss.x = SP_W - 150; g->boss.dir = -1; }
  if (g->boss.x < 150) { g->boss.x = 150; g->boss.dir = 1; }
  g->boss.y = 150 + sin(g->boss.phase * .9) * 26;
  g->boss.fire -= dt * (mad ? 1.7 : 1);
  if (g->boss.fire <= 0) {
    const SpShip *p = near_(g, g->boss.x, g->boss.y);
    g->boss.fire = fmax(.55, 1.7 - g->level * .07);
    const double sp = sp_level[g->level].bullet * DIFF[g->diff].bullet * .85, base = atan2(p->y - g->boss.y, p->x - g->boss.x);
    const int n = mad ? 5 : 3;
    for (int i = 0; i < n; i++) { const double a = base + (i - (n - 1) / 2.0) * .42; their_shot(g, g->boss.x, g->boss.y + 30, cos(a) * sp, sin(a) * sp, sp_world[sp_level[g->level].world].core); }
    sp_sound(SP_ESHOOT);
  }
}
#define DROP(list, n, i) do { memmove(&(list)[i], &(list)[(i) + 1], ((n) - (i) - 1) * sizeof *(list)); (n)--; } while (0)
static void move_shots(SpGame *g, double dt) {
  for (int i = g->nb - 1; i >= 0; i--) { SpShot *b = &g->b[i]; b->x += b->vx * dt; b->y += b->vy * dt; b->life -= dt; if (b->life <= 0 || b->y < -30 || b->x < -30 || b->x > SP_W + 30) DROP(g->b, g->nb, i); }
  for (int i = g->ne - 1; i >= 0; i--) { SpShot *b = &g->e[i]; b->x += b->vx * dt; b->y += b->vy * dt; b->life -= dt; if (b->life <= 0 || b->y > SP_H + 30 || b->y < -60 || b->x < -40 || b->x > SP_W + 40) DROP(g->e, g->ne, i); }
}
static void powers(SpGame *g, double dt) {
  for (int i = g->npu - 1; i >= 0; i--) {
    SpPower *u = &g->pu[i];
    u->t += dt; u->life -= dt; u->y += 95 * dt; u->x += sin(u->t * 2.2) * 26 * dt;
    bool gone = u->life <= 0 || u->y > SP_H + 30;
    for (int k = 0; k < g->n && !gone; k++) if (!g->ship[k].dead && dist2(g->ship[k].x, g->ship[k].y, u->x, u->y) < sq(13 + 13)) { collect(g, &g->ship[k], u); gone = true; }
    if (gone) DROP(g->pu, g->npu, i);
  }
}
static void collisions(SpGame *g) {
  for (int i = g->nb - 1; i >= 0; i--) {
    const SpShot b = g->b[i];
    bool hit = false;
    for (int j = 0; j < g->nen && !hit; j++) {
      SpEnemy *e = &g->en[j];
      if (!e->alive || !(dist2(b.x, b.y, e->x, e->y) < sq(sp_type[e->type].r + 3.4))) continue;
      e->hp--; e->flash = .12; g->hits++; hit = true;
      sp_boom(b.x, b.y, sp_type[e->type].color, 3, .4);
      if (e->hp <= 0) kill_enemy(g, e); else sp_sound(SP_KILL);
    }
    if (!hit && g->boss.on && dist2(b.x, b.y, g->boss.x, g->boss.y) < sq(46 + 3.4)) { hit = true; g->hits++; hit_boss(g); }
    if (hit) DROP(g->b, g->nb, i);
  }
  for (int k = 0; k < g->n; k++) {
    SpShip *p = &g->ship[k];
    if (p->dead) continue;
    for (int i = g->ne - 1; i >= 0 && !p->dead; i--) if (dist2(g->e[i].x, g->e[i].y, p->x, p->y) < sq(13 + 5 - 2)) { DROP(g->e, g->ne, i); hit_ship(g, p); }
    for (int j = 0; j < g->nen && !p->dead; j++) {
      SpEnemy *e = &g->en[j];
      if (!e->alive || e->state == EN_WAIT || !(dist2(e->x, e->y, p->x, p->y) < sq(13 + sp_type[e->type].r - 3)) || p->invuln > 0) continue;
      kill_enemy(g, e); hit_ship(g, p);
    }
    if (!p->dead && g->boss.on && dist2(g->boss.x, g->boss.y, p->x, p->y) < sq(13 + 46 - 8)) hit_ship(g, p);
  }
}
void sp_step(SpGame *g, double dt, const SpKeys keys[4]) {
  if (g->state != SP_PLAYING) return;
  g->time += dt; g->phase += dt * .75;
  ships(g, dt, keys); enemies(g, dt); boss(g, dt); move_shots(g, dt); powers(g, dt); collisions(g);
  if (g->done && (g->clear_in -= dt) <= 0) g->state = SP_CLEAR;
  if (g->over_in > 0 && (g->over_in -= dt) <= 0 && g->state == SP_PLAYING && g->lives <= 0) g->state = SP_OVER;
}
