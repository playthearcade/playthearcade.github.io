#include "cubegame.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

CuGame CG;
double (*cu_random)(void);
void (*cu_sound)(const char *);
void (*cu_fx)(int, const double *, const double *, double, unsigned);
void (*cu_event)(int, int, int, double, double);
const CubeKind cu_cubes[4] = {{3, 2.6, 1, 5, 1.35, 0xdc2626ff, false, false}, {2, 4.4, 1, 5, 1.1, 0x16a34aff, true, false}, {14, 1.6, 5, 15, 1.9, 0x7c3aedff, true, false}, {260, .95, 40, 150, 3.0, 0xf2b630ff, true, true}};
const double cu_path[CU_PATH][2] = {{-38, -8}, {-20, -8}, {-20, 10}, {-6, 10}, {-6, -12}, {8, -12}, {8, 6}, {20, 6}, {20, -4}, {37, -4}};
static struct { double ax, az, len, dx, dz, s; } seg[CU_PATH - 1];
static double plen;
double cu_base_d;

static double rnd(double a, double b) { return a + cu_random() * (b - a); }
static double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static double hyp(double a, double b) { return sqrt(a * a + b * b); }
static void road(void) {
  if (plen) return;
  for (int i = 0; i < CU_PATH - 1; i++) {
    const double ax = cu_path[i][0], az = cu_path[i][1], bx = cu_path[i + 1][0], bz = cu_path[i + 1][1], len = hyp(bx - ax, bz - az);
    seg[i].ax = ax; seg[i].az = az; seg[i].len = len; seg[i].dx = (bx - ax) / len; seg[i].dz = (bz - az) / len; seg[i].s = plen; plen += len;
  }
  cu_base_d = plen - 4;
}
void cu_pos(double d, double *x, double *z, double *dx, double *dz) {
  road();
  d = clamp(d, 0, plen);
  for (int i = 0; i < CU_PATH - 1; i++) if (d <= seg[i].s + seg[i].len) { const double t = d - seg[i].s; *x = seg[i].ax + seg[i].dx * t; *z = seg[i].az + seg[i].dz * t; if (dx) *dx = seg[i].dx; if (dz) *dz = seg[i].dz; return; }
}
double cu_path_dist(double x, double z) {
  double best = 1e9;
  road();
  for (int i = 0; i < CU_PATH - 1; i++) { const double t = clamp((x - seg[i].ax) * seg[i].dx + (z - seg[i].az) * seg[i].dz, 0, seg[i].len), h = hyp(seg[i].ax + seg[i].dx * t - x, seg[i].az + seg[i].dz * t - z); if (h < best) best = h; }
  return best;
}
static void fx(int w, double x, double y, double z, double s, unsigned c) { const double a[3] = {x, y, z}; if (cu_fx) cu_fx(w, a, a, s, c); }
static void line(const double *a, double x, double y, double z, double life, unsigned c) { const double b[3] = {x, y, z}; if (cu_fx) cu_fx(CUX_TRACER, a, b, life, c); }
static void snd(const char *n) { if (cu_sound) cu_sound(n); }
static void tell(int w, int n, int f, double x, double z) { if (cu_event) cu_event(w, n, f, x, z); }

int cu_level(int xp) { return 1 + (int)floor(sqrt(xp / 150.0)); }
int cu_level_xp(int l) { return 150 * (l - 1) * (l - 1); }
static void xp(int n) { const int was = cu_level(CG.stats.xp); CG.stats.xp += n; if (cu_level(CG.stats.xp) > was && CG.play) tell(CUE_LEVEL, cu_level(CG.stats.xp), 0, 0, 0); }

