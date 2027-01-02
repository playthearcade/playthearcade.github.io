// Card Royale's battle and its computer player, number for number as on the website (20-sim.js there). tests/cr_test.cjs plays
// both side by side. Built with -ffp-contract=off, so sums come out the same.
#include "crsim.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define D(ix) cr_def(ix)
static const double BR[2] = { 3.5, 14.5 };
#define W ((double)CR_W)
#define H ((double)CR_H)
#define MID ((double)CR_MID)
static inline double mn(double a, double b) { return a < b ? a : b; }
static inline double mx(double a, double b) { return a > b ? a : b; }

CrRng cr_seed(u32 seed) { return seed ? seed : 0x9e3779b9u; }
double cr_rnd(CrRng *r) { u32 s = *r; s ^= s << 13; s ^= (u32)((s32)s >> 17); s ^= s << 5; *r = s; return s / 4294967296.0; }
void cr_shuffle(u8 *a, int n, CrRng *r) { for (int i = n - 1; i > 0; i--) { int j = (int)(cr_rnd(r) * (i + 1)); u8 t = a[i]; a[i] = a[j]; a[j] = t; } }
double cr_hyp(double x, double y) {       // Math.hypot as browsers work it out, so distances are the same to the last digit
  double a = fabs(x), b = fabs(y), m = mx(a, b); if (m == 0) return 0;
  double n = a / m, sum = n * n, c = 0;
  n = b / m; double s = n * n - c, p = sum + s; sum = p;
  return sqrt(sum) * m;
}
#define hyp cr_hyp
int cr_arena(int tr) { int a = 0; for (int i = 0; i < CR_ARENAS; i++) if (tr >= crArenas[i].tr) a = i; return a; }
int cr_card(const char *id) { for (int i = 0; i < CR_CARDS + CR_TOKENS; i++) if (!strcmp(crDefs[i].id, id)) return crDefs[i].ix; return -1; }

// ---- who is out there ----
CrEnt *cr_ent(CrBattle *B, int id) {
  if (!id) return NULL;
  int i = B->byid[id & 1023]; if (i >= 0 && B->pool[i].id == id) return &B->pool[i];
  for (i = 0; i < B->n; i++) if (B->ents[i]->id == id) return B->ents[i];
  return NULL;
}
static CrEnt *fresh(CrBattle *B) {
  CrEnt *e = B->nfree && B->n < CR_ENTS ? B->freed[--B->nfree] : &B->spare;
  memset(e, 0, sizeof *e); e->id = B->nid++;
  if (e != &B->spare) { B->ents[B->n++] = e; B->byid[e->id & 1023] = e - B->pool; }
  return e;
}
static void drop(CrBattle *B, CrEnt *e) { if (B->byid[e->id & 1023] == e - B->pool) B->byid[e->id & 1023] = -1; e->id = 0; B->freed[B->nfree++] = e; }
static CrEv *emit(CrBattle *B, CrEvType t) { static CrEv none; CrEv *v = B->nev < CR_EVS ? &B->ev[B->nev++] : &none; memset(v, 0, sizeof *v); v->e = t; return v; }
static void emit_at(CrBattle *B, CrEvType t, double x, double y, double r, const char *k) { CrEv *v = emit(B, t); v->x = x; v->y = y; v->r = r; v->k = k; }

static void add_towers(CrBattle *B, int side, int kl, double mul) {
  const CrTower *T = &crTowers[kl < 15 ? kl : 15];
  static const double at[3][2] = { { 3.5, 25.5 }, { 14.5, 25.5 }, { 9, 28.5 } };
  for (int i = 0; i < 3; i++) {
    bool king = i == 2; CrEnt *e = fresh(B);
    e->k = 't'; e->c = king ? CR_KING : CR_PRINCESS; e->lane = king ? 255 : side ? 1 - i : i; e->side = side; e->tgt = TG_AG;
    e->x = e->px = side ? W - at[i][0] : at[i][0]; e->y = e->py = side ? H - at[i][1] : at[i][1]; e->r = king ? 1.9 : 1.45;
    e->hp = e->mhp = floor((king ? T->khp : T->php) * mul + 0.5); e->dmg = king ? T->kdmg : T->pdmg;
    e->hs = king ? 1 : 0.8; e->rng = king ? 7 : 7.5; e->active = !king; e->lv = kl;
  }
}
static CrEnt *add_ent(CrBattle *B, int c, int side, double x, double y, int lv, double dep) {
  const CrDef *d = D(c); double m = crLvMult[lv]; CrEnt *e = fresh(B);
  e->c = c; e->side = side; e->x = e->px = x; e->y = e->py = y; e->k = d->type == CT_BUILDING ? 'b' : 'u'; e->lv = lv; e->lane = 0;
  e->hp = e->mhp = d->hp * m; e->dmg = d->dmg * m; e->r = d->r ? d->r : 0.45; e->air = d->air; e->tgt = d->tgt; e->spd = d->spd;
  e->rng = d->rng ? d->rng : 0.8; e->sight = d->sight ? d->sight : 5.5; e->hs = d->hs ? d->hs : 1; e->dep = dep; e->life = d->life;
  e->spawnT = d->spawnC >= 0 ? d->spawnFirst : 0; e->fy = side ? 1 : -1;
  return e;
}
static int formation(int n, double sp, double o[16][2]) {
  if (n <= 1) { o[0][0] = o[0][1] = 0; return 1; }
  if (n == 2) { o[0][0] = -sp * 0.7; o[1][0] = sp * 0.7; o[0][1] = o[1][1] = 0; return 2; }
  if (n >= 12) {
    o[0][0] = o[0][1] = 0;
    for (int i = 0; i < n - 1; i++) for (int k = 0; k < 2; k++) o[i + 1][k] = i < 6 ? crForm[n][i][k] * sp * 0.5 : crForm[n][i][k] * sp;
    return n;
  }
  for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) o[i][k] = crForm[n][i][k] * sp * 0.75;
  return n;
}
static void side_init(CrBattle *B, CrSide *s, const CrWho *w) {
  u8 o[8]; memcpy(o, w->deck, 8); cr_shuffle(o, 8, &B->rng);
  memset(s, 0, sizeof *s); s->name = w->name; s->kl = w->kl ? w->kl : 1;
  for (int i = 0; i < CR_CARDS; i++) s->lv[i] = w->lv[i] > CR_MAXLV ? CR_MAXLV : w->lv[i] ? w->lv[i] : 1;
  for (int i = 0; i < 4; i++) { s->hand[i] = o[i]; s->queue[i] = o[4 + i]; }
}
void cr_new(CrBattle *B, const CrWho *p0, const CrWho *p1, u32 seed, double elx, double start, const CrWho *mates) {
  memset(B, 0, sizeof *B);
  for (int i = CR_ENTS - 1; i >= 0; i--) B->freed[B->nfree++] = &B->pool[i];
  for (int i = 0; i < 1024; i++) B->byid[i] = -1;
  B->clock = 180; B->nid = 1; B->rng = cr_seed(seed ? seed : 1); B->rate = elx ? elx : 1; B->start = start; B->elx[0] = B->elx[1] = start; B->duo = mates != NULL;
  for (int s = 0; s < 2; s++) {
    const CrWho *p = s ? p1 : p0; side_init(B, &B->P[s], p);
    int kl = B->P[s].kl; if (mates) kl = (int)floor((kl + (mates[s].kl ? mates[s].kl : 1)) / 2.0 + 0.5);
    add_towers(B, s, kl, mates ? 1.25 : 1);
  }
  if (mates) { for (int s = 0; s < 2; s++) side_init(B, &B->P2[s], &mates[s]); B->elx2[0] = B->elx2[1] = start; }
}