// ---------- what fired it ----------
static CuUnit *find(int id) { for (int i = 0; i < CG.units; i++) if (CG.unit[i].id == id) return &CG.unit[i]; return NULL; }
CuUnit *cu_unit(int id) { return find(id); }
static const CuT *src_T(const CuSrc *s) { const CuUnit *u = s->unit ? find(s->unit) : NULL; return u ? &u->T : &s->T; }
static CuSrc src_of(const CuUnit *u) { return (CuSrc){u->id, u->id, u->T}; }
static CuCube *cube_by(int uid) { for (int i = 0; i < CG.cubes; i++) if (CG.cube[i].uid == uid) return &CG.cube[i]; return NULL; }

// ---------- cubes ----------
CuCube *cu_spawn(int k, double mul) {
  const CubeKind *T = &cu_cubes[k];
  static CuCube spare;
  CuCube *c = CG.cubes < CU_CUBES ? &CG.cube[CG.cubes++] : &spare;
  memset(c, 0, sizeof *c);
  c->kind = k; c->s = T->size; c->hp = fmax(1, floor(T->hp * mul + .5));
  c->d = -rnd(0, .5); c->max = c->hp; c->id = ++CG.cube_ids; c->uid = ++CG.uids; c->speed = T->speed * rnd(.95, 1.06); c->phase = cu_random() * 6; c->summon = 4;
  if (T->king && CG.play) { tell(CUE_KING, 0, 0, 0, 0); snd("king"); }
  return c;
}
void cu_drop(CuCube *c) { const int i = c - CG.cube; if (i < 0 || i >= CG.cubes) return; memmove(c, c + 1, (--CG.cubes - i) * sizeof *c); }
static void game_over(void) {
  CG.play = false; CG.over = true; CG.inWave = false; snd("lose");
  tell(CUE_OVER, CG.wave, CG.wave > CG.stats.best, 0, 0);
  if (CG.wave > CG.stats.best) CG.stats.best = CG.wave;
}
static void cubes(double dt) {
  for (int i = CG.cubes - 1; i >= 0; i--) {
    if (i >= CG.cubes) continue;
    CuCube *c = &CG.cube[i];
    const CubeKind *T = &cu_cubes[c->kind];
    const double sp = c->slow > 0 ? c->speed * (c->slowK ? c->slowK : .45) : c->speed;
    c->slow = fmax(0, c->slow - dt); if (c->slow <= 0) c->slowK = 0;
    c->d += sp * dt; c->phase += dt * sp * 2.2;
    if (CG.guest) c->d = fmin(c->d, cu_base_d - .05);
    if (c->d >= cu_base_d) {
      CG.hp = fmax(0, CG.hp - T->dmg); fx(CUX_HURT, c->x, 0, c->z, 0, 0); snd("hurt"); fx(CUX_BURST, c->x, 10, c->z, c->s, T->color); cu_drop(c);
      if (CG.hp <= 0) { game_over(); return; }
      continue;
    }
    double dx, dz;
    cu_pos(fmax(0, c->d), &c->x, &c->z, &dx, &dz);
    c->ry = atan2(dx, dz);
    if (T->king && c->d > 1 && !CG.guest) {
      c->summon -= dt;
      if (c->summon <= 0) {
        c->summon = 6; fx(CUX_FLASH, c->x, c->s, c->z, 3, 0xffd34dff); snd("summon");
        const double d = c->d, s = c->s;
        for (int j = 0; j < 5; j++) { CuCube *r = cu_spawn(CUBE_RED, CG.hpMul); r->d = fmin(cu_base_d - 2, d + s * .5 + 1.4 + j * 1.5); cu_pos(r->d, &r->x, &r->z, NULL, NULL); fx(CUX_PUFF, r->x, 0, r->z, 0, 0); }
      }
    }
  }
}
// true if that was the end of it: it's gone from the list, and the ones after it have moved up
static bool hit(CuCube *c, double n, int owner) {
  if (c->hp <= 0 || CG.guest) return false;
  c->hp -= n;
  if (c->hp > 0) return false;
  const CubeKind *T = &cu_cubes[c->kind];
  fx(CUX_BURST, c->x, 14, c->z, c->s, T->color);
  if (CG.play) { CG.kills++; CG.stats.kills++; xp(T->xp); }
  CuUnit *u = owner ? find(owner) : NULL;
  if (u) u->kills++;
  snd("pop"); cu_drop(c);
  return true;
}