// ---- putting cards down ----
static int lane_of(double x) { return x < W / 2 ? 0 : 1; }
bool cr_princess(const CrBattle *B, int side, int lane) {
  for (int i = 0; i < B->n; i++) { const CrEnt *e = B->ents[i]; if (e->k == 't' && e->side == side && e->c == CR_PRINCESS && e->lane == lane && e->hp > 0) return true; }
  return false;
}
bool cr_can(const CrBattle *B, int side, int c, double x, double y) {
  const CrDef *d = D(c);
  if (x < 0.4 || x > W - 0.4 || y < 0.4 || y > H - 0.4) return false;
  if (d->type == CT_SPELL) return true;
  if (d->anywhere) {
    if (y > CR_RY0 - 0.3 && y < CR_RY1 + 0.3) return false;
    for (int i = 0; i < B->n; i++) { const CrEnt *e = B->ents[i]; if (e->k == 't' && e->hp > 0 && hyp(e->x - x, e->y - y) < e->r) return false; }
    return true;
  }
  bool ok = side == 0 ? y >= CR_RY1 + 0.5 : y <= CR_RY0 - 0.5;
  if (!ok && !cr_princess(B, 1 - side, lane_of(x))) ok = side == 0 ? y >= 11 : y <= H - 11;
  if (ok && d->type == CT_BUILDING)
    for (int i = 0; i < B->n; i++) { const CrEnt *e = B->ents[i]; if ((e->k == 't' || e->k == 'b') && e->hp > 0 && hyp(e->x - x, e->y - y) < e->r + d->r * 0.8) return false; }
  return ok;
}
static CrEnt *king(CrBattle *B, int side) { for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->k == 't' && e->side == side && e->c == CR_KING) return e; } return NULL; }
static void cast(CrBattle *B, int side, const CrDef *d, double x, double y, int lv) {
  double m = crLvMult[lv]; CrEnt *k = king(B, side); double kx = k ? k->x : 9, ky = k ? k->y : side ? 3.5 : 28.5;
  CrEnt *s = fresh(B);
  s->k = 's'; s->c = d->ix; s->side = side; s->x = s->px = x; s->y = s->py = y; s->lv = lv; s->hp = 1;
  s->delay = d->sp.fly ? mx(0.35, hyp(kx - x, ky - y) / d->sp.fly) : d->sp.wait ? d->sp.wait : d->sp.bolts ? 0.25 : 0;
  s->dur = d->sp.dur; s->dmg = d->sp.dmg * m; s->dot = d->sp.dot * m;
  if (d->sp.log) { s->delay = 0.15; s->dir = side ? 1 : -1; }
  CrEv *v = emit(B, CE_SPELL); v->s = side; v->c = d->ix; v->x = x; v->y = y; v->d = s->delay; v->tx = kx; v->ty = ky; v->id = s->id;
}
static void seat_in(CrBattle *B, int s) { CrSide t = B->P[s]; B->P2[s].crowns = t.crowns; B->P[s] = B->P2[s]; B->P2[s] = t; double e = B->elx[s]; B->elx[s] = B->elx2[s]; B->elx2[s] = e; B->seat = !B->seat; }
static bool play(CrBattle *B, int side, int c, double x, double y) {
  if (B->phase != CP_PLAY) return false;
  x = floor(x * 100 + 0.5) / 100; y = floor(y * 100 + 0.5) / 100;
  CrSide *P = &B->P[side]; if (c < 0 || c >= CR_CARDS) return false;
  const CrDef *d = D(c); int hi = -1;
  for (int i = 3; i >= 0; i--) if (P->hand[i] == c) hi = i;
  if (hi < 0 || B->elx[side] < d->cost - 1e-6 || !cr_can(B, side, c, x, y)) return false;
  B->elx[side] -= d->cost; P->played++;
  P->hand[hi] = P->queue[0]; memmove(P->queue, P->queue + 1, 3); P->queue[3] = c;
  int lv = P->lv[c];
  if (d->type == CT_SPELL) cast(B, side, d, x, y, lv);
  else {
    const CrDef *u = d->tok >= 0 ? D(d->tok) : d; double o[16][2]; int n = formation(d->count ? d->count : 1, d->spread ? d->spread : 0.7, o);
    double dep = CR_DEPLOY;
    if (d->anywhere) { CrEnt *k = king(B, side); dep = CR_DEPLOY + (k ? hyp(k->x - x, k->y - y) / 7 : 1); }
    for (int i = 0; i < n; i++) { CrEnt *e = add_ent(B, u->ix, side, x + o[i][0], y + (side ? -o[i][1] : o[i][1]), lv, dep); if (d->anywhere) e->tunnel = true; if (u != d) e->owner = c + 1; }
  }
  CrEv *v = emit(B, CE_PLAY); v->s = side; v->c = c; v->x = x; v->y = y; v->tick = B->k; v->q = B->seat;
  return true;
}
bool cr_play(CrBattle *B, int side, int c, double x, double y, int seat) {
  if (seat != 1 || !B->duo || B->seat) return play(B, side, c, x, y);
  seat_in(B, side); bool ok = play(B, side, c, x, y); seat_in(B, side); return ok;
}

// ---- getting hurt ----
static inline bool targetable(const CrEnt *o) { return o->k != 'p' && o->k != 's' && o->hp > 0 && !(o->dep > 0) && !o->jumping; }
static double mass(const CrEnt *e) { double m = D(e->c)->mass; return m ? m : 5; }
static void hurt(CrBattle *B, CrEnt *o, double dmg) {
  if (o->hp <= 0 || dmg <= 0) return;
  o->hp -= dmg;
  if (o->k == 't' && o->c == CR_KING && !o->active) { o->active = true; emit(B, CE_WAKE)->id = o->id; }
  if (o->hp <= 0) o->hp = 0;
}
static void stun_it(CrEnt *o, double t) { if (!t) return; o->stun = mx(o->stun, t); o->atking = o->charging = false; o->run = o->ramp = 0; if (o->k != 't' && !strcmp(D(o->c)->id, "zap_cart")) o->cd = o->hs; }
typedef struct { bool no_air, knock; double tower, stun, freeze, slow, kx, ky, push; bool has_tower; } Hit;
static void splash_at(CrBattle *B, int side, double x, double y, double r, double dmg, const Hit *h) {
  for (int i = 0; i < B->n; i++) {
    CrEnt *o = B->ents[i];
    if (o->side == side || !targetable(o) || (o->air && h->no_air) || hyp(o->x - x, o->y - y) - o->r > r) continue;
    hurt(B, o, dmg * (o->k == 't' && h->has_tower ? h->tower : 1));
    if (h->stun) stun_it(o, h->stun);
    if (h->freeze) { o->frz = mx(o->frz, h->freeze); o->atking = false; }
    if (h->slow) o->slowT = mx(o->slowT, h->slow == 1 ? 2.5 : h->slow);
    if (h->knock && o->k == 'u' && mass(o) < (h->push ? 14 : 10)) {
      double dx = o->x - h->kx, dy = o->y - h->ky, L = hyp(dx, dy);
      if (L < 0.05) { dx = 0; dy = o->side == 0 ? 1 : -1; L = 1; }
      double kd = h->push ? h->push : 0.9; o->x += dx / L * kd; o->y += dy / L * kd; o->atking = o->charging = false; o->run = 0;
    }
  }
}
static int heal_around(CrBattle *B, int side, double x, double y, double r, double amt, double tower, int skip) {
  int n = 0;
  for (int i = 0; i < B->n; i++) {
    CrEnt *o = B->ents[i]; if (o->side != side || o->hp <= 0 || o->id == skip || o->dep > 0) continue;
    double m = o->k == 't' ? tower : o->k == 'u' || o->k == 'b' ? 1 : 0;
    if (!m || o->hp >= o->mhp || hyp(o->x - x, o->y - y) - o->r > r) continue;
    o->hp = mn(o->mhp, o->hp + amt * m); n++;
  }
  return n;
}

// ---- spells ----
static void spell_impact(CrBattle *B, CrEnt *s, const CrDef *d) {
  if (d->sp.spawn >= 0) {
    double o[16][2]; int n = formation(d->sp.n, 0.7, o);
    for (int i = 0; i < n; i++) add_ent(B, d->sp.spawn, s->side, s->x + o[i][0], s->y + o[i][1], s->lv, 0.35);
    emit_at(B, CE_BOOM, s->x, s->y, 1, !strcmp(d->id, "hornet_nest") ? "hive" : "barrel"); return;
  }
  if (d->sp.bolts) {
    CrEnt *c[CR_ENTS]; int n = 0;
    for (int i = 0; i < B->n; i++) {
      CrEnt *o = B->ents[i]; if (o->side == s->side || !targetable(o) || hyp(o->x - s->x, o->y - s->y) - o->r > d->sp.r) continue;
      int j = n++; while (j && c[j - 1]->hp < o->hp) { c[j] = c[j - 1]; j--; } c[j] = o;
    }
    for (int i = 0; i < n && i < d->sp.bolts; i++) { CrEnt *o = c[i]; hurt(B, o, s->dmg * (o->k == 't' ? d->sp.tower : 1)); stun_it(o, d->sp.stun); CrEv *v = emit(B, CE_BOLT); v->x = o->x; v->y = o->y; v->id = o->id; }
    return;
  }
  if (d->sp.dur) return;
  Hit h = { .no_air = d->sp.ground, .has_tower = true, .tower = d->sp.tower, .stun = d->sp.stun, .freeze = d->sp.freeze, .slow = d->sp.slow, .knock = d->sp.knock || d->sp.push, .kx = s->x, .ky = s->y, .push = d->sp.push };
  splash_at(B, s->side, s->x, s->y, d->sp.r, s->dmg, &h);
  emit_at(B, CE_BOOM, s->x, s->y, d->sp.r, d->id);
}
static void upd_spell(CrBattle *B, CrEnt *s, double dt) {
  const CrDef *d = D(s->c);
  if (!s->started) {
    if (s->delay > 0) { s->delay -= dt; if (s->delay > 0) return; }
    s->started = true;
    if (d->sp.log) return;
    spell_impact(B, s, d); if (!s->dur) s->hp = 0;
    return;
  }
  if (d->sp.log) {
    double go = d->sp.spd * dt; s->y += s->dir * go; s->dist += go;
    for (int i = 0; i < B->n; i++) {
      CrEnt *o = B->ents[i]; if (o->side == s->side || !targetable(o) || o->air) continue;
      if (o->logs[0] == s->id || o->logs[1] == s->id || o->logs[2] == s->id || o->logs[3] == s->id) continue;
      if (fabs(o->x - s->x) <= d->sp.w + o->r * 0.5 && fabs(o->y - s->y) <= 0.5 + o->r) {
        memmove(o->logs + 1, o->logs, sizeof(s32) * 3); o->logs[0] = s->id;
        hurt(B, o, s->dmg * (o->k == 't' ? d->sp.tower : 1));
        if (o->k == 'u' && mass(o) < 12) { o->y += s->dir * 1.2; o->atking = false; }
      }
    }
    if (s->dist >= d->sp.len || s->y < 0.5 || s->y > H - 0.5) s->hp = 0;
    return;
  }
  if (s->dur) {
    s->dur -= dt; s->tick -= dt;
    if (s->tick <= 0) {
      s->tick += 1;
      if (d->sp.heal) heal_around(B, s->side, s->x, s->y, d->sp.r, d->sp.heal * crLvMult[s->lv], d->sp.tower, 0);
      else { Hit h = { .has_tower = true, .tower = d->sp.tower, .slow = d->sp.noSlow ? 0 : 1.2 }; splash_at(B, s->side, s->x, s->y, d->sp.r, s->dot, &h); }
    }
    if (s->dur <= 0) s->hp = 0;
  }
}