// ---------- the squad ----------
#define BIG(k) ((k) == CU_DEPOT || (k) == CU_FARM)
int cu_farms(char o) { int n = 0; for (int i = 0; i < CG.units; i++) if (CG.unit[i].kind == CU_FARM && (!o || CG.unit[i].o == o)) n++; return n; }
bool cu_can_place(int kind, double x, double z) {
  if (fabs(x) > CU_FW / 2 - 1.2 || fabs(z) > CU_FH / 2 - 1.2) return false;
  if (cu_path_dist(x, z) < CU_PW / 2 + 1.5) return false;
  if (hyp(x - 33.5, z - cu_path[CU_PATH - 1][1]) < 8 || x < -29) return false;
  for (int i = 0; i < CG.units; i++) { const CuUnit *t = &CG.unit[i]; if (hyp(t->x - x, t->z - z) < (BIG(t->kind) || BIG(kind) ? 3.6 : 2.6)) return false; }
  for (int i = 0; i < CG.nobst; i++) if (hyp(CG.obst[i].x - x, CG.obst[i].z - z) < CG.obst[i].r + .9) return false;
  return true;
}
CuUnit *cu_make(int k, double x, double z) {
  static CuUnit spare;
  CuUnit *t = CG.units < CU_UNITS ? &CG.unit[CG.units++] : &spare;
  memset(t, 0, sizeof *t);
  t->kind = k; t->body = cu_kinds[k].body; t->T = cu_kinds[k].T; t->x = x; t->z = z; t->cd = k == CU_DEPOT ? 1.5 : .2; t->spent = cu_kinds[k].price; t->id = ++CG.ids;
  t->aim = atan2(-x, -z); t->skin = t->id * 7 % 4;
  return t;
}
CuUnit *cu_place(int k, double x, double z) {
  const int price = cu_kinds[k].price;
  if (CG.units >= CU_UNITS || CG.coins < price || !cu_can_place(k, x, z) || (k == CU_FARM && cu_farms(CG.mode == CUM_COOP ? 'h' : 0) >= CU_FARMS)) return NULL;
  CG.coins -= price; CG.stats.towers++;
  CuUnit *t = cu_make(k, x, z);
  if (CG.mode == CUM_COOP) t->o = 'h';
  fx(CUX_PUFF, x, 0, z, 0, 0); snd("place");
  return t;
}
int cu_refund(const CuUnit *u) { return (int)floor(u->spent * .7); }
void cu_remove(CuUnit *u) {
  const int i = u - CG.unit, id = u->id;
  #define KEEP(list, n) for (int k = 0; k < n; k++) if (list[k].src.unit == id) { list[k].src.T = u->T; list[k].src.unit = 0; }
  KEEP(CG.bomb, CG.bombs) KEEP(CG.shot, CG.shots) KEEP(CG.tank, CG.tanks)
  memmove(u, u + 1, (--CG.units - i) * sizeof *u);
}
bool cu_upgradable(const CuUnit *u, char p) { return u->lvl < 3 && (!u->path || u->path == p); }
void cu_apply_upgrade(CuUnit *u, char p) {
  const CuLevel *l = &cu_kinds[u->kind].path[p == 'B'].lv[u->lvl];
  for (int i = 0; i < 3; i++) {
    double *f = &u->T.f[l->step[i].field], v = l->step[i].v;
    switch (l->step[i].op) {
      case CU_MUL: *f *= v; break;
      case CU_ADD: *f += v; break;
      case CU_SET: *f = v; break;
      case CU_ROUND: *f = floor(*f * v + .5); break;
      case CU_COLDER: *f = fmin(*f ? *f : .45, v); break;
      case CU_WIDER: *f = fmin(1.4, *f * v); break;
    }
  }
  u->spent += cu_kinds[u->kind].cost[u->lvl]; u->path = p; u->lvl++;
}
void cu_muzzle_at(const CuUnit *u, double o[3]) {
  const float *m = cu_muzzle[u->body];
  const double s = sin(u->aim), c = cos(u->aim);
  o[0] = u->x + 1.6 * (m[0] * c + m[2] * s); o[1] = 1.6 * m[1]; o[2] = u->z + 1.6 * (-m[0] * s + m[2] * c - u->kick * .12);
}
static bool alive(const CuCube *c) { return c->d >= .5 && c->hp > 0; }
// in reach? A Wii takes its time over square roots, so only when it's too close to call
static bool near_(double dx, double dz, double r) { const double d = dx * dx + dz * dz, q = r * r; return d < q * .999999 || (d <= q * 1.000001 && sqrt(d) <= r); }
static bool reach(const CuCube *c, const CuUnit *t) { return near_(c->x - t->x, c->z - t->z, t->T.range); }
static CuCube *target(const CuUnit *t) { CuCube *best = NULL; double bd = -1; for (int i = 0; i < CG.cubes; i++) { CuCube *c = &CG.cube[i]; if (c->d <= bd || !alive(c) || !reach(c, t)) continue;  if (c->d > bd) { bd = c->d; best = c; } } return best; }
// the n furthest along the road, in order; on a tie, the older first
static int targets(const CuUnit *t, int n, int *uid) {
  double last = 1e18; int lasti = -1, k = 0;
  while (k < n) {
    int b = -1;
    for (int i = 0; i < CG.cubes; i++) { const CuCube *c = &CG.cube[i]; if (!alive(c) || !reach(c, t)) continue; if (c->d > last || (c->d == last && i <= lasti)) continue; if (b < 0 || c->d > CG.cube[b].d) b = i; }
    if (b < 0) break;
    last = CG.cube[b].d; lasti = b; uid[k++] = CG.cube[b].uid;
  }
  return k;
}
static void throw_bomb(double x, double y, double z, double tx, double ty, double tz, double dur, CuSrc src) { if (CG.bombs < CU_BOMBS) CG.bomb[CG.bombs++] = (CuBomb){x, y, z, x, y, z, tx, ty, tz, 0, dur, src}; }
static void shoot(bool rocket, const double *v, const CuCube *c, const CuUnit *t, double dur) { if (CG.shots < CU_SHOTS) CG.shot[CG.shots++] = (CuShot){rocket, v[0], v[1], v[2], v[0], v[1], v[2], c->x, c->s * .5, c->z, 0, dur, 0, 0, 1, c->uid, src_of(t)}; }
static void explode(double x, double y, double z, const CuSrc *src) {
  const CuT T = *src_T(src);
  const int owner = src->owner;
  snd("boom"); fx(CUX_BOOM, x, y, z, 0, 0);
  for (int i = 0; i < CG.cubes;) { CuCube *c = &CG.cube[i]; if (!(hyp(c->x - x, c->z - z) < T.splash && hit(c, T.dmg, owner))) i++; }
  if (T.cluster) {
    CuSrc sub = {0, owner, T};
    const int n = T.cluster;
    sub.T.dmg = T.dmg * .5; sub.T.splash = T.splash * .6; sub.T.cluster = 0;
    for (int i = 0; i < n; i++) { const double a = i / T.cluster * M_PI * 2 + rnd(0, 1); throw_bomb(x, .4, z, x + cos(a) * 2.2, .2, z + sin(a) * 2.2, .35, sub); }
  }
}
static void spray(CuUnit *t, double extra, bool all) {          // everything in a cone in front
  const double fx0 = sin(t->aim), fz0 = cos(t->aim), edge = cos(t->T.cone);
  for (int i = 0; i < CG.cubes;) {
    CuCube *c = &CG.cube[i];
    const double dx = c->x - t->x, dz = c->z - t->z;
    if (!near_(dx, dz, t->T.range + c->s * extra)) { i++; continue; }
    const double d = hyp(dx, dz);
    if ((!all && !alive(c)) || d > t->T.range + c->s * extra || d < .01 || (dx * fx0 + dz * fz0) / d < edge || !hit(c, t->T.dmg, t->id)) i++;
  }
}
static void spawn_tank(const CuUnit *t) { if (CG.tanks < CU_TANKS) { CuTank *k = &CG.tank[CG.tanks++]; *k = (CuTank){.src = src_of(t), .d = cu_base_d - .5, .hp = t->T.tankHp, .cd = .6, .speed = t->T.tankSpeed}; } snd("tank"); }
static void squad(double dt) {
  enum { GUNNER, ARCHER, BOMBER, SNIPER, FREEZER, ROCKETEER, FLAMER, SHOTGUNNER, COMMANDO };
  for (int i = 0; i < CG.units; i++) {
    CuUnit *t = &CG.unit[i];
    t->cd -= dt; t->kick = fmax(0, t->kick - dt * 6);
    if (t->kind == CU_DEPOT) { int n = 0; for (int k = 0; k < CG.tanks; k++) if (CG.tank[k].src.unit == t->id) n++; if (CG.inWave && t->cd <= 0 && n < t->T.maxTanks) { t->cd = t->T.rate; spawn_tank(t); } continue; }
    if (t->kind == CU_FARM) continue;
    CuCube *best = target(t);
    if (t->body == COMMANDO) { t->spinV += ((best ? 30 : 0) - t->spinV) * fmin(1, dt * 3); t->spin = fmod(t->spin + t->spinV * dt, 2 * M_PI); }
    if (!best) { if (t->cd < 0) t->cd = 0; continue; }
    const double want = atan2(best->x - t->x, best->z - t->z);
    double da = want - t->aim; da = atan2(sin(da), cos(da)); t->aim += da * fmin(1, dt * 14);
    if (t->cd > 0 || fabs(da) > .5) continue;
    if (t->body == COMMANDO && t->spinV < 18) { t->cd = fmax(t->cd, 0); continue; }
    const double shots = t->body == COMMANDO ? fmin(4, floor(-t->cd / t->T.rate) + 1) : 1;
    t->cd = fmax(t->cd, -t->T.rate) + t->T.rate * shots;
    double v[3]; cu_muzzle_at(t, v);
    const double bx = best->x, by = best->s * .55, bz = best->z;
    if (t->body == FLAMER) { const double w[3] = {t->aim, 0, 0}; if (cu_fx) cu_fx(CUX_FIRE, v, w, 0, 0); spray(t, 0, true); snd("flamer"); continue; }
    t->kick = 1;
    int list[8] = {best->uid}, n = 1;
    if (t->T.multi && (t->body == ARCHER || t->body == ROCKETEER)) n = targets(t, t->T.multi > 8 ? 8 : t->T.multi, list);
    switch (t->body) {
      case BOMBER: { double x, z; cu_pos(best->d + best->speed * .55, &x, &z, NULL, NULL); throw_bomb(v[0], v[1], v[2], x, .2, z, .55, src_of(t)); snd("bomber"); break; }
      case ARCHER: for (int k = 0; k < n; k++) shoot(false, v, cube_by(list[k]), t, .28); snd("archer"); break;
      case ROCKETEER: for (int k = 0; k < n; k++) shoot(true, v, cube_by(list[k]), t, .8); fx(CUX_FLASH, v[0], v[1], v[2], .9, 0xffb347ff); snd("rocketeer"); break;
      case SHOTGUNNER: { const double w[3] = {t->aim, t->T.cone, t->T.range}; fx(CUX_FLASH, v[0], v[1], v[2], 1.4, 0xffd38aff); if (cu_fx) cu_fx(CUX_PELLETS, v, w, 0, 0); spray(t, .5, false); snd("shotgun"); break; }
      case COMMANDO: {
        line(v, bx, by, bz, .04, 0xffd38aff); fx(CUX_FLASH, v[0], v[1], v[2], .7, 0xffc46bff);
        const int uid = best->uid; hit(best, t->T.dmg * shots, t->id); snd("commando");
        if (cu_random() < (t->T.spread ? t->T.spread : .4)) for (int k = 0; k < CG.cubes; k++) { CuCube *o = &CG.cube[k]; if (o->uid != uid && o->hp > 0 && o->d > .5 && hyp(o->x - bx, o->z - bz) < 2.5) { hit(o, t->T.dmg * shots, t->id); break; } }
        break; }
      case FREEZER:
        fx(CUX_FROST, t->x, .25, t->z, t->T.range, 0); fx(CUX_FLASH, v[0], v[1], v[2], 1.2, 0x9be7ffff); snd("freezer");
        for (int k = 0; k < CG.cubes;) { CuCube *c = &CG.cube[k]; if (reach(c, t)) { c->slow = fmax(c->slow, t->T.slow); c->slowK = fmin(c->slowK ? c->slowK : .45, t->T.slowK ? t->T.slowK : .45); if (hit(c, t->T.dmg, t->id)) continue; } k++; }
        break;
      default: {
        const bool sn = t->body == SNIPER;
        line(v, bx, by, bz, sn ? .12 : .05, sn ? 0xbfe3ffff : 0xffe2a0ff); fx(CUX_FLASH, v[0], v[1], v[2], sn ? 1.1 : .6, 0xffd27aff);
        const int uid = best->uid; const double bd = best->d;
        hit(best, t->T.dmg, t->id);
        if (t->T.extra) {                                        // and the ones next to it
          struct { int uid; double g; } near[8]; int m = 0; const int most = t->T.extra;
          for (int k = 0; k < CG.cubes; k++) {
            const CuCube *c = &CG.cube[k]; const double g = fabs(c->d - bd);
            if (c->uid == uid || c->hp <= 0 || !(c->d > .5) || !(hyp(c->x - bx, c->z - bz) < 3.2)) continue;
            int at = m; while (at > 0 && near[at - 1].g > g) at--;
            if (at >= most) continue;
            if (m < most) m++;
            for (int q = m - 1; q > at; q--) near[q] = near[q - 1];
            near[at].uid = c->uid; near[at].g = g;
          }
          for (int k = 0; k < m; k++) { CuCube *c = cube_by(near[k].uid); if (c) { line(v, c->x, c->s * .55, c->z, .08, 0xbfe3ffff); hit(c, t->T.dmg, t->id); } }
        }
        snd(sn ? "sniper" : "gunner"); }
    }
  }
}
static void bombs(double dt) {
  for (int i = CG.bombs - 1; i >= 0; i--) {
    CuBomb *b = &CG.bomb[i];
    b->t += dt; const double k = fmin(1, b->t / b->dur);
    b->x = b->fx + (b->tx - b->fx) * k; b->y = b->fy + (b->ty - b->fy) * k + sin(k * M_PI) * 3.2; b->z = b->fz + (b->tz - b->fz) * k;
    if (k >= 1) { const CuBomb was = *b; memmove(b, b + 1, (--CG.bombs - i) * sizeof *b); explode(was.tx, was.ty, was.tz, &was.src); }
  }
}
static void shots(double dt) {
  for (int i = CG.shots - 1; i >= 0; i--) {
    CuShot *s = &CG.shot[i];
    s->t += dt; const double k = fmin(1, s->t / s->dur);
    CuCube *c = cube_by(s->target);
    if (c && c->hp > 0) { s->lx = c->x; s->ly = c->s * .5; s->lz = c->z; }
    const double px = s->x, py = s->y, pz = s->z;
    s->x = s->fx + (s->lx - s->fx) * k; s->y = s->fy + (s->ly - s->fy) * k + sin(k * M_PI) * (s->rocket ? .6 : 1.2); s->z = s->fz + (s->lz - s->fz) * k;
    const double dx = s->x - px, dy = s->y - py, dz = s->z - pz;
    if (dx * dx + dy * dy + dz * dz > 1e-6) { s->dx = dx; s->dy = dy; s->dz = dz; }
    if (s->rocket) fx(CUX_TRAIL, s->x, s->y, s->z, 0, 0);
    if (k >= 1) {
      const CuShot was = *s; memmove(s, s + 1, (--CG.shots - i) * sizeof *s);
      if (was.rocket) explode(was.lx, .2, was.lz, &was.src); else if (c && c->hp > 0) hit(c, src_T(&was.src)->dmg, was.src.owner);
    }
  }
}
static void tanks(double dt) {
  for (int i = CG.tanks - 1; i >= 0; i--) {
    CuTank *k = &CG.tank[i];
    const double power = src_T(&k->src)->tankDmg;
    CuCube *block = NULL;
    for (int j = 0; j < CG.cubes; j++) { CuCube *c = &CG.cube[j]; if (c->hp <= 0 || c->d < .3) continue; const double gap = k->d - c->d; if (gap > -.5 && gap < c->s * .5 + 1.25) { block = c; break; } }
    if (!block) k->d -= k->speed * dt;
    else {
      block->d = fmin(block->d, k->d - (block->s * .5 + 1.2)); k->hitCd -= dt;
      if (k->hitCd <= 0) { k->hitCd = .6; k->hp -= cu_cubes[block->kind].dmg * 2; hit(block, .75 * power, k->src.owner); fx(CUX_BURST, k->x, 3, k->z, .6, 0x6b7d44ff); }
    }
    double dx, dz;
    cu_pos(k->d, &k->x, &k->z, &dx, &dz); k->ry = atan2(-dx, -dz);
    k->cd -= dt;
    if (k->cd <= 0) {
      CuCube *t = NULL; double bd = 1e9;
      for (int j = 0; j < CG.cubes; j++) { CuCube *c = &CG.cube[j]; if (!alive(c)) continue; const double dd = k->d - c->d; if (dd > -2 && dd < 8 && dd < bd) { bd = dd; t = c; } }
      if (t) { const double m[3] = {k->x + sin(k->ry) * 1.3, .84, k->z + cos(k->ry) * 1.3}; k->cd = 1.1; line(m, t->x, t->s * .5, t->z, .06, 0xfff1a8ff); fx(CUX_FLASH, m[0], m[1], m[2], .9, 0xffd27aff); hit(t, power, k->src.owner); snd("tank"); }
    }
    const bool dead = k->hp <= 0;
    if (dead) { fx(CUX_BURST, k->x, 12, k->z, 1, 0x5b6b3aff); fx(CUX_FLASH, k->x, 1, k->z, 2, 0xff9a3cff); snd("boom"); }
    if (dead || k->d <= 1) memmove(k, k + 1, (--CG.tanks - i) * sizeof *k);
  }
}