// ---- who to go for, and how to get there ----
static inline bool can_hit(const CrEnt *e, const CrEnt *o) { return o->side != e->side && targetable(o) && (e->tgt == TG_B ? o->k != 'u' : !(e->tgt == TG_G && o->air)); }
static inline double gap(const CrEnt *e, const CrEnt *o) { return hyp(o->x - e->x, o->y - e->y) - o->r - e->r; }
static inline int side_of(double y) { return y >= MID ? 0 : 1; }
static double path_cost(const CrEnt *e, const CrEnt *o) {
  if (e->air || D(e->c)->jumpRiver || side_of(e->y) == side_of(o->y) || (e->y > CR_RY0 && e->y < CR_RY1)) return hyp(o->x - e->x, o->y - e->y);
  double best = INFINITY;
  for (int b = 0; b < 2; b++) best = mn(best, hyp(BR[b] - e->x, MID - e->y) + hyp(o->x - BR[b], o->y - MID));
  return best;
}
static CrEnt *pick_target(CrBattle *B, CrEnt *e) {
  CrEnt *best = NULL; double bc = INFINITY;
  if (e->tgt == TG_B) {
    for (int i = 0; i < B->n; i++) { CrEnt *o = B->ents[i]; if (!can_hit(e, o)) continue; double c = path_cost(e, o) - o->r; if (c < bc) { bc = c; best = o; } }
    return best;
  }
  double far = e->sight + e->r;
  for (int i = 0; i < B->n; i++) {
    CrEnt *o = B->ents[i]; if (!can_hit(e, o)) continue;
    if (fabs(o->x - e->x) > far + o->r + 0.01 || fabs(o->y - e->y) > far + o->r + 0.01) continue;      // (only to save time)
    double g = gap(e, o); if (g <= e->sight && g < bc) { bc = g; best = o; }
  }
  if (best || e->k == 'b') return best;
  for (int i = 0; i < B->n; i++) { CrEnt *o = B->ents[i]; if (o->k != 't' || !can_hit(e, o)) continue; double c = path_cost(e, o); if (c < bc) { bc = c; best = o; } }
  return best;
}
static inline bool in_range(const CrEnt *e, const CrEnt *o, double extra) { return gap(e, o) <= e->rng + extra + 0.05; }
static double move_toward(CrEnt *e, double tx, double ty, double dist) {
  double gx = tx, gy = ty;
  if (!e->air && !D(e->c)->jumpRiver) {
    bool band = e->y > CR_RY0 - 0.05 && e->y < CR_RY1 + 0.05; int ms = side_of(e->y), ts = side_of(ty);
    if (band) {
      double b = BR[0]; if (fabs(e->x - BR[1]) < fabs(e->x - b)) b = BR[1];
      gx = b;
      if (ts != ms || (ty > CR_RY0 && ty < CR_RY1)) gy = ts == 0 ? CR_RY1 + 0.8 : CR_RY0 - 0.8; else gy = ms == 0 ? CR_RY1 + 0.8 : CR_RY0 - 0.8;
      if (fabs(e->y - MID) < 0.9 && hyp(tx - e->x, ty - e->y) < 1.2) { gx = tx; gy = ty; }
    } else if (ms != ts) {
      double best = BR[0], bc = INFINITY;
      for (int i = 0; i < 2; i++) { double c = hyp(BR[i] - e->x, MID - e->y) + hyp(tx - BR[i], ty - MID); if (c < bc) { bc = c; best = BR[i]; } }
      double entry = ms == 0 ? CR_RY1 + 0.4 : CR_RY0 - 0.4;
      gx = best;
      if (fabs(e->x - best) < CR_HW - e->r * 0.6 && fabs(e->y - entry) < 1.6) gy = ms == 0 ? CR_RY0 - 1 : CR_RY1 + 1; else gy = entry;
    }
  }
  double dx = gx - e->x, dy = gy - e->y, L = hyp(dx, dy); if (L < 1e-4) return 0;
  double s = mn(L, dist); e->x += dx / L * s; e->y += dy / L * s; e->fx = dx / L; e->fy = dy / L;
  return s;
}

// ---- fighting ----
static void shoot(CrBattle *B, CrEnt *e, CrEnt *tg, double dmg, const char *kind, double spd, double splash, bool lob, double slow, double stun) {
  CrEnt *p = fresh(B);
  p->k = 'p'; p->hp = 1; p->side = e->side; p->x = p->px = e->x; p->y = p->py = e->y; p->target = tg->id; p->tx = tg->x; p->ty = tg->y; p->spd = spd; p->dmg = dmg; p->splash = splash; p->kind = kind;
  p->hitAir = e->tgt != TG_G; p->lob = lob; p->slow = slow; p->pstun = stun;
  if (lob) { p->jtot = mx(0.5, hyp(tg->x - e->x, tg->y - e->y) / spd); p->jx0 = e->x; p->jy0 = e->y; }
  CrEv *v = emit(B, CE_PROJ); v->k = kind; v->x = e->x; v->y = e->y; v->tg = tg->id; v->tx = tg->x; v->ty = tg->y; v->r = spd; v->d = lob ? p->jtot : 0; v->id = e->id;
}
static void hit_ev(CrBattle *B, CrEnt *e, CrEnt *tg, const char *k) { CrEv *v = emit(B, CE_HIT); v->id = e->id; v->tg = tg->id; v->k = k; }
static void attack(CrBattle *B, CrEnt *e, const CrDef *d, CrEnt *tg) {
  double dmg = e->dmg;
  if (d->towerPct && tg->k == 't') dmg *= d->towerPct;
  if (e->charging) { dmg *= 2; e->charging = false; e->run = 0; hit_ev(B, e, tg, "charge"); }
  if (d->ramp) {
    if (e->rampTg != tg->id) { e->rampTg = tg->id; e->ramp = 0; }
    e->ramp += e->hs; dmg = e->dmg * (e->ramp < 2 ? 1 : e->ramp < 4 ? 4 : 16);
    CrEv *v = emit(B, CE_BEAM); v->id = e->id; v->tg = tg->id; v->lvl = e->ramp < 2 ? 0 : e->ramp < 4 ? 1 : 2; hurt(B, tg, dmg); return;
  }
  Hit h = { .no_air = e->tgt == TG_G };
  if (d->kamikaze) { h.freeze = d->freezeHit; splash_at(B, e->side, tg->x, tg->y, d->splash, dmg, &h); emit_at(B, CE_BOOM, tg->x, tg->y, d->splash, d->id); e->hp = 0; e->noFx = true; return; }
  if (d->proj) { shoot(B, e, tg, dmg, d->proj, d->projSpd, d->splash, d->lob, d->slowHit ? 2.5 : 0, d->stunHit); if (!d->lob) hit_ev(B, e, tg, "shot"); return; }
  hit_ev(B, e, tg, d->splashSelf ? "spin" : "melee");
  if (d->splash && d->splashSelf) splash_at(B, e->side, e->x, e->y, d->splash + e->r, dmg, &h);
  else if (d->splash) splash_at(B, e->side, tg->x, tg->y, d->splash, dmg, &h);
  else hurt(B, tg, dmg);
  if (d->slowHit) tg->slowT = mx(tg->slowT, 2.5);
  if (d->ramCharge) e->hp = 0;
}
static void upd_proj(CrBattle *B, CrEnt *p, double dt) {
  CrEnt *tg = cr_ent(B, p->target);
  if (p->lob) {
    p->jt += dt; double f = mn(1, p->jt / p->jtot); p->x = p->jx0 + (p->tx - p->jx0) * f; p->y = p->jy0 + (p->ty - p->jy0) * f;
    if (f >= 1) { Hit h = { .no_air = true }; splash_at(B, p->side, p->tx, p->ty, p->splash, p->dmg, &h); emit_at(B, CE_BOOM, p->tx, p->ty, p->splash, p->kind); p->hp = 0; }
    return;
  }
  if (tg && tg->hp > 0) { p->tx = tg->x; p->ty = tg->y; }
  double dx = p->tx - p->x, dy = p->ty - p->y, L = hyp(dx, dy), s = p->spd * dt;
  if (L <= s + 0.15) {
    if (p->splash) { Hit h = { .no_air = !p->hitAir, .slow = p->slow, .stun = p->pstun }; splash_at(B, p->side, p->tx, p->ty, p->splash, p->dmg, &h); emit_at(B, CE_BOOM, p->tx, p->ty, p->splash, p->kind); }
    else if (tg && tg->hp > 0) { hurt(B, tg, p->dmg); if (p->slow) tg->slowT = mx(tg->slowT, p->slow); if (p->pstun) stun_it(tg, p->pstun); }
    p->hp = 0; return;
  }
  p->x += dx / L * s; p->y += dy / L * s;
}
static bool tower_ok(const CrEnt *e, const CrEnt *o) { return o->side != e->side && targetable(o) && o->k != 't' && hyp(o->x - e->x, o->y - e->y) - o->r <= e->rng; }
static void upd_tower(CrBattle *B, CrEnt *e, double dt) {
  if (e->c == CR_KING && !e->active) return;
  if (e->frz > 0) { e->frz -= dt; return; }
  if (e->stun > 0) { e->stun -= dt; return; }
  CrEnt *tg = cr_ent(B, e->target);
  if (!tg || !tower_ok(e, tg)) { tg = NULL; double bd = INFINITY; for (int i = 0; i < B->n; i++) { CrEnt *o = B->ents[i]; if (!tower_ok(e, o)) continue; double g = hyp(o->x - e->x, o->y - e->y); if (g < bd) { bd = g; tg = o; } } }
  e->target = tg ? tg->id : 0;
  if (e->cd > 0) e->cd -= dt;
  if (tg && e->cd <= 0) { e->cd = e->hs; bool k = e->c == CR_KING; shoot(B, e, tg, e->dmg, k ? "ball" : "tarrow", k ? 11 : 14, 0, false, 0, 0); }
}
static void land_hit(CrBattle *B, CrEnt *e, const CrDef *d) { Hit h = { .no_air = true }; splash_at(B, e->side, e->x, e->y, d->landR, d->landDmg * crLvMult[e->lv], &h); emit_at(B, CE_BOOM, e->x, e->y, d->landR, "smash"); }
static void upd_unit(CrBattle *B, CrEnt *e, double dt) {
  const CrDef *d = D(e->c);
  if (e->dep > 0) {
    e->dep -= dt;
    if (e->dep <= 0) { e->tunnel = false; if (d->landDmg) land_hit(B, e, d); else { emit_at(B, CE_LAND, e->x, e->y, e->r, NULL); if (B->nev) B->ev[B->nev - 1].id = e->id; } }
    return;
  }
  e->age += dt;
  if (e->k == 'b' && e->life) { e->hp -= e->mhp / e->life * dt; if (e->hp <= 0) { e->hp = 0; return; } }
  if (e->frz > 0) { e->frz -= dt; return; }
  if (e->stun > 0) { e->stun -= dt; return; }
  double slow = 1; if (e->slowT > 0) { e->slowT -= dt; slow = 0.65; }
  if (e->jumping) {
    e->jt += dt; double f = mn(1, e->jt / e->jtot); e->x = e->jx0 + (e->jx1 - e->jx0) * f; e->y = e->jy0 + (e->jy1 - e->jy0) * f;
    if (f >= 1) { e->jumping = false; land_hit(B, e, d); e->jumpCd = 3; }
    return;
  }
  if (e->jumpCd > 0) e->jumpCd -= dt;
  if (d->spawnC >= 0) {
    e->spawnT -= dt;
    if (e->spawnT <= 0) { e->spawnT = d->spawnEvery; double o[16][2]; int n = formation(d->spawnN, 0.8, o), fy = e->side ? 1 : -1; for (int i = 0; i < n; i++) add_ent(B, d->spawnC, e->side, e->x + o[i][0], e->y + fy * (e->r + 0.4) + o[i][1] * 0.5, e->lv, 0.4); }
  }
  if (d->elixirGen) { e->genT += dt; if (e->genT >= d->elixirGen) { e->genT = 0; B->elx[e->side] = mn(10, B->elx[e->side] + 1); CrEv *v = emit(B, CE_ELX); v->id = e->id; v->s = e->side; v->x = e->x; v->y = e->y; } }
  if (d->healAmt) { e->healT += dt; if (e->healT >= d->healEvery) { e->healT = 0; if (heal_around(B, e->side, e->x, e->y, d->healR, d->healAmt * crLvMult[e->lv], 0, e->id)) emit_at(B, CE_HEAL, e->x, e->y, d->healR, NULL); } }
  if (e->tgt == TG_NONE) return;
  e->rt -= dt;
  CrEnt *tg = cr_ent(B, e->target); if (tg && !can_hit(e, tg)) tg = NULL;
  bool locked = tg && e->atking && in_range(e, tg, 0.5);
  if (!locked && (e->rt <= 0 || !tg)) { tg = pick_target(B, e); e->rt = 0.25; }
  e->target = tg ? tg->id : 0;
  if (!tg) { e->atking = false; return; }
  bool far = d->minRng && hyp(tg->x - e->x, tg->y - e->y) < d->minRng;
  if (in_range(e, tg, 0) && !far) {
    if (!e->atking) { e->atking = true; if (!d->charged) e->cd = mx(e->cd, d->first >= 0 ? d->first : e->hs * 0.4); }
    e->fx = tg->x - e->x; e->fy = tg->y - e->y;
    e->cd -= dt * slow;
    if (e->cd <= 0) { e->cd = e->hs; attack(B, e, d, tg); }
  } else {
    e->atking = false;
    e->cd = mx(0, e->cd - (d->charged ? dt * slow : dt));
    if (d->jump && e->jumpCd <= 0 && !tg->air) {
      double g = hyp(tg->x - e->x, tg->y - e->y);
      if (g > 3.2 && g < 5.2 && side_of(tg->y) == side_of(e->y)) {
        e->jumping = true; e->jt = 0; e->jtot = 0.8; e->jx0 = e->x; e->jy0 = e->y; e->jx1 = tg->x - (tg->x - e->x) / g * (tg->r + e->r); e->jy1 = tg->y - (tg->y - e->y) / g * (tg->r + e->r);
        emit(B, CE_JUMP)->id = e->id; return;
      }
    }
    if (e->spd > 0) {
      double sp = e->spd * slow * (e->charging ? 2 : 1), moved = move_toward(e, tg->x, tg->y, sp * dt);
      if (d->charge || d->ramCharge) { e->run += moved; if (!e->charging && e->run >= 2.5) { e->charging = true; emit(B, CE_CHARGE)->id = e->id; } }
    }
  }
}
static void finish(CrBattle *B, int w) { if (B->phase == CP_END) return; B->phase = CP_END; B->winner = w; B->crowns[0] = B->P[0].crowns; B->crowns[1] = B->P[1].crowns; emit(B, CE_END)->w = w; }
static void die_ev(CrBattle *B, CrEnt *e) { CrEv *v = emit(B, CE_DIE); v->id = e->id; v->c = e->c; v->x = e->x; v->y = e->y; v->s = e->side; v->air = e->air; }
static void down_ev(CrBattle *B, CrEnt *e, bool k) { CrEv *v = emit(B, CE_TDOWN); v->id = e->id; v->s = e->side; v->king = k; v->x = e->x; v->y = e->y; }
static void on_death(CrBattle *B, CrEnt *e) {
  int opp = 1 - e->side;
  if (e->k == 't') {
    if (e->c == CR_KING) { B->P[opp].crowns = 3; down_ev(B, e, true); finish(B, opp); return; }
    if (B->P[opp].crowns < 3) B->P[opp].crowns++;
    CrEnt *k = king(B, e->side); if (k && !k->active) { k->active = true; emit(B, CE_WAKE)->id = k->id; }
    down_ev(B, e, false); if (B->ot) finish(B, opp);
    return;
  }
  const CrDef *d = D(e->c);
  if (!e->noFx) die_ev(B, e);
  if (e->dep > 0) return;
  if (d->deathC >= 0) { double o[16][2]; int n = formation(d->deathN, 0.6, o); for (int i = 0; i < n; i++) add_ent(B, d->deathC, e->side, e->x + o[i][0], e->y + o[i][1], e->lv, 0.15); }
  if (d->deathDmg) { Hit h = { .no_air = !e->air, .slow = d->deathSlow ? 2.5 : 0 }; splash_at(B, e->side, e->x, e->y, d->deathR, d->deathDmg * crLvMult[e->lv], &h); emit_at(B, CE_BOOM, e->x, e->y, d->deathR, d->deathSlow ? "ice" : "death"); }
  if (d->giveElixir) { B->elx[opp] = mn(10, B->elx[opp] + d->giveElixir); CrEv *v = emit(B, CE_ELX); v->s = opp; v->x = e->x; v->y = e->y; v->n = d->giveElixir; }
}
static void collide(CrBattle *B) {
  CrEnt *U[CR_ENTS], *S[CR_ENTS]; int nu = 0, ns = 0;
  for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->hp <= 0) continue; if (e->k == 'u' && !e->jumping) U[nu++] = e; else if (e->k == 'b' || e->k == 't') S[ns++] = e; }
  for (int i = 0; i < nu; i++) {
    CrEnt *a = U[i];
    for (int j = i + 1; j < nu; j++) {
      CrEnt *b = U[j]; if (a->air != b->air) continue;
      double dx = b->x - a->x, dy = b->y - a->y, m = a->r + b->r; if (fabs(dx) > m || fabs(dy) > m) continue;
      double L = hyp(dx, dy), nx, ny; if (L >= m) continue;
      if (L < 1e-4) { nx = a->id % 2 ? 1 : -1; ny = 0; L = 0; } else { nx = dx / L; ny = dy / L; }
      double ov = (m - L) * 0.5, ma = mass(a), mb = mass(b), fa = mb / (ma + mb), fb = ma / (ma + mb);
      double da = a->dep > 0 || a->frz > 0 ? 0.2 : 1, db = b->dep > 0 || b->frz > 0 ? 0.2 : 1;
      a->x -= nx * ov * 2 * fa * da; a->y -= ny * ov * 2 * fa * da; b->x += nx * ov * 2 * fb * db; b->y += ny * ov * 2 * fb * db;
    }
  }
  for (int i = 0; i < nu; i++) {
    CrEnt *a = U[i];
    if (!a->air) for (int j = 0; j < ns; j++) {
      CrEnt *s = S[j]; double dx = a->x - s->x, dy = a->y - s->y, m = a->r + s->r * 0.92; if (fabs(dx) > m || fabs(dy) > m) continue;
      double L = hyp(dx, dy); if (L >= m) continue;
      if (L < 1e-4) { a->y += a->side ? m : -m; continue; }
      a->x = s->x + dx / L * m; a->y = s->y + dy / L * m;
    }
    a->x = mx(0.35, mn(W - 0.35, a->x)); a->y = mx(0.35, mn(H - 0.35, a->y));
    if (!a->air && !D(a->c)->jumpRiver && a->y > CR_RY0 && a->y < CR_RY1) {
      double b = BR[0]; if (fabs(a->x - BR[1]) < fabs(a->x - b)) b = BR[1];
      double hw = CR_HW - mn(a->r, 0.6) * 0.5;
      if (fabs(a->x - b) > hw) { if (a->y - CR_RY0 < 0.35 || CR_RY1 - a->y < 0.35) a->y = a->y < MID ? CR_RY0 : CR_RY1; else a->x = b + (a->x > b ? 1 : -1) * hw; }
    }
  }
}