// ---------- waves ----------
static double wave_dice(uint32_t *a) { *a += 0x6D2B79F5u; uint32_t t = (*a ^ *a >> 15) * (1 | *a); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0; }
void cu_start_wave(void) {
  if (CG.inWave || !CG.play || CG.guest) return;
  CG.wave++; CG.inWave = true;
  const int w = CG.wave, n = 6 + w * 3;
  uint32_t seed = (uint32_t)CG.seed + (uint32_t)w * 9973u;
  CG.nq = 0;
  for (int i = 0; i < n && CG.nq < CU_QUEUE - 60; i++) { const double r = CG.mode == CUM_VS ? wave_dice(&seed) : cu_random(); CG.q[CG.nq++] = w >= 6 && r < fmin(.28, .06 + (w - 6) * .02) ? CUBE_PURPLE : w >= 3 && r < .42 ? CUBE_GREEN : CUBE_RED; }
  if (w % 5 == 0) for (int i = 0; i < w / 5 && CG.nq < CU_QUEUE - 1; i++) CG.q[CG.nq++] = CUBE_PURPLE;
  if (w >= 15 && w % 5 == 0) { const int at = CG.nq / 2; memmove(CG.q + at + 1, CG.q + at, CG.nq - at); CG.q[at] = CUBE_KING; CG.nq++; }
  CG.hpMul = 1 + .09 * (w - 1) + fmax(0, w - 15) * .05; if (CG.mode == CUM_COOP) CG.hpMul *= 1.5;
  CG.spawnT = 0; tell(CUE_WAVE, w, CG.nq, 0, 0); snd("wave");
}
static void waves(double dt) {
  if (CG.guest) return;
  const bool vs = CG.mode == CUM_VS;
  if (!CG.inWave) { if ((CG.autoWave || vs) && CG.wave > 0) { CG.autoT -= dt; if (CG.autoT <= 0) cu_start_wave(); } return; }
  CG.spawnT -= dt;
  if (CG.nq && CG.spawnT <= 0) { const int k = CG.q[0]; memmove(CG.q, CG.q + 1, --CG.nq); cu_spawn(k, CG.hpMul); CG.spawnT = fmax(.3, .95 - CG.wave * .03) * rnd(.8, 1.2); }
  if (!CG.nq && !CG.cubes) {
    CG.inWave = false;
    const int bonus = 15 + CG.wave * 2;
    CG.coins += bonus; CG.runCoins += bonus; tell(CUE_COINS, bonus, 0, 33.5, cu_path[CU_PATH - 1][1]); CG.stats.waves++; xp(20 + CG.wave * 5);
    int farm = 0;
    for (int i = 0; i < CG.units; i++) {
      CuUnit *t = &CG.unit[i];
      if (t->kind != CU_FARM) continue;
      const int n = t->T.income + (t->T.interest ? fmin(t->T.intMax, floor((t->o == 'g' ? CG.gc : CG.coins) * t->T.interest)) : 0);
      if (t->o == 'g') CG.gc += n; else farm += n;
      t->earned += n; tell(CUE_COINS, n, 1, t->x, t->z);
    }
    CG.coins += farm; CG.runCoins += farm;
    if (CG.wave > CG.stats.best) CG.stats.best = CG.wave;
    CG.autoT = vs ? 8 : 3; snd("cleared"); tell(CUE_CLEARED, bonus, farm, 0, 0);
  }
}
void cu_step(double dt, double real) {
  CG.runTime += real;
  waves(dt); cubes(dt);
  if (CG.play) { squad(dt); bombs(dt); shots(dt); tanks(dt); }
}
void cu_demo(double dt) {
  static double t;
  t -= dt;
  if (t <= 0 && CG.cubes < 14) { static const int k[4] = {CUBE_RED, CUBE_RED, CUBE_GREEN, CUBE_PURPLE}; cu_spawn(k[(int)(cu_random() * 4)], 1); t = 1.1; }
  for (int i = CG.cubes - 1; i >= 0; i--) if (CG.cube[i].d > cu_base_d - 1) cu_drop(&CG.cube[i]);
  cubes(dt); CG.hp = 100; squad(dt); bombs(dt); shots(dt);
}
void cu_demo_squad(void) { static const struct { int k; double x, z; } D[5] = {{CU_GUNNER, -13, 2}, {CU_BOMBER, 1, -3}, {CU_FREEZER, 14, 1}, {CU_ARCHER, -27, 2}, {CU_ROCKETEER, 14, -8}}; for (int i = 0; i < 5; i++) cu_make(D[i].k, D[i].x, D[i].z); }
void cu_reset(void) {
  road();
  CG.units = CG.cubes = CG.bombs = CG.shots = CG.tanks = CG.nq = 0;
  CG.coins = CG.gc = 100; CG.hp = 100; CG.wave = CG.kills = CG.runCoins = 0; CG.runTime = 0; CG.inWave = CG.over = CG.play = false; CG.autoT = CG.spawnT = 0; CG.hpMul = 1;
}