// ---- the clock ----
double cr_elixir_rate(const CrBattle *B) { if (B->ot) return B->rate * (B->clock <= 60 ? 3 / 2.8 : 2 / 2.8); return B->rate * (B->clock <= 60 ? 2 / 2.8 : 1 / 2.8); }
static void cleanup(CrBattle *B) {
  bool again = true;
  while (again) {
    bool dead = false; again = false;
    for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->hp <= 0 && !e->gone) { e->gone = true; dead = true; if (e->k != 'p' && e->k != 's') on_death(B, e); } }
    if (!dead) return;
    int n = 0; for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->gone && e->k != 't') drop(B, e); else B->ents[n++] = e; } B->n = n;
    for (int i = 0; i < n; i++) if (B->ents[i]->hp <= 0 && !B->ents[i]->gone) again = true;
  }
}
static void start_tiebreak(CrBattle *B) {
  B->phase = CP_TB; int n = 0;
  for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->hp > 0 && (e->k == 'u' || e->k == 'b')) die_ev(B, e); }
  for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->k == 't') B->ents[n++] = e; else drop(B, e); }
  B->n = n;
  double m[2] = { INFINITY, INFINITY };
  for (int i = 0; i < n; i++) { CrEnt *e = B->ents[i]; if (e->hp > 0 && e->hp < m[e->side]) m[e->side] = e->hp; }
  B->tbRate = mx(200, mn(m[0], m[1]) / 2.6); B->loser = m[0] < m[1] ? 0 : m[1] < m[0] ? 1 : -1;
  emit(B, CE_TB);
}
static void tiebreak(CrBattle *B, double dt) {
  bool done = false;
  for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->k != 't' || e->hp <= 0) continue; e->hp -= B->tbRate * dt; if (e->hp <= 0) { e->hp = 0; done = true; down_ev(B, e, false); } }
  if (!done) return;
  int L = B->loser; if (L >= 0 && B->P[1 - L].crowns < 3) B->P[1 - L].crowns++;
  finish(B, L < 0 ? -1 : 1 - L);
}
void cr_step(CrBattle *B) {
  if (B->phase == CP_END) return;
  const double dt = CR_TICK; B->t += dt; B->k++;
  for (int i = 0; i < B->n; i++) { B->ents[i]->px = B->ents[i]->x; B->ents[i]->py = B->ents[i]->y; }
  if (B->phase == CP_TB) { tiebreak(B, dt); return; }
  B->clock -= dt;
  double rate = cr_elixir_rate(B);
  for (int s = 0; s < 2; s++) B->elx[s] = mn(10, B->elx[s] + rate * dt);
  if (B->duo) for (int s = 0; s < 2; s++) B->elx2[s] = mn(10, B->elx2[s] + rate * dt);
  if (!B->ot && !B->x2 && B->clock <= 60) { B->x2 = true; emit(B, CE_X2); }
  if (B->ot && !B->x3 && B->clock <= 60) { B->x3 = true; emit(B, CE_X3); }
  if (B->clock <= 0) {
    if (B->ot) { start_tiebreak(B); return; }
    if (B->P[0].crowns != B->P[1].crowns) { finish(B, B->P[0].crowns > B->P[1].crowns ? 0 : 1); return; }
    B->ot = true; B->clock = 120; emit(B, CE_OT);
  }
  int n = B->n;
  for (int i = 0; i < n; i++) {
    CrEnt *e = B->ents[i]; if (e->hp <= 0) continue;
    if (e->k == 't') upd_tower(B, e, dt); else if (e->k == 'p') upd_proj(B, e, dt); else if (e->k == 's') upd_spell(B, e, dt); else upd_unit(B, e, dt);
    if (B->phase == CP_END) break;
  }
  collide(B); cleanup(B);
}

// ---- the computer's player ----
static double card_value(int c) { const CrDef *d = D(c); return (d->token ? 2 : d->cost ? d->cost : 1) / (double)(d->count ? d->count : 1); }
void cr_bot(CrBot *b, int side, double slow, int seat) { *b = (CrBot){ .side = side, .seat = seat, .next = 1.2, .slow = mx(0, slow), .lastTank = -99 }; }
static bool try_play(CrBattle *B, int s, const CrDef *d, double x, double y) {
  x = mx(0.6, mn(W - 0.6, x)); y = mx(0.6, mn(H - 0.6, y));
  if (!cr_can(B, s, d->ix, x, y)) {
    if (d->type == CT_SPELL) return false;
    y = s == 0 ? mx(y, CR_RY1 + 0.6) : mn(y, CR_RY0 - 0.6);
    if (!cr_can(B, s, d->ix, x, y)) { x += x < 9 ? 1.5 : -1.5; if (!cr_can(B, s, d->ix, x, y)) return false; }
  }
  return play(B, s, d->ix, x, y);
}
static bool mine(int s, double y) { return s == 0 ? y >= MID : y < MID; }
static bool think(CrBattle *B, CrBot *bot) {
#define RND() cr_rnd(&B->rng)
  if (B->t < bot->next) return false;
  double r1 = RND(), r2 = RND(); bot->next = B->t + 0.45 + r1 * 0.5 + bot->slow * (0.6 + r2 * 0.8);
  int s = bot->side, opp = 1 - s, fwd = s == 0 ? -1 : 1; CrSide *P = &B->P[s]; double elx = B->elx[s];
  CrEnt *en[CR_ENTS], *th[CR_ENTS]; int ne = 0, nt = 0;
  for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->side != opp || (e->k != 'u' && e->k != 'b') || e->hp <= 0) continue; en[ne++] = e; if (e->k == 'u' && (mine(s, e->y) || fabs(e->y - MID) < 3.5)) th[nt++] = e; }
  const CrDef *af[4]; int na = 0; for (int i = 0; i < 4; i++) { const CrDef *d = D(P->hand[i]); if (d->cost <= elx + 1e-6) af[na++] = d; }
  double kx = 9, ky = s == 0 ? 28.5 : 3.5;

  // a healing spell on its own hurt troops in a fight
  const CrDef *heal = NULL; for (int i = na - 1; i >= 0; i--) if (af[i]->type == CT_SPELL && af[i]->sp.heal) heal = af[i];
  if (heal) {
    CrEnt *m = NULL; double ml = 0, lost = 0;
    #define HURTU(e) ((e)->side == s && (e)->k == 'u' && (e)->hp > 0 && (e)->atking && (e)->hp < (e)->mhp * 0.7)
    for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (HURTU(e) && (!m || e->mhp - e->hp > ml)) { m = e; ml = e->mhp - e->hp; } }
    if (m) {
      for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (HURTU(e) && hyp(e->x - m->x, e->y - m->y) < heal->sp.r) lost += e->mhp - e->hp; }
      if (lost > 450) return try_play(B, s, heal, m->x, m->y);
    }
  }

  // defend
  if (nt) {
    for (int i = 1; i < nt; i++) { CrEnt *e = th[i]; int j = i; while (j && fabs(th[j - 1]->y - ky) > fabs(e->y - ky)) { th[j] = th[j - 1]; j--; } th[j] = e; }
    CrEnt *T = th[0]; int near = 0; double tv = 0; bool air = false, tank = false;
    for (int i = 0; i < nt; i++) { CrEnt *e = th[i]; if (hyp(e->x - T->x, e->y - T->y) < 3.5) { near++; tv += card_value(e->c); air |= e->air; tank |= e->hp > 900; } }
    bool urgent = mine(s, T->y) && fabs(T->y - ky) < 12;
    for (int i = 0; i < na; i++) {
      const CrDef *d = af[i]; if (d->type != CT_SPELL || d->sp.spawn >= 0 || d->sp.log || d->sp.heal) continue;
      double v = 0; int n = 0; for (int j = 0; j < ne; j++) if (hyp(en[j]->x - T->x, en[j]->y - T->y) <= d->sp.r + en[j]->r) { v += card_value(en[j]->c); n++; }
      if (v >= d->cost + 1 || (n >= 4 && d->sp.r >= 2.5 && d->cost <= 3)) return try_play(B, s, d, T->x + (RND() - 0.5) * 0.4, T->y + fwd * 0.3);
    }
    if (!urgent && elx < 6 && RND() < 0.6) return false;
    const CrDef *best = NULL; double bs = -1;
    for (int i = 0; i < na; i++) {
      const CrDef *d = af[i]; int cnt = d->count ? d->count : 1;
      if (d->type == CT_SPELL) { if (d->sp.log && !air && near >= 2 && tv >= 3 && 3 > bs) { bs = 3; best = d; } continue; }
      if (d->elixirGen) continue;
      double sc = 1 + RND();
      if (air) sc += d->tgt == TG_AG ? 4 : -6;
      if (d->tgt == TG_B && d->type != CT_BUILDING) sc -= 4;
      if (tank) sc += d->dmg * cnt / (d->hs ? d->hs : 1) / 80 + (d->ramp ? 5 : 0) + (!strcmp(d->id, "skeleton_army") ? 3 : 0) + (d->type == CT_BUILDING ? 1.5 : 0);
      if (near >= 3) sc += d->splash ? 4 : cnt >= 3 ? -2 : 0;
      sc -= mx(0, d->cost - tv) * 0.6;
      if (sc > bs) { bs = sc; best = d; }
    }
    if (best && bs > 0) {
      if (best->type == CT_SPELL) return try_play(B, s, best, T->x, T->y - fwd * 2.5);
      if (best->type == CT_BUILDING) return try_play(B, s, best, 9 + (T->x < 9 ? -1 : 1) * 0.5, s == 0 ? 22 : 10);
      double back = best->rng > 3 ? 4 : 1.8, px = T->x + (kx - T->x) * 0.15, py = T->y - fwd * back;
      if (!mine(s, py)) py = s == 0 ? CR_RY1 + 1 : CR_RY0 - 1;
      return try_play(B, s, best, px, py);
    }
    return false;
  }

  // attack when Mana is high (or about to be wasted)
  CrEnt *target = NULL;
  for (int i = 0; i < B->n; i++) { CrEnt *t = B->ents[i]; if (t->k == 't' && t->side == opp && t->hp > 0 && t->c == CR_PRINCESS && (!target || t->hp < target->hp)) target = t; }
  if (!target) target = king(B, opp);
  if (!target) return false;
  if (target->c == CR_KING) RND();
  double bx = BR[lane_of(target->x)];
  for (int i = 0; i < na; i++) { const CrDef *d = af[i]; if (d->type == CT_SPELL && d->sp.dmg && d->sp.r) { double td = d->sp.dmg * crLvMult[P->lv[d->ix]] * d->sp.tower; if (td >= target->hp || (B->ot && d->cost >= 4 && elx >= 9)) return try_play(B, s, d, target->x, target->y); } }
  bool leak = elx >= 9.6; double want = B->ot || B->x2 ? 6.5 : 8.5;
  if (elx < want && !leak) return false;
  if (B->t - bot->lastTank < 6 && bot->tank) {
    CrEnt *tk = cr_ent(B, bot->tank);
    if (tk && tk->hp > 0) { const CrDef *sup = NULL; for (int i = 0; i < na; i++) if (af[i]->type == CT_TROOP && af[i]->tgt != TG_B && (!sup || af[i]->cost > sup->cost)) sup = af[i]; if (sup) return try_play(B, s, sup, tk->x + (RND() - 0.5), tk->y - fwd * 1.5); }
  }
  const CrDef *or[4]; int no = 0;
  #define WORTH(d) (((d)->tgt == TG_B ? 10 : 0) + (d)->cost)
  for (int i = 0; i < na; i++) { int j = no++; while (j && WORTH(or[j - 1]) < WORTH(af[i])) { or[j] = or[j - 1]; j--; } or[j] = af[i]; }
  for (int i = 0; i < no; i++) {
    const CrDef *d = or[i];
    if (d->type == CT_SPELL) { if (d->sp.spawn >= 0) return try_play(B, s, d, target->x + (RND() - 0.5), target->y - fwd * 0.5); continue; }
    if (d->elixirGen) { if (RND() < 0.5) return try_play(B, s, d, kx + (RND() < 0.5 ? -3 : 3), ky - fwd * 0.5); continue; }
    if (d->type == CT_BUILDING) { if (!strcmp(d->id, "mortar")) return try_play(B, s, d, bx, s == 0 ? CR_RY1 + 1.5 : CR_RY0 - 1.5); if (!leak) continue; return try_play(B, s, d, 9, s == 0 ? 22 : 10); }
    if (d->anywhere) return try_play(B, s, d, target->x, target->y - fwd * (target->r + 0.6));
    double x = bx + (RND() - 0.5) * 0.8, y = s == 0 ? CR_RY1 + 0.8 : CR_RY0 - 0.8;
    if ((d->cost >= 6 && d->tgt == TG_B) || (d->rng > 4 && d->tgt != TG_B)) { y = s == 0 ? 30 : 2; x = lane_of(target->x) ? 11 : 7; }
    bool ok = try_play(B, s, d, x, y);
    if (ok && d->tgt == TG_B) { bot->lastTank = B->t; CrEnt *e = B->n ? B->ents[B->n - 1] : NULL; bot->tank = e && e->c == d->ix && e->k == 'u' ? e->id : 0; }
    if (ok) return true;
  }
  if (leak && na) {
    if (heal) {
      CrEnt *t = NULL; for (int i = 0; i < B->n; i++) { CrEnt *e = B->ents[i]; if (e->k == 't' && e->side == s && e->hp > 0 && (!t || e->hp / e->mhp < t->hp / t->mhp)) t = e; }
      bool all = true; for (int i = 0; i < na; i++) if (af[i]->type != CT_SPELL) all = false;
      if (t && (t->hp < t->mhp * 0.85 || all)) return try_play(B, s, heal, t->x, t->y);
    }
    const CrDef *d = NULL; for (int i = 0; i < na; i++) if (af[i]->type != CT_SPELL && (!d || af[i]->cost < d->cost)) d = af[i];
    if (d) return try_play(B, s, d, 9 + (RND() - 0.5) * 6, s == 0 ? 29.5 : 2.5);
  }
  return false;
}
bool cr_think(CrBattle *B, CrBot *b) {
  if (B->phase != CP_PLAY) return false;
  if (!b->seat || !B->duo) return think(B, b);
  seat_in(B, b->side); bool r = think(B, b); seat_in(B, b->side); return r;
}
void cr_bot_deck(CrRng *r, int arena, double avg, CrWho *out) {
  u8 pool[CR_CARDS], a[CR_CARDS]; int n = 0, top = arena + 1 < 9 ? arena + 1 : 9;
  for (int i = 0; i < CR_CARDS; i++) if (crDefs[i].arena <= top) pool[n++] = i;
  memset(out->lv, 0, sizeof out->lv);
  for (int tries = 0; tries < 40; tries++) {
    memcpy(a, pool, n); cr_shuffle(a, n, r);
    int sp = 0, air = 0, win = 0; for (int i = 0; i < 8; i++) { const CrDef *d = D(a[i]); sp += d->type == CT_SPELL; air += d->type != CT_SPELL && d->tgt == TG_AG; win += (d->type != CT_SPELL && d->tgt == TG_B) || d->anywhere; }
    if (sp < 1 || sp > 3 || air < 2 || win < 1) continue;
    for (int i = 0; i < 8; i++) { int l = (int)floor(avg + (cr_rnd(r) - 0.5) * 1.2 + 0.5); out->lv[a[i]] = l < 1 ? 1 : l > CR_MAXLV ? CR_MAXLV : l; }
    memcpy(out->deck, a, 8); return;
  }
  int l = (int)floor(avg + 0.5); for (int i = 0; i < 8; i++) { out->deck[i] = crStarter[i]; out->lv[crStarter[i]] = l < 1 ? 1 : l > CR_MAXLV ? CR_MAXLV : l; }
}
