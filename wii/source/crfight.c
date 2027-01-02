// A battle of Card Royale on the screen: the arena in the middle, the hand and the Mana beside it. The rules run here (against
// bots, or as an online battle's host) or the host's snapshots are played back, as the website does it.
#include "cr.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static float ts_ = 14.5f, ox_, oy_ = 20, vl, vr; static int vs_; static bool again_;      // the board being drawn: a tile, its corner, its part of the screen, whose side is at the bottom; again_: it's the second one
#define TS ts_
#define OY oy_
#define OX ox_
#define TAU 6.2832f
#define SIDE (OX - 8)                              // how wide the space beside the arena is

typedef struct { s32 id, target; char k; u8 c, side, lv, lane; bool dep, stun, frz, slow, atk, chg, jump, tunnel, active, air; float x, y, hp, mhp, depT, fx, r, charge, dur, sy; } V;
typedef struct { s32 id; double atk, first; float moved, heat, aim, walk, lx, ly, dep0, kx, ky; double t0; bool seen; } Anim;
typedef enum { F_TAG, F_OPP, F_DUST, F_PROJ, F_BOOM, F_HEAL, F_SPELL, F_BOLT, F_DIE, F_TDOWN, F_CROWN, F_WAKE, F_GHOST } FxK;
typedef struct { FxK k; const char *bk; s32 tg, follow; u8 c, side; bool mine, air, lob, tair; float x, y, sx, sy, tx, ty, r, spd, t, dur; } Fx;
typedef struct { s32 a, tg; int lvl; double until; } Beam;
typedef struct { float x, y, t; char s[8]; } Txt;
typedef struct { s32 id, target; u8 ix, side, lv, lane, h; u16 f; s32 x, y, hp, mhp; } Row;
typedef struct { double at, t; float c, x[2], x2[2], em; bool ot, intro; CrPhase ph; u8 cr[2]; s8 h[2][4], h2[2][4], n[2], n2[2]; bool duo; int nE; Row *E; } Snap;
typedef struct { double t; CrEv e; } Late;
typedef struct { float x, y; bool ok; int c; } Place;
typedef struct { int side, seat, mask, sel, drag, n_shown[5]; float dx, dy, hx, hy, shake, in[5]; bool over, moved; Place at; int pend; double pend_till; } Hand;

static CrStart O; static CrBattle *B; static CrBot bots[4]; static int nbots;
static V view[CR_ENTS]; static int nv; static Anim *an; static Fx fx[256]; static int nfx; static Beam beam[16]; static int nbeam; static Txt txt[16]; static int ntxt;
static Hand H[2]; static int nh;
static Snap snaps[12]; static int nsnap; static Late late[240]; static int nlate; static CrEv netev[CR_EVS]; static int nnet;
static double last, started, intro_until, latest_at, over_at, end_wait, mate_bot, chat_at[4];
static double acc, pred; static float shake, dt; static double now; static bool ended, have_first, muted, shown, menu_, emo_, typing, sure;
static int outcome, crowns_[2], seq, speed_; static bool left_; static char toast_[80]; static double toast_till; static struct { char a[32], b[32]; Col c; double at; } ban;
static struct { int em; const char *t; char s[200]; double till, at; } bub[2];
static CrReward rew; static CrEnd fin; static int feed_at, bot_what; static double bot_says; static bool going_; static CrRec recs[CR_RECS]; static CrGraph gr;

bool fight_on(void) { return going_; }
static int toast_h = -1;                           // whose message it is, when two people play here
static void toast(const char *s, float t) { snprintf(toast_, sizeof toast_, "%s", s); toast_till = now + t; toast_h = -1; }
static void toast_for(const Hand *h, const char *s, float t) { toast(s, t); if (nh == 2) toast_h = h - H; }
static void banner(const char *a, const char *b, Col c) { snprintf(ban.a, sizeof ban.a, "%s", a); snprintf(ban.b, sizeof ban.b, "%s", b ? b : ""); ban.c = c; ban.at = now; }
static bool flip_(void) { return vs_ == 1; }
// two people here each get a board of their own, side by side, with their own side at the bottom and their cards next to it
static void set_view(int i) {
  again_ = i > 0; if (nh < 2) { ts_ = 14.5f; oy_ = 20; ox_ = gW / 2 - 9 * ts_; vl = 0; vr = gW; vs_ = O.side; return; }
  const float half = gW / 2, in = half > 400 ? 5 : 3; ts_ = half > 400 ? 14.5f : 12; oy_ = half > 400 ? 20 : 54; vl = i ? half : 0; vr = i ? gW : half; ox_ = i ? half + in : half - in - 18 * ts_; vs_ = H[i].side;
}
static bool mine_(bool m) { return nh == 2 && !O.duo && vs_ != O.side ? !m : m; }      // worked out for the first player; the other way round on the second one's board
static float sx(float x) { return OX + (flip_() ? 18 - x : x) * TS; }
static float sy(float y) { return OY + (flip_() ? 32 - y : y) * TS; }
static V *by_id(s32 id) { if (id) for (int i = 0; i < nv; i++) if (view[i].id == id) return &view[i]; return NULL; }
static Anim *anim(s32 id) { Anim *a = &an[id & 1023]; if (!a->seen || a->id != id) { memset(a, 0, sizeof *a); a->id = id; a->atk = -9; a->first = now; a->lx = -99; a->dep0 = -1; a->seen = true; } return a; }
static Fx *add_fx(FxK k, float x, float y, float dur) { if (nfx == 256) { memmove(fx, fx + 1, 255 * sizeof *fx); nfx--; } Fx *f = &fx[nfx++]; memset(f, 0, sizeof *f); f->k = k; f->x = x; f->y = y; f->dur = dur; f->c = 255; return f; }
static bool is(const char *a, const char *b) { return a && !strcmp(a, b); }

static void who(CrWho *w, const CrProf *p) { w->name = p->name; w->kl = p->kl; memcpy(w->deck, p->deck, 8); memcpy(w->lv, p->lv, sizeof w->lv); }
void fight_start(const CrStart *o) {
  fight_leave(); O = *o; an = calloc(1024, sizeof *an); now = last = started = secs(); intro_until = now + 2.6; going_ = true;
  nv = nfx = nbeam = ntxt = nsnap = nlate = nnet = nbots = 0; acc = 0; pred = 5; shake = 0; ended = have_first = muted = shown = menu_ = emo_ = typing = sure = left_ = false; over_at = end_wait = mate_bot = 0; bot_says = 0; speed_ = 1; memset(&fin, 0, sizeof fin); memset(&gr, 0, sizeof gr);
  toast_till = 0; ban.at = -9; bub[0].till = bub[1].till = 0; seq = 0; feed_at = 0; memset(chat_at, 0, sizeof chat_at);
  nh = O.watch ? 0 : O.two ? 2 : 1;
  for (int i = 0; i < 2; i++) { memset(&H[i], 0, sizeof H[i]); H[i].side = i && !O.duo ? 1 - O.side : O.side; H[i].seat = i ? (O.duo ? 1 : 0) : O.seat; H[i].mask = O.two ? (i ? 14 : 1) : 15; H[i].sel = H[i].drag = H[i].pend = -1; memset(H[i].n_shown, -1, sizeof H[i].n_shown); }
  if (O.two) { int k = 0; H[0].mask = H[1].mask = 0; for (int i = 0; i < 4; i++) if (pads[i].on) H[k++ & 1].mask |= 1 << i; }
  if (O.mode != FM_GUEST) {
    B = calloc(1, sizeof *B); CrWho w[4]; const CrProf *p0 = O.side ? &O.opp : &O.me, *p1 = O.side ? &O.me : &O.opp; who(&w[0], p0); who(&w[1], p1);
    if (O.duo) { who(&w[2], O.side ? &O.opp2 : &O.mate); who(&w[3], O.side ? &O.mate : &O.opp2); }
    cr_new(B, &w[0], &w[1], O.seed, O.elx ? O.elx : 1, O.start ? O.start : 5, O.duo ? &w[2] : NULL);
#ifdef CR_TEST
    for (int i = 0; i < B->n; i++) if (B->ents[i]->k == 't') B->ents[i]->hp = CR_TEST;       // (a battle that’s over sooner)
    speed_ = 5;
#endif
    if (!O.feed && !(O.two && !O.duo)) {
      if (O.mode == FM_BOT || O.vsbots) cr_bot(&bots[nbots++], 1 - O.side, O.slow, 0);
      if (O.duo) { if (O.mate.bot) cr_bot(&bots[nbots++], O.side, O.slow, 1); if (O.opp2.bot) { cr_bot(&bots[nbots], 1 - O.side, O.slow, 1); bots[nbots++].next = 2.4; } }
    }
  }
  set_view(0); cr_field(O.arena); input_sideways(true); input_sticks(false); ui_nav(false); ui_refocus();
}
void fight_leave(void) {
  going_ = false; free(B); B = NULL; free(an); an = NULL; for (int i = 0; i < nsnap; i++) free(snaps[i].E); nsnap = 0; input_sideways(false); ui_nav(true);
}

// ---- what the battle looks like now
static Snap *newest(void) { return nsnap ? &snaps[nsnap - 1] : NULL; }
static const s8 *hand_of(const Hand *h) { static const s8 none[4] = {-1, -1, -1, -1}; if (O.mode == FM_GUEST) { Snap *s = newest(); return s ? h->seat && s->duo ? s->h2[h->side] : s->h[h->side] : none; } return h->seat ? B->P2[h->side].hand : B->P[h->side].hand; }
static int next_of(const Hand *h) { if (O.mode == FM_GUEST) { Snap *s = newest(); return s ? h->seat && s->duo ? s->n2[h->side] : s->n[h->side] : -1; } return (h->seat ? B->P2 : B->P)[h->side].queue[0]; }
static double mana(const Hand *h) { return O.mode == FM_GUEST ? pred : h->seat ? B->elx2[h->side] : B->elx[h->side]; }
static void clock_(float *c, bool *ot, CrPhase *ph, int *cr) { *c = 180; *ot = false; *ph = CP_PLAY; cr[0] = cr[1] = 0; if (O.mode == FM_GUEST) { Snap *s = newest(); if (s) { *c = s->c; *ot = s->ot; *ph = s->ph; cr[0] = s->cr[0]; cr[1] = s->cr[1]; } } else { *c = B->clock; *ot = B->ot; *ph = B->phase; cr[0] = B->P[0].crowns; cr[1] = B->P[1].crowns; } }
static void view_sim(void) {
  const float a = fmin(1, acc / CR_TICK); nv = 0;
  for (int i = 0; i < B->n; i++) {
    const CrEnt *e = B->ents[i]; if (e->k == 'p' || (e->k != 't' && e->hp <= 0)) continue;
    if (e->k == 's' && !(cr_def(e->c)->sp.log ? e->started || e->delay <= 0 : e->dur > 0 && e->started)) continue;
    V *v = &view[nv++]; *v = (V){.id = e->id, .target = e->target, .k = e->k, .c = e->c, .side = e->side, .lv = e->lv, .lane = e->lane, .dep = e->dep > 0, .stun = e->stun > 0, .frz = e->frz > 0, .slow = e->slowT > 0, .atk = e->atking, .chg = e->charging, .jump = e->jumping, .tunnel = e->tunnel, .active = e->active, .air = e->air,
      .x = e->px + (e->x - e->px) * a, .y = e->py + (e->y - e->py) * a, .hp = e->hp, .mhp = e->mhp, .depT = e->dep, .fx = e->fx, .r = e->r, .charge = e->hs > 0 ? 1 - e->cd / e->hs : 0, .dur = e->dur};
  }
}
static double render_t(void) { Snap *s = newest(); return s ? fmin(s->t + (now - latest_at), s->t + .3) - .14 : 0; }
static void view_snaps(void) {
  const double rt = render_t(); nv = 0; if (!nsnap) return;
  Snap *a = &snaps[0], *b = newest(); for (int i = 0; i < nsnap - 1; i++) if (snaps[i].t <= rt && snaps[i + 1].t >= rt) { a = &snaps[i]; b = &snaps[i + 1]; break; }
  if (rt > b->t) a = b;
  const double span = b->t - a->t; const float f = span > 0 ? fmax(0, fmin(1, (rt - a->t) / span)) : 1; int j = 0;
  for (int i = 0; i < b->nE && nv < CR_ENTS; i++) {
    const Row *r = &b->E[i], *p = NULL; for (int n = 0; n < a->nE; n++) { const int q = (j + n) % a->nE; if (a->E[q].id == r->id) { p = &a->E[q]; j = q + 1; break; } } if (!p) p = r;
    V *v = &view[nv++]; *v = (V){.id = r->id, .target = r->target, .side = r->side, .lv = r->lv, .lane = r->lane, .x = (p->x + (r->x - p->x) * f) / 20, .y = (p->y + (r->y - p->y) * f) / 20, .hp = r->hp, .mhp = r->mhp, .depT = -1, .c = r->ix};
    if (r->ix >= CR_PRINCESS) { v->k = 't'; v->r = r->ix == CR_KING ? 1.9f : 1.45f; } else { const CrDef *d = cr_def(r->ix); v->k = d->type == CT_SPELL ? 's' : d->type == CT_BUILDING ? 'b' : 'u'; v->air = d->air; v->r = d->r ? d->r : .45f; v->dur = r->hp / 10.f; }
    if (v->k != 's') { v->dep = r->f & 1; v->stun = r->f & 2; v->frz = r->f & 4; v->slow = r->f & 8; v->atk = r->f & 16; v->chg = r->f & 32; v->jump = r->f & 64; v->active = r->f & 128; v->tunnel = r->f & 256; v->fx = cosf(r->h * (float)M_PI / 8); v->charge = -1; }
  }
}

// ---- events become pictures and sounds
static void bot_emote(int k) { static const u8 P[8] = {0, 1, 2, 8, 5, 9, 3, 4}; if (!ended) fight_bubble(1, k >= 0 ? k : P[rand() % 8], NULL); }
static void event(const CrEv *e) {
  const bool mine = e->s == O.side; Fx *f;
  switch (e->e) {
    case CE_PLAY: {
      const CrDef *d = cr_def(e->c); f = add_fx(F_TAG, e->x, e->y, d->type == CT_SPELL ? 1.1f : CR_DEPLOY + .15f); f->c = e->c; f->mine = mine;
      if (!mine || (O.two && !O.duo)) { f = add_fx(F_OPP, e->x, e->y, 1.1f); f->c = e->c; f->side = e->s; } if (!mine) ; else if (!O.feed && !O.watch && e->q == O.seat) { meta_play(&O, e->c); fin.mana += d->cost; fin.cards++; fin.spells += d->type == CT_SPELL; }
      if (!O.watch && fin.nrec < CR_RECS) recs[fin.nrec++] = (CrRec){e->tick, e->c, e->s | e->q << 1, (s16)lroundf(e->x * 100), (s16)lroundf(e->y * 100)};
      if (!mine) gr.spent_op += d->cost; else if (!O.duo || e->q == O.seat) gr.spent_me += d->cost;
      snd_gate("deploy", 80); if (O.mode == FM_BOT && !mine && !O.feed && !O.two && rand() % 25 == 0) bot_emote(-1); break; }
    case CE_LAND: f = add_fx(F_DUST, e->x, e->y, .45f); f->r = e->r; break;
    case CE_HIT: anim(e->id)->atk = now; if (!is(e->k, "shot")) snd_gate("hit", 70); break;
    case CE_PROJ: if (e->id) anim(e->id)->atk = now; f = add_fx(F_PROJ, e->x, e->y, e->d > 0 ? e->d : 5); f->bk = e->k; f->sx = e->x; f->sy = e->y; f->tx = e->tx; f->ty = e->ty; f->tg = e->tg; f->spd = e->r; f->lob = e->d > 0; snd_gate("shot", 90); break;
    case CE_BEAM: anim(e->id)->heat = e->lvl; if (nbeam == 16) memmove(beam, beam + 1, --nbeam * sizeof *beam); beam[nbeam++] = (Beam){e->id, e->tg, e->lvl, now + .45}; break;
    case CE_BOOM: f = add_fx(F_BOOM, e->x, e->y, is(e->k, "freeze") ? 4 : is(e->k, "zap") ? .35f : is(e->k, "meteor") ? .8f : .55f); f->bk = e->k; f->r = e->r; if (e->r >= 2) shake = fmaxf(shake, is(e->k, "meteor") ? .45f : .18f); snd_gate(is(e->k, "zap") || is(e->k, "bolt") ? "zap" : is(e->k, "gust") ? "whoosh" : "boom", 80); break;
    case CE_HEAL: f = add_fx(F_HEAL, e->x, e->y, .7f); f->r = e->r; snd_gate("heal", 300); break;
    case CE_SPELL: f = add_fx(F_SPELL, e->x, e->y, fmaxf(.2f, e->d)); f->c = e->c; f->sx = e->tx; f->sy = e->ty; f->side = e->s; break;
    case CE_BOLT: add_fx(F_BOLT, e->x, e->y, .4f); shake = .2f; snd("zap"); break;
    case CE_DIE: f = add_fx(F_DIE, e->x, e->y, .6f); f->c = e->c; f->air = e->air; an[e->id & 1023].seen = false; break;
    case CE_TDOWN: add_fx(F_TDOWN, e->x, e->y, 1.2f); shake = .5f; snd("tower"); f = add_fx(F_CROWN, e->x, e->y, 1); f->mine = !mine; if (O.mode == FM_BOT && !O.feed && !O.two) { bot_says = now + .9; bot_what = mine ? 5 : 6; } break;
    case CE_WAKE: f = add_fx(F_WAKE, 0, 0, .8f); f->follow = e->id; break;
    case CE_ELX: if (mine || (O.two && !O.duo)) { if (ntxt == 16) memmove(txt, txt + 1, --ntxt * sizeof *txt); Txt *t = &txt[ntxt++]; t->x = e->x; t->y = e->y; t->t = 0; snprintf(t->s, sizeof t->s, "+%d", e->n ? (int)e->n : 1); snd_gate("elx", 100); } break;
    case CE_CHARGE: f = add_fx(F_DUST, 0, 0, .3f); f->follow = e->id; f->r = .6f; break;
    case CE_X2: banner("2x Mana!", NULL, 0xff9cf8ff); break;
    case CE_X3: banner("3x Mana!", NULL, 0xff9cf8ff); break;
    case CE_OT: banner("Overtime!", "First tower wins", 0xffb08aff); break;
    case CE_TB: banner("Tiebreaker!", "Lowest tower loses", GOLDY); break;
    default: break;
  }
}

// ---- time goes by
static void sample(void) {                         // for the Mana graph after the battle: twice a second
  float t, me, op; const int s = O.side; if (gr.n == CR_GRAPH) return;
  if (O.mode == FM_GUEST) { const Snap *n = newest(); if (!n || n->ph != CP_PLAY) return; t = n->t; me = O.watch ? n->x[s] : pred; op = n->x[1 - s]; } else { if (B->phase != CP_PLAY || B->t < .01) return; t = B->t; me = O.seat ? B->elx2[s] : B->elx[s]; op = B->elx[1 - s]; }
  if (t - gr.last < .5f) return; if (me >= 9.95f && gr.n && gr.me[gr.n - 1] >= 9.95f) gr.leak += t - gr.last; gr.last = t; gr.t[gr.n] = t; gr.me[gr.n] = me; gr.op[gr.n++] = op;
}
static void run(void) {
  double d = now - last; last = now;
  if (ended) return;
  sample(); if (bot_says && now > bot_says) { bot_says = 0; bot_emote(bot_what); }
  if (O.mode == FM_GUEST) {
    Snap *s = newest(); if (!s) return;
    if (s->ph == CP_PLAY && !s->intro) pred = fmin(10, pred + s->em * (s->ot ? s->c <= 60 ? 3 : 2 : s->c <= 60 ? 2 : 1) / 2.8 * d);
    const double rt = render_t(); int k = 0; while (k < nlate && late[k].t <= rt + .02) event(&late[k++].e); memmove(late, late + k, (nlate -= k) * sizeof *late);
    if (end_wait && now > end_wait) { const int cr[2] = {s->cr[0], s->cr[1]}; fight_finish(cr[0] > cr[1] ? 0 : cr[1] > cr[0] ? 1 : -1, cr, false); }
    return;
  }
  if (now < intro_until) return;
  if (!(menu_ && O.mode == FM_BOT)) acc += fmin(d, O.mode == FM_BOT ? .25 : 2.5) * speed_;
  for (int n = 0; acc >= CR_TICK && n < 60; n++) {
    acc -= CR_TICK;
    if (O.feed) while (feed_at < O.nfeed && O.feed[feed_at].k <= B->k) { const CrRec *r = &O.feed[feed_at++]; cr_play(B, r->who & 1, r->c, r->x / 100., r->y / 100., r->who >> 1); }
    else for (int i = 0; i < nbots; i++) cr_think(B, &bots[i]);
    cr_step(B);
    for (int i = 0; i < B->nev; i++) { event(&B->ev[i]); if (O.mode == FM_HOST && B->ev[i].e != CE_HIT && nnet < CR_EVS) netev[nnet++] = B->ev[i]; }
    B->nev = 0; if (B->phase == CP_END) break;
  }
  if (B->phase == CP_END) fight_finish(B->winner, B->crowns, left_);
}
void fight_finish(int w, const int *cr, bool gone) {
  if (!going_ || ended) return;
  ended = true; over_at = now; outcome = w == O.side ? 1 : w < 0 ? 0 : -1; crowns_[0] = cr[0]; crowns_[1] = cr[1]; left_ |= gone; for (int i = 0; i < 2; i++) H[i].sel = -1; menu_ = emo_ = typing = false;
  if (O.mode == FM_HOST) cr_net_end(w, cr);
}
json_t *fight_snapshot(bool intro) {
  json_t *E = json_array();
  for (int i = 0; i < B->n; i++) {
    const CrEnt *e = B->ents[i]; if (e->hp <= 0 || e->k == 'p') continue;
#define I(v) json_array_append_new(r, json_integer((int)(v)))
    json_t *r = json_array();
    if (e->k == 's') { if (!e->started && !cr_def(e->c)->sp.log) { json_decref(r); continue; } I(e->id); I(e->c); I(e->side); I(round(e->x * 20)); I(round(e->y * 20)); I(round(e->dur * 10)); I(0); I(0); I(0); I(1); json_array_append_new(E, r); continue; }
    int f = 0; if (e->dep > 0) f |= 1; if (e->stun > 0) f |= 2; if (e->frz > 0) f |= 4; if (e->slowT > 0) f |= 8; if (e->atking) f |= 16; if (e->charging) f |= 32; if (e->jumping) f |= 64; if (e->active) f |= 128; if (e->tunnel) f |= 256;
    I(e->id); I(e->c); I(e->side); I(round(e->x * 20)); I(round(e->y * 20)); I(ceil(e->hp)); I(ceil(e->mhp)); I(f); I(e->target); I(e->lv ? e->lv : 1); I((int)round(atan2(e->fy, e->fx) / M_PI * 8) & 15); I(e->k == 't' ? e->lane : 0); json_array_append_new(E, r);
  }
#define R2(v) (round((v) * 100) / 100)
#define R3(v) (round((v) * 1000) / 1000)
  static const char *const PH[3] = {"play", "tb", "end"}; json_t *h[4], *n[4];
  for (int i = 0; i < 4; i++) { const CrSide *s = i < 2 ? &B->P[i] : &B->P2[i - 2]; h[i] = json_array(); for (int k = 0; k < 4 && (i < 2 || B->duo); k++) json_array_append_new(h[i], s->hand[k] >= 0 ? json_string(cr_def(s->hand[k])->id) : json_null()); n[i] = (i < 2 || B->duo) && s->queue[0] >= 0 ? json_string(cr_def(s->queue[0])->id) : json_null(); }
  json_t *ev = json_array(); for (int i = 0; i < nnet; i++) { json_t *j = cr_ev_json(&netev[i]); if (j) json_array_append_new(ev, j); } nnet = 0;
  json_t *o = json_pack("{s:f,s:f,s:i,s:s,s:[f,f],s:[i,i],s:[o,o],s:[o,o],s:o,s:o}", "t", R2(B->t), "c", R2(B->clock), "ot", B->ot, "ph", PH[B->phase], "x", R3(B->elx[0]), R3(B->elx[1]), "cr", B->P[0].crowns, B->P[1].crowns, "h", h[0], h[1], "n", n[0], n[1], "E", E, "ev", ev);
  if (B->duo) { json_object_set_new(o, "h2", json_pack("[o,o]", h[2], h[3])); json_object_set_new(o, "n2", json_pack("[o,o]", n[2], n[3])); json_object_set_new(o, "x2", json_pack("[f,f]", R3(B->elx2[0]), R3(B->elx2[1]))); } else for (int i = 2; i < 4; i++) { json_decref(h[i]); json_decref(n[i]); }
  if (B->rate != 1) json_object_set_new(o, "em", json_real(B->rate));
  if (intro) json_object_set_new(o, "intro", json_real(fmax(0, R2(intro_until - now))));
  return o;
}
static double at_(json_t *a, int i) { json_t *v = json_array_get(a, i); return json_is_number(v) ? json_number_value(v) : 0; }
static double key(json_t *o, const char *k) { json_t *v = json_object_get(o, k); return json_is_number(v) ? json_number_value(v) : 0; }
static int clampi(double v, int lo, int hi) { return !(v >= lo) ? lo : v > hi ? hi : (int)v; }
static void ids(json_t *a, s8 *o, int n) { for (int i = 0; i < n; i++) { const char *s = json_string_value(json_array_get(a, i)); const int c = s ? cr_card(s) : -1; o[i] = c >= 0 && c < CR_CARDS ? c : -1; } }
void fight_snap(json_t *s) {
  if (!going_ || O.mode != FM_GUEST || !json_is_array(json_object_get(s, "E"))) return;
  const double t = key(s, "t"); if (nsnap && t < snaps[nsnap - 1].t) return;
  if (nsnap == 12) { free(snaps[0].E); memmove(snaps, snaps + 1, 11 * sizeof *snaps); nsnap--; }
  Snap *o = &snaps[nsnap]; memset(o, 0, sizeof *o); json_t *E = json_object_get(s, "E"); const int n = json_array_size(E) > CR_ENTS ? CR_ENTS : json_array_size(E); o->E = calloc(n + 1, sizeof *o->E); if (!o->E) return; nsnap++;
  for (int i = 0; i < n; i++) { json_t *r = json_array_get(E, i); const int ix = clampi(at_(r, 1), 0, 255); if (!(ix < CR_CARDS || (ix >= CR_TOKEN0 && ix < CR_TOKEN0 + CR_TOKENS) || ix == CR_PRINCESS || ix == CR_KING)) continue;
    o->E[o->nE++] = (Row){.id = at_(r, 0), .ix = ix, .side = at_(r, 2) != 0, .x = clampi(at_(r, 3), -200, 600), .y = clampi(at_(r, 4), -200, 900), .hp = clampi(at_(r, 5), 0, 99999), .mhp = clampi(at_(r, 6), 1, 99999), .f = clampi(at_(r, 7), 0, 511), .target = at_(r, 8), .lv = clampi(at_(r, 9), 1, 99), .h = clampi(at_(r, 10), 0, 15), .lane = clampi(at_(r, 11), 0, 1)}; }
  o->at = latest_at = now; o->t = t; o->c = key(s, "c"); o->ot = key(s, "ot") != 0; const char *ph = json_string_value(json_object_get(s, "ph")); o->ph = is(ph, "tb") ? CP_TB : is(ph, "end") ? CP_END : CP_PLAY; o->intro = json_is_number(json_object_get(s, "intro")) && key(s, "intro") > 0; o->em = key(s, "em") > 0 ? key(s, "em") : 1;
  json_t *x = json_object_get(s, "x"), *x2 = json_object_get(s, "x2"), *h = json_object_get(s, "h"), *h2 = json_object_get(s, "h2"), *cr = json_object_get(s, "cr"); o->duo = h2 && x2;
  for (int i = 0; i < 2; i++) { o->x[i] = at_(x, i); o->x2[i] = at_(x2, i); o->cr[i] = clampi(at_(cr, i), 0, 3); ids(json_array_get(h, i), o->h[i], 4); ids(json_array_get(h2, i), o->h2[i], 4); } ids(json_object_get(s, "n"), o->n, 2); ids(json_object_get(s, "n2"), o->n2, 2);
  json_t *ev = json_object_get(s, "ev"), *e; size_t k; json_array_foreach(ev, k, e) { if (nlate == 240) memmove(late, late + 1, --nlate * sizeof *late); if (cr_ev_read(e, &late[nlate].e)) late[nlate++].t = t; }
  Hand *m = &H[0]; const double mine = O.seat && o->duo ? o->x2[O.side] : o->x[O.side]; if (!have_first) { pred = mine; have_first = true; }
  if (m->pend >= 0) { const s8 *hh = hand_of(m); bool there = false; for (int i = 0; i < 4; i++) there |= hh[i] == m->pend; if (!there || now > m->pend_till) m->pend = -1; }
  const double want = mine - (m->pend >= 0 ? cr_def(m->pend)->cost : 0); if (fabs(pred - want) > .6) pred = want; else pred += (want - pred) * .35;
  if (o->ph == CP_END && !ended && !end_wait) end_wait = now + 1.5;
}
void fight_their_card(int c, double x, double y, int q) { if (!going_ || !B || ended || now < intro_until) return; if (!(x > -1 && x < 19 && y > -1 && y < 33) || c < 0 || c >= CR_CARDS || !(O.duo ? cr_play(B, 0, c, x, y, 1) : cr_play(B, 1, c, x, y, 0))) cr_net_nack(q); }
void fight_nack(void) { H[0].pend = -1; toast("You can’t place that there", 1.8f); }
void fight_left(void) {
  if (!going_ || ended) return; Snap *s = newest(); int cr[2] = {s ? s->cr[0] : 0, s ? s->cr[1] : 0};
  if (O.duo && O.mode == FM_HOST) { if (!mate_bot) { mate_bot = now; cr_bot(&bots[nbots++], 0, 0, 1); toast("Your partner left. A bot takes their cards.", 2.6f); } return; }
  toast(O.duo ? "Your partner left the battle" : "Your opponent left the battle", 2.6f); left_ = true;
  if (O.duo) fight_finish(-1, cr, true); else if (O.mode == FM_HOST) { B->winner = O.side; cr[0] = B->P[0].crowns; cr[1] = B->P[1].crowns; B->phase = CP_END; fight_finish(O.side, cr, true); } else fight_finish(O.side, cr, true);
}

// ---- cards onto the arena
static bool can(int side, int c, float x, float y) {
  if (O.mode != FM_GUEST) return cr_can(B, side, c, x, y);
  static CrBattle *z; if (!z) z = calloc(1, sizeof *z); if (!z) return true;          // a stand-in with the towers and buildings of the last snapshot
  z->n = 0; for (int i = 0; i < nv && z->n < CR_ENTS; i++) if (view[i].k == 't' || view[i].k == 'b') { CrEnt *e = z->ents[z->n] = &z->pool[z->n]; z->n++; const V *v = &view[i]; e->k = v->k; e->c = v->c; e->side = v->side; e->lane = v->lane; e->hp = v->hp; e->x = v->x; e->y = v->y; e->r = v->r; }
  return cr_can(z, side, c, x, y);
}
static Place place(int side, int c, float x, float y) {
  const CrDef *d = cr_def(c); if (d->type == CT_SPELL) return (Place){fmaxf(.5f, fminf(17.5f, x)), fmaxf(.5f, fminf(31.5f, y)), true, c};
  const float X = floorf(fmaxf(0, fminf(17.99f, x))) + .5f, Y = floorf(fmaxf(0, fminf(31.99f, y))) + .5f; if (can(side, c, X, Y)) return (Place){X, Y, true, c};
  if (!d->anywhere) for (int k = 1; k <= 18; k++) { const float y2 = side ? Y - k : Y + k; if (y2 < 0 || y2 > 32) break; if (can(side, c, X, y2)) return (Place){X, y2, true, c}; }
  return (Place){X, Y, false, c};
}
static bool put(Hand *h) {
  const s8 *hh = hand_of(h); const int c = h->sel >= 0 ? hh[h->sel] : -1; const Place p = h->at; if (c < 0 || p.c != c) return false;
  if (!p.ok) { toast_for(h, "You can’t place that there", 1.8f); return false; }
  if (now < intro_until || h->pend >= 0) return false;
  if (mana(h) < cr_def(c)->cost - 1e-6) { toast_for(h, "Not enough Mana", 1.2f); h->shake = .25f; return false; }
  if (O.mode == FM_GUEST) { cr_net_play(c, p.x, p.y, ++seq, O.seat); h->pend = c; h->pend_till = now + 1.6; pred -= cr_def(c)->cost; Fx *f = add_fx(F_GHOST, p.x, p.y, .9f); f->c = c; }
  else if (!cr_play(B, h->side, c, p.x, p.y, h->seat)) { toast_for(h, "You can’t place that there", 1.8f); return false; }
  snd("deploy"); return true;
}

// ---- drawing the arena
static void projectile(const char *k, float x, float y, float a) {
  const float s = TS, c = cosf(a), n = sinf(a);
#define PX(u, v) x + (u) * s * c - (v) * s * n, y + (u) * s * n + (v) * s * c
#define LINE_(u0, v0, u1, v1, w, col) ln(PX(u0, v0), PX(u1, v1), (w) * s, col)
#define DOT(u, v, r, col) circle(PX(u, v), (r) * s, col)
  if (is(k, "arrow") || is(k, "tarrow")) { LINE_(-.35f, 0, .3f, 0, .08f, 0x8a5a2aff); tri(PX(.45f, 0), PX(.26f, -.09f), PX(.26f, .09f), 0xe8eef4ff); }
  else if (is(k, "firearrow")) { LINE_(-.35f, 0, .3f, 0, .08f, 0x8a5a2aff); DOT(.35f, 0, .13f, 0xff8a2aff); DOT(.35f, 0, .07f, 0xfff07aff); }
  else if (is(k, "spear")) { LINE_(-.4f, 0, .35f, 0, .07f, 0xa07040ff); tri(PX(.5f, 0), PX(.32f, -.08f), PX(.32f, .08f), 0xe8eef4ff); }
  else if (is(k, "bullet")) LINE_(-.25f, 0, .1f, 0, .09f, 0xfff0b4e6);
  else if (is(k, "ball")) { DOT(0, 0, .19f, 0x191428d9); DOT(0, 0, .15f, 0x2a2d33ff); }
  else if (is(k, "bomb")) { DOT(0, 0, .2f, 0x191428d9); DOT(0, 0, .17f, 0x2a2a33ff); DOT(.1f, -.15f, .06f, 0xffcf3aff); }
  else if (is(k, "mortar")) { DOT(0, 0, .26f, 0x191428d9); DOT(0, 0, .22f, 0x3a3d44ff); }
  else if (is(k, "fire")) { DOT(0, 0, .24f, 0xff781e99); DOT(0, 0, .14f, 0xffcf4aff); }
  else if (is(k, "magic")) { DOT(0, 0, .2f, 0xbe5aff99); DOT(0, 0, .1f, 0xf4dcffff); }
  else if (is(k, "ice")) { DOT(0, 0, .2f, 0x8cdcff99); DOT(0, 0, .1f, WHITE); }
  else if (is(k, "bolt")) { DOT(0, 0, .32f, 0x78c8ff80); DOT(0, 0, .16f, 0xeaf8ffff); }
  else if (is(k, "lava")) DOT(0, 0, .16f, 0xff7a2aff);
  else if (is(k, "spit")) DOT(0, 0, .13f, 0x7ab8ffff);
  else if (is(k, "boulder")) { DOT(0, 0, .29f, 0x191428d9); DOT(0, 0, .25f, 0x8a8478ff); DOT(-.07f, -.07f, .08f, 0xaaa498ff); }
  else if (is(k, "bolt2")) { LINE_(-.55f, 0, .4f, 0, .1f, 0x6a4a2aff); tri(PX(.62f, 0), PX(.36f, -.13f), PX(.36f, .13f), 0xe8eef4ff); LINE_(-.55f, 0, -.38f, -.12f, .06f, 0xe83a3aff); LINE_(-.55f, 0, -.38f, .12f, .06f, 0xe83a3aff); }
  else DOT(0, 0, .12f, WHITE);
}
static void rock_(float x, float y, float s, float a) { const u32 A = a * 255; rrect(x - s - 1, y - s - 1, s * 2 + 2, s * 1.6f + 2, s * .5f, 0x19142800 | A, 0x19142800 | A); rrect(x - s, y - s, s * 2, s * 1.6f, s * .5f, 0x9a8e8000 | A, 0x7e726400 | A); }
static Col al(Col c, float a) { return alpha(c, a < 0 ? 0 : a > 1 ? 1 : a); }
static void name_tag(const char *s, float x, float y, Col fill, float a) {
  const float px = 11, w = text_w(FX, px, s) + 13, h = 16; x = fmaxf(fmaxf(OX - 40, vl + 2) + w / 2, fminf(fminf(OX + 18 * TS + 40, vr - 2) - w / 2, x)); y = fmaxf(h / 2 + 4, y);
  rrect(x - w / 2 - 1.5f, y - h / 2 - 1.5f, w + 3, h + 4, 9, al(CINK, a), al(CINK, a)); rrect(x - w / 2, y - h / 2, w, h, 8, al(fill, a), al(fill, a)); rrect(x - w / 2 + 3, y - h / 2 + 1.5f, w - 6, h * .38f, 3, al(0xffffff2e, a), al(0xffffff2e, a)); lt(px, x, y, AC, al(WHITE, a), s);
}
static const int THEME_[CR_ARENAS] = {0, 0, 0, 0, 0, 0, 0, 2, 0, 1, 3};       // water, lava, ice, stars
static void water(void) {
  const int lq = THEME_[O.arena < 0 ? 0 : O.arena >= CR_ARENAS ? CR_ARENAS - 1 : O.arena]; const float r0 = OY + 15 * TS, x0 = -OX / TS - 1, span = 18 + 2 * OX / TS + 2; const int n = roundf(16 * span / 20);
  for (int i = 0; i < n; i++) {
    const float u = fmodf(i * 2.37f + now * 0 + fmod(now * (.35 + (i % 3) * .12), span), span) + x0, x = OX + u * TS, y = r0 + TS * (.4f + fmodf(i * .37f, 1.3f)), a = .18f + .15f * sinf(fmod(now, 1000) * 2 + i);
    if (fabsf(u - 3.5f) < 1.9f || fabsf(u - 14.5f) < 1.9f || fabsf(u + .3f - 3.5f) < 1.5f || fabsf(u + .3f - 14.5f) < 1.5f) continue;
    if (lq == 1) { const float p = fmod(now * .6 + i * .37, 1); circle(x, y, TS * (.06f + p * .14f), al(0xffb43cff, .7f * (1 - p))); }
    else if (lq == 3) { const float t = .5f + .5f * sinf(fmod(now, 1000) * 3 + i * 1.7f); circle(x, y, TS * (.04f + .05f * t) * 2.2f, al(0xaa8cffff, .12f * t)); circle(x, y, TS * (.04f + .05f * t), al(0xfffadcff, .5f + .5f * t)); }
    else { const float p[3][2] = {{x, y}, {x + TS * .25f, y - TS * .05f}, {x + TS * .5f, y}}; gfx_once(true); stroke(p, 3, 1.3f, al(0xe6f8ffff, a), NULL); gfx_once(false); }
  }
}
static int frame_of(const Spr *s, const V *v, const Anim *a, float sw, bool moving, bool charged) {
  int f = 0; const float w = s->n;
  switch (s->src) { case SRC_WALK: f = moving ? (int)(fmodf(a->walk / TAU, 1) * w) : 0; break; case SRC_TIME: f = (int)(fmod(now * s->speed / TAU, 1) * w); break; case SRC_AIM: f = (int)floorf(fmodf(a->aim / TAU + 2, 1) * w + .5f) % s->n; break; case SRC_HEAT: f = a->heat; break; case SRC_GEN: f = (int)(fmod(now * .12, 1) * w); break; }
  if (sw > .17f && s->ns) { const int k = (int)(sw * s->ns + .5f); f = s->n + (k < 1 ? 1 : k) - 1; }
  (void)v; return f + (charged && s->na > 1 ? s->n + s->ns : 0);
}
static void unit(const V *v) {
  const CrDef *d = cr_def(v->c); const Spr *s = &crUnit[v->c < CR_CARDS ? v->c : CR_CARDS + v->c - CR_TOKEN0]; const float x = sx(v->x), y = sy(v->y); Anim *a = anim(v->id);
  const float moved0 = a->lx > -90 ? hypotf(v->x - a->lx, v->y - a->ly) : 0; if (!again_) { a->lx = v->x; a->ly = v->y; a->walk = fmodf(a->walk + moved0 * 9, TAU * 16); a->moved = moved0; } const float moved = a->moved; const int team = v->side != vs_;
  if (v->tunnel) {
    if (!a->t0) { a->t0 = now; a->kx = v->x; a->ky = v->y; for (int i = 0; i < nv; i++) if (view[i].k == 't' && view[i].c == CR_KING && view[i].side == v->side) { a->kx = view[i].x; a->ky = view[i].y; } }
    const float f = fmin(1, (now - a->t0) / 1.1), mx = sx(a->kx + (v->x - a->kx) * f), my = sy(a->ky + (v->y - a->ky) * f); ell(mx, my, TS * .48f, TS * .31f, 0x191428d9); ell(mx, my, TS * .44f, TS * .27f, 0x7a5a3aff); circle(mx - TS * .2f, my - TS * .15f, TS * .12f, 0x9a7a5aff); circle(mx + TS * .2f, my - TS * .1f, TS * .1f, 0x9a7a5aff); return;
  }
  const float z = v->air ? TS * .95f + sinf(fmod(now * 3 + v->id, TAU)) * TS * .06f : 0, swd = fmin(.35, (d->hs ? d->hs : 1) * .5), sw0 = fmax(0, 1 - (now - a->atk) / swd), sw = sw0 > 0 ? sinf((1 - sw0) * (float)M_PI) : 0; float fx_ = flip_() ? -v->fx : v->fx;
  const V *tg = by_id(v->target); if (tg && v->k == 'b') a->aim = atan2f(sy(tg->y) - (y - TS * .45f), sx(tg->x) - x) + (float)M_PI / 2;
  float up = z, af = 1;
  if (v->dep) {
    if (v->depT >= 0 && a->dep0 < 0) a->dep0 = v->depT;
    const float tot = a->dep0 >= 0 ? a->dep0 : CR_DEPLOY, p = v->depT >= 0 ? 1 - v->depT / fmaxf(.01f, tot) : fmin(1, (now - a->first) / CR_DEPLOY);
    if (tot > .6f) {
      const float r = (v->r ? v->r : .45f) * TS * 1.15f; ell(x, y, r, r * .55f, 0x0a141e38); ring(x, y, r, r * .55f, 1.3f, 0xffffff66, 0, TAU); ring(x, y, r, r * .55f, 2.4f, team ? 0xff6a5aff : 0x6ab8ffff, -TAU / 4, -TAU / 4 + fmaxf(.01f, p) * TAU);
      spr(s, s->frames - 1, team, x, y - z, TS, false, al(WHITE, .8f + .2f * sinf(fmod(now * 10, TAU)))); return;
    }
    af = .55f; up += fmax(0, 1 - (now - a->first) * 3) * TS * 1.5f;
  }
  if (v->jump) up += TS * 1.2f;
  const bool charged = v->c < CR_CARDS && s->na > 1 && (v->charge >= 0 ? v->charge > .7f : v->atk);
  spr(s, frame_of(s, v, a, sw, moved > .0005f, charged), team, x, y - up, TS, d->type != CT_BUILDING && fx_ < -.15f, al(v->frz ? 0xb4dcffff : WHITE, af));
  if (v->frz) { const float r = (v->r ? v->r : .45f) * TS; ell(x, y - z - TS * .3f, r * 1.1f, r * 1.25f, 0xaae6ff73); ring(x, y - z - TS * .3f, r * 1.1f, r * 1.25f, 1.3f, 0xffffffb3, 0, TAU); }
  if (v->stun) for (int i = 0; i < 3; i++) { const float q = fmod(now * 6, TAU) + i * 2.1f; circle(x + cosf(q) * TS * .3f, y - z - TS + sinf(q) * TS * .08f, TS * .09f, 0xffe23aff); }
  if (v->slow) circle(x, y - z - TS * .9f, TS * .1f, 0x8fd8ffff);
  if (v->chg) { ln(x - TS * .3f, y + TS * .05f, x - TS * .7f, y + TS * .2f, 1.2f, 0xffffff80); ln(x + TS * .3f, y + TS * .05f, x + TS * .7f, y + TS * .2f, 1.2f, 0xffffff80); }
}
static int skin_of(int side) { return side == O.side ? O.me.skin : O.opp.skin; }
static void tower(const V *v) {
  const bool king = v->c == CR_KING; const float x = sx(v->x), y = sy(v->y) + TS * .6f, m = TS / 18, w = (king ? 3.9f : 3) * TS, h = (king ? 1.7f : 1.9f) * TS, top = -h - w * .35f; const int team = v->side != vs_; Anim *a = anim(v->id);
  const V *tg = by_id(v->target); if (tg && king) a->aim = atan2f(sy(tg->y) - sy(v->y), sx(tg->x) - x) + (float)M_PI / 2;
  Tex *t = cr_tower(king, v->hp <= 0 ? -1 : skin_of(v->side), team); tex_draw(t, x - (king ? 56.7f : 48.6f) * m, y - (king ? 73.17f : 71.1f) * m, t->w * m, t->h * m, WHITE); if (v->hp <= 0) return;
  const float sw0 = fmax(0, 1 - (now - a->atk) / .3); const int sf = (int)(sw0 * 3 + .5f);
  if (king) {
    const float ky = y + top + w * .2f; soft(x + TS * .2f, ky + TS * .1f, TS * .6f, TS * .22f, .35f); spr(&crKing, 0, team, x, ky + (v->active ? 0 : TS * .1f), TS, false, WHITE);
    if (!v->active) { const float q = fmod(now * 2, TAU); lt(9, x + TS * .75f, ky - TS * 1.2f - sinf(q) * TS * .15f, AC, WHITE, "z"); lt(9, x + TS * 1.1f, ky - TS * 1.7f - sinf(q + 1) * TS * .15f, AC, WHITE, "z"); }
    else { const float cx = x + w * .32f, cy = y + top + w * .15f, c = cosf(a->aim), s = sinf(a->aim); soft(cx + TS * .12f, cy + TS * .1f, TS * .4f, TS * .16f, .35f); circle(cx, cy, TS * .33f, 0x191428d9); circle(cx, cy, TS * .28f, 0x6a6f78ff);
#define CAN(u, q) cx + (u) * TS * c - (q) * TS * s, cy + (u) * TS * s + (q) * TS * c
      ln(CAN(0, .0f), CAN(0, -.72f), TS * .46f, 0x191428e0); ln(CAN(0, .0f), CAN(0, -.72f), TS * .36f, 0x3a3f48ff); circle(CAN(0, -.8f), TS * .12f, 0x15171cff); }
  } else {
    const float py = y + top + w * .3f; soft(x + TS * .15f, py + TS * .05f, TS * .42f, TS * .16f, .35f); spr(&crPrin, sf > 3 ? 3 : sf, team, x, py, TS, false, WHITE);
    for (int k = -1; k <= 1; k += 2) { const float X = x + k * w * .42f, T = y + top, q = sinf(fmod(now * 4 + k, TAU)) * TS * .06f; ln(X, T - TS * .2f, X, T - TS * 1.2f, 1.1f, 0x6a4a2aff); const Col c = team ? 0xe03a3aff : 0x2f80edff; tri(X, T - TS * 1.2f, X + k * TS * .55f, T - TS + q, X + k * TS * .45f, T - TS * .9f, c); tri(X, T - TS * 1.2f, X + k * TS * .45f, T - TS * .9f, X, T - TS * .8f, c); }
  }
  if (v->frz) ell(x, sy(v->y), v->r * TS, v->r * TS * .7f, 0xa0dcff59);
}
static void shadow_(const V *v) {
  if (v->k == 't' || v->tunnel || v->dep) return; const float x = sx(v->x), y = sy(v->y), r = (v->r ? v->r : .45f) * TS, big = v->k == 'b' ? 1.25f : 1, off = v->air ? TS * .55f : TS * .12f * big;
  soft(x + off, y + off * .55f, r * (v->air ? 1.05f : 1.35f) * big, r * (v->air ? .5f : .62f) * big, v->air ? .28f : .42f); ring(x, y, r * 1.08f, r * .54f, 1.3f, v->side == vs_ ? 0x46a0ffbf : 0xff463cbf, 0, TAU);
}
static void bars(const V *v) {
  if (v->k == 's' || v->tunnel) return; const bool mine = v->side == vs_; const float x = sx(v->x), y = sy(v->y); const Col c = mine ? 0x4fb0ffff : 0xff5a4aff, lc = mine ? 0x2a6ad0ff : 0xc82a24ff;
  if (v->k == 't') {
    if (v->hp <= 0) return; const bool king = v->c == CR_KING; const float w = TS * (king ? 3.0f : 2.4f), bx = x - w / 2 + TS * .3f, by = y - TS * (king ? 3.75f : 3.55f), h = 9;
    rrect(bx, by, w, h, 3, 0x1b1b26ff, 0x1b1b26ff); rect(bx + 1.5f, by + 1.5f, fmaxf(0, (w - 3) * v->hp / v->mhp), h - 3, c); box2(bx - 10, by - 2, 13, 13, 3, 0x1b1b26ff, lc, lc); ltf(9, bx - 3.5f, by + 4.5f, AC, WHITE, "%d", v->lv); ltf(9, bx + w / 2 + 2, by + 4.5f, AC, WHITE, "%d", (int)ceilf(v->hp)); return;
  }
  if (!(v->hp < v->mhp - .5f || v->k == 'b') || v->dep) return;
  const CrDef *d = cr_def(v->c); const bool big = v->r > .65f; const float w = TS * (big ? 1.5f : 1.05f), z = v->air ? TS * .95f : 0, bx = x - w / 2, by = y - z - TS * (d->barH ? d->barH : d->type == CT_BUILDING ? 1.7f : 1.25f);
  rect(bx, by, w, 5, 0x1b1b26ff); rect(bx + 1, by + 1, fmaxf(0, (w - 2) * v->hp / v->mhp), 3, c); if (big || v->k == 'b') { box2(bx - 10, by - 3, 11, 11, 2, 0x1b1b26ff, lc, lc); ltf(8, bx - 4.5f, by + 2.5f, AC, WHITE, "%d", v->lv); }
}
static void cloud(const V *v) {
  const char *id = cr_def(v->c)->id; const float x = sx(v->x), y = sy(v->y), r = cr_def(v->c)->sp.r * TS, q = fmod(now, 1000);
  if (is(id, "firestorm")) { ell(x, y, r, r, 0xff6e1e38); ring(x, y, r, r, 1.6f, 0xffaa3cb3, 0, TAU); for (int i = 0; i < 12; i++) { const float a = i * .52f + q * 1.8f, R = r * (.35f + (i % 3) * .24f), px = x + cosf(a) * R, py = y + sinf(a) * R * .9f, h = TS * (.5f + .2f * sinf(q * 9 + i)); tri(px - TS * .18f, py, px, py - h, px + TS * .18f, py, 0xff781ebf); tri(px - TS * .08f, py, px, py - h * .55f, px + TS * .08f, py, 0xffe678d9); } return; }
  if (is(id, "mending_rain")) { ell(x, y, r, r, 0x50e68c29); ring(x, y, r, r, 1.6f, 0x96ffbea6, 0, TAU); for (int i = 0; i < 16; i++) { const float a = i * 2.39f, d = r * sqrtf((i + .5f) / 16), f = fmodf(q * 1.6f + i * .37f, 1), px = x + cosf(a) * d, py = y + sinf(a) * d * .9f - (1 - f) * TS * 1.6f; ln(px, py, px, py + TS * .28f, 1.4f, al(0xbff6ffff, fminf(1, (1 - f) * 3) * .8f)); } return; }
  ell(x, y, r, r, 0x78c83247); ring(x, y, r, r, 1.6f, 0xa0f05099, 0, TAU); for (int i = 0; i < 9; i++) { const float a = i * .7f + q * .6f, R = r * (.3f + (i % 3) * .22f); circle(x + cosf(a) * R, y + sinf(a) * R * .9f, TS * (.14f + .06f * sinf(q * 4 + i)), 0xaaf05a8c); }
}
static void log_(const V *v) {
  const float x = sx(v->x), y = sy(v->y) - TS * .3f, w = cr_def(v->c)->sp.w * TS, r = TS * .35f; rrect(x - w - 1, y - r - 1, w * 2 + 2, r * 2 + 2, r, 0x191428d9, 0x191428d9); rrect(x - w, y - r, w * 2, r * 2, r, 0xb07e48ff, 0x845628ff);
  for (int i = -3; i <= 3; i++) { const float o = fmod(now * 8 + i, 1) * TS * .2f; tri(x + i * w / 3.6f, y - r - o * .2f, x + i * w / 3.6f - TS * .08f, y - TS * .6f, x + i * w / 3.6f + TS * .08f, y - r, 0xd8dee6ff); }
  for (int k = -1; k <= 1; k += 2) { ell(x + k * w, y, TS * .2f, TS * .35f, 0x191428d9); ell(x + k * w, y, TS * .16f, TS * .31f, 0xe8c890ff); }
}
static void boom(const Fx *f, float x, float y, float p) {
  const float r = (f->r ? f->r : 1) * TS, q = fmod(now, 1000), a = 1 - p; const char *k = f->bk;
  if (is(k, "freeze")) return;
  if (is(k, "zap") || is(k, "ice") || is(k, "ice_spirit")) { const bool z = is(k, "zap"); const float R = r * (.5f + p * .6f); ell(x, y, R, R * .8f, al(z ? 0x8cd2ff80 : 0xbef0ff80, a)); ring(x, y, R, R * .8f, 1.6f, al(WHITE, a), 0, TAU); if (z) for (int i = 0; i < 6; i++) { const float b = i + q * 20; ln(x, y - TS * .3f, x + cosf(b) * r * .8f, y + sinf(b) * r * .6f, 1.5f, al(0xe8f8ffff, a)); } }
  else if (is(k, "arrows")) { for (int i = 0; i < 16; i++) { const float b = i * 2.4f, R = r * (i * 37 % 10) / 10, X = x + cosf(b) * R, Y = y + sinf(b) * R * .8f; ln(X, Y, X, Y - TS * .4f, 1.5f, al(0x8a5a2aff, a)); } ring(x, y, r, r * .8f, 1.6f, al(0xffffff80, a), 0, TAU); }
  else if (is(k, "smash")) { ring(x, y, r * (.3f + p), r * (.3f + p) * .6f, 3, al(WHITE, a), 0, TAU); ell(x, y, r * .8f * p, r * .5f * p, al(0xe6d2aa80, a)); }
  else if (is(k, "barrel") || is(k, "death") || is(k, "hive")) for (int i = 0; i < 8; i++) { const float b = i * .8f; circle(x + cosf(b) * r * p, y + sinf(b) * r * p * .7f, TS * .25f * a, al(is(k, "barrel") ? 0xc8a070ff : is(k, "hive") ? 0xe8b030ff : 0xccccccff, a)); }
  else if (is(k, "gust")) for (int i = 0; i < 3; i++) { const float R = r * (.3f + p * .9f + i * .18f), b = q * 3 + i * 2; ring(x, y, R, R * .7f, fmaxf(1.5f, TS * .12f * a), al(0xebf8ffe6, a), b, b + 4); }
  else if (is(k, "hex")) { ell(x, y, r, r * .8f, al(0x7828be4d, a)); ring(x, y, r, r * .8f, 2, al(0xd8a0ffff, a), 0, TAU); for (int i = 0; i < 8; i++) { const float b = i * .7854f + p * 2, X = x + cosf(b) * r * .85f, Y = y + sinf(b) * r * .68f, s = TS * .22f; tri(X, Y - s, X + s * .7f, Y, X - s * .7f, Y, al(0xf0d8ffe6, a)); tri(X + s * .7f, Y, X, Y + s, X - s * .7f, Y, al(0xf0d8ffe6, a)); } }
  else if (is(k, "rockslide") || is(k, "boulder")) { const float b0 = 1 - p * p; ell(x, y, r * (.5f + p * .5f), r * (.5f + p * .5f) * .7f, al(0x78645059, b0)); for (int i = 0; i < (is(k, "boulder") ? 6 : 12); i++) { const float b = i * 2.4f, d = r * ((i * 37 % 10) / 10.f) * (.4f + p * .6f), s = TS * (.18f + (i % 3) * .06f) * (1 - p * .5f); rock_(x + cosf(b) * d, y + sinf(b) * d * .7f, s, b0); } }
  else { circle(x, y - TS * .2f, r * (.4f + p * .7f), al(0xff8c288c, a)); circle(x, y - TS * .2f, r * (.25f + p * .4f), al(0xffe678bf, a)); for (int i = 0; i < 8; i++) { const float b = i * .8f + .3f; circle(x + cosf(b) * r * (.3f + p * .8f), y - TS * .2f + sinf(b) * r * (.3f + p * .8f) * .7f, TS * .18f * a, al(0x5a4a40ff, a)); } }
}
static void spell_fly(const Fx *f, float p) {
  const float X0 = sx(f->sx), Y0 = sy(f->sy), x = sx(f->x), y = sy(f->y), cx = X0 + (x - X0) * p, cy = Y0 + (y - Y0) * p - sinf(p * (float)M_PI) * TS * 4; const CrDef *d = cr_def(f->c); const char *c = d->id; const bool mine = f->side == vs_;
  const bool big = is(c, "fireball") || is(c, "rocket") || is(c, "goblin_barrel") || is(c, "hornet_nest");
  if (big) { const float h = sinf(p * (float)M_PI) * TS * 4; soft(cx + h * .3f, Y0 + (y - Y0) * p + h * .15f, TS * (.5f + p * .3f), TS * (.25f + p * .15f), .25f + p * .2f); }
  if (d->sp.r && mine && !d->sp.log && !d->sp.wait) ring(x, y, d->sp.r * TS, d->sp.r * TS, 1.6f, al(WHITE, .5f * (1 - p)), 0, TAU);
  if (d->sp.wait) {
    const float R = d->sp.r * TS, fall = is(c, "meteor") ? fmaxf(0, (p - .45f) / .55f) : p; ell(x, y, R, R, mine ? 0xffffff1f : 0xff3c2824); ring(x, y, R, R, 2, mine ? 0xffffffcc : 0xff5a46e6, 0, TAU); ell(x, y, R * p, R * p, mine ? 0xffffff2e : 0xff463233);
    if (is(c, "meteor") && fall > 0) { for (int i = 1; i < 6; i++) { const float q = fmaxf(0, fall - i * .05f); circle(x + TS * 5 * (1 - q), y - TS * 16 * (1 - q), TS * (.75f - i * .1f), al(0xff8c28ff, .45f - i * .07f)); } spr_turn(&crFly, FLY_METEOR, x + TS * 5 * (1 - fall), y - TS * 16 * (1 - fall), TS, -.3f, WHITE); }
    if (is(c, "rockslide")) for (int i = 0; i < 7; i++) { const float q = fmaxf(0, fminf(1, p * 1.4f - i * .06f)), ox = ((i * 37) % 9 - 4) * R * .2f, oy = ((i * 53) % 7 - 3) * R * .2f; if (q > 0 && q < 1) rock_(x + ox, y + oy - TS * 9 * (1 - q), TS * (.25f + (i % 3) * .08f), 1); }
    return;
  }
  if (is(c, "hornet_nest")) spr_turn(&crFly, FLY_HIVE, cx, cy, TS, p * 6, WHITE);
  else if (is(c, "goblin_barrel")) spr_turn(&crFly, FLY_BARREL, cx, cy, TS, p * 8, WHITE);
  else if (is(c, "rocket")) { spr_turn(&crFly, FLY_ROCKET, cx, cy, TS, atan2f(y - Y0, x - X0) + (float)M_PI / 2 + (.5f - p) * .8f, WHITE); circle(cx, cy + TS * .6f, TS * .35f, 0xdcdcdc80); }
  else if (is(c, "fireball")) { for (int i = 1; i < 5; i++) { const float q = fmaxf(0, p - i * .04f); circle(X0 + (x - X0) * q, Y0 + (y - Y0) * q - sinf(q * (float)M_PI) * TS * 4, TS * .4f * (1 - i * .18f), al(0xff9632ff, .4f - i * .08f)); } circle(cx, cy, TS * .7f, 0xff781e8c); circle(cx, cy, TS * .42f, 0xffcf4aff); }
  else if (is(c, "arrows")) for (int i = 0; i < 10; i++) { const float q = fmaxf(0, fminf(1, p * 1.15f - i * .015f)), ox = ((i * 37) % 7 - 3) * TS * .4f, oy = ((i * 53) % 5 - 2) * TS * .35f; projectile("arrow", X0 + (x + ox - X0) * q, Y0 + (y + oy - Y0) * q - sinf(q * (float)M_PI) * TS * 5, atan2f(y - Y0, x - X0) + (q - .5f) * 1.6f); }
}
static void crown_to(float *x, float *y, bool mine) { if (nh == 2) { *x = vl == 0 ? ox_ / 2 : (ox_ + 18 * ts_ + gW) / 2; *y = 50; return; } *x = OX - 34; *y = mine ? 196 : 156; }
static void effects(void) {
  int n = 0;
  for (int i = 0; i < nfx; i++) {
    Fx *f = &fx[i]; f->t += dt; bool keep = true;
    if (f->k == F_PROJ) {
      const V *v = by_id(f->tg); if (v) { f->tx = v->x; f->ty = v->y; f->tair = v->air; }
      if (f->lob) { const float p = fminf(1, f->t / f->dur), z = sinf(p * (float)M_PI) * TS * 2.5f, x = sx(f->sx + (f->tx - f->sx) * p), y = sy(f->sy + (f->ty - f->sy) * p); soft(x + z * .3f, y + z * .15f, TS * .25f, TS * .12f, .35f); projectile(f->bk, x, y - z - TS * .4f, 0); keep = p < 1; }
      else { const float dx = f->tx - f->x, dy = f->ty - f->y, L = hypotf(dx, dy), s = f->spd * dt; if (L <= s + .1f || f->t > 3) continue; f->x += dx / L * s; f->y += dy / L * s; const float x = sx(f->x), y = sy(f->y), m = TS * (is(f->bk, "tarrow") ? 1.8f : .6f) * fminf(1, L / 2) + (f->tair ? TS * .95f * (1 - fminf(1, L / 3)) : 0); projectile(f->bk, x, y - m, atan2f(sy(f->ty) - y, sx(f->tx) - x)); }
      if (keep) fx[n++] = *f;
      continue;
    }
    if (f->t >= f->dur) continue;
    const float p = f->t / f->dur, x = sx(f->x), y = sy(f->y), a = 1 - p;
    switch (f->k) {
      case F_DUST: { float X = x, Y = y; if (f->follow) { const V *v = by_id(f->follow); if (!v) break; X = sx(v->x); Y = sy(v->y); } for (int k = 0; k < 6; k++) { const float b = k * 1.05f; circle(X + cosf(b) * TS * (.4f + p) * (f->r ? f->r : .5f) * 1.5f, Y + sinf(b) * TS * .3f * (.4f + p), TS * .16f * (1 - p * .5f), al(0xe8dcc0ff, a)); } break; }
      case F_BOOM: boom(f, x, y, p); break;
      case F_SPELL: spell_fly(f, p); break;
      case F_BOLT: { float q = x, w = y - TS * 12; for (int k = 0; k < 8; k++) { const float nx = k == 7 ? x : x + ((rand() & 255) / 255.f - .5f) * TS * .8f, ny = k == 7 ? y : w + TS * 1.5f; ln(q, w, nx, ny, TS * .18f, al(0xfffbd0ff, a)); ln(q, w, nx, ny, TS * .07f, al(WHITE, a)); q = nx; w = ny; } circle(x, y, TS * (.6f + p), al(0xfffab480, a)); break; }
      case F_DIE: { const float z = f->air ? TS * .95f * a : 0; for (int k = 0; k < 7; k++) { const float b = k * .9f; circle(x + cosf(b) * TS * .5f * p, y - z - TS * .4f - TS * .4f * p + sinf(b) * TS * .25f * p, TS * .18f * (1 - p * .4f), al(0xd8d8e0ff, a)); } if (f->c == 4 || f->c == 7 || f->c == 33) for (int k = -1; k < 2; k++) ln(x + k * TS * .2f, y - TS * .1f, x + k * TS * .2f + TS * .15f, y, 1, al(0xf4f0e6ff, a)); break; }
      case F_TDOWN: for (int k = 0; k < 14; k++) { const float b = k * .45f, r = TS * (.6f + p * 2.4f); circle(x + cosf(b) * r, y - TS + sinf(b) * r * .6f - p * TS, TS * .5f * (1 - p * .6f), al(k & 1 ? 0xffb02eff : 0x8a8078ff, a)); } circle(x, y - TS, TS * 2 * a, al(0xffdc7880, a)); break;
      case F_CROWN: { float tx, ty; const bool mi = mine_(f->mine); crown_to(&tx, &ty, mi); const float e = p * p; icon_(mi ? IC_BLUE : IC_RED, x + (tx - x) * e, y - TS * 2 + (ty - y + TS * 2) * e - sinf(p * (float)M_PI) * TS * 3, 46 - 18 * p, WHITE); break; }
      case F_WAKE: { const V *v = by_id(f->follow); if (v) ring(sx(v->x), sy(v->y) - TS * 2, TS * (1 + p * 2), TS * (1 + p * 2), 2.5f, al(GOLDY, a), 0, TAU); break; }
      case F_TAG: name_tag(cr_def(f->c)->name, x, mine_(f->mine) ? y - TS * 2.6f : y - TS * 3.75f, mine_(f->mine) ? 0x2a6ad0ff : 0xc82a24ff, fminf(1, fminf(a * 5, f->t * 10))); break;
      case F_HEAL: { const float R = f->r * TS * (.3f + p * .7f); ell(x, y, R, R * .7f, al(0x5af0821f, a)); ring(x, y, R, R * .7f, 1.6f, al(0x8cffaacc, a), 0, TAU); for (int k = 0; k < 5; k++) { const float b = k * 1.26f + f->x, X = x + cosf(b) * R * .6f, Y = y + sinf(b) * R * .42f - p * TS * 1.2f; rect(X - 1, Y - 3, 2, 6, al(0x7aff9aff, a)); rect(X - 3, Y - 1, 6, 2, al(0x7aff9aff, a)); } break; }
      case F_OPP: if (f->side == vs_) break; { const float w = 24, b = fminf(1, a * 3); gfx_push(0, 0, 1, b); const float h = card_(f->c, x - w / 2, y - TS * 1.3f - 29, w, 0); (void)h; gfx_pop(); break; }
      default: break;
    }
    fx[n++] = *f;
  }
  nfx = n;
}
static void ghost(const Hand *h, int c, float X, float Y, float a, bool bad) {
  const CrDef *d = cr_def(c); const float x = sx(X), y = sy(Y);
  if (d->type == CT_SPELL) { if (d->sp.log) { const float L = d->sp.len * TS, w = d->sp.w * TS; rrect(x - w, y - L, w * 2, L, 6, al(0xffffff40, a * 2), al(0xffffff40, a * 2)); return; } const float r = (d->sp.r ? d->sp.r : 1) * TS; ell(x, y, r, r, 0xffffff38); ring(x, y, r, r, 1.6f, WHITE, 0, TAU); return; }
  const CrDef *u = d->tok >= 0 && d->count > 1 ? cr_def(d->tok) : d; const int ix = d->tok >= 0 ? d->tok : c; u = cr_def(ix); const Spr *s = &crUnit[ix < CR_CARDS ? ix : CR_CARDS + ix - CR_TOKEN0]; const int n = d->count ? d->count : 1; const double sp_ = d->spread ? d->spread : .7;
  for (int i = 0; i < n && i < 14; i++) { const float px = n > 1 ? crForm[n][i][0] * sp_ : 0, py = n > 1 ? crForm[n][i][1] * sp_ : 0; spr(s, s->src == SRC_TIME ? (int)(fmod(now * s->speed / TAU, 1) * s->n) : 0, bad, sx(X + px), sy(Y + (h->side ? -py : py)) - (u->air ? TS * .9f : 0), TS, false, al(WHITE, a)); }
  if (d->rng > 2 && !bad) ring(x, y, d->rng * TS, d->rng * TS, 1.3f, 0xffffff59, 0, TAU);
}
static void zone(const Hand *h, int c) {
  if (cr_def(c)->type == CT_SPELL || cr_def(c)->anywhere) return;
  for (int y = 0; y < 32; y++) { int from = -1; for (int x = 0; x <= 18; x++) { const bool no = x < 18 && !can(h->side, c, x + .5f, y + .5f); if (no && from < 0) from = x; if (!no && from >= 0) { const float a = sx(from), b = sx(x), t = sy(y), u = sy(y + 1); rect(fminf(a, b), fminf(t, u), fabsf(b - a), TS, 0xe6282838); from = -1; } } }
}

// ---- beside the arena
static void corner(int w, float *x, float *wd) { *wd = fminf(w ? 260 : 260, SIDE - 16); *x = w ? OX + 18 * TS + 8 + (SIDE - *wd) / 2 - 4 : (SIDE - *wd) / 2 + 2; }
static void slot_(Hand *h, int i, int c, float x, float y, float w, float hh) {     // a card in the hand: pressing A on it picks it
  if (O.watch || ended || menu_ || emo_) return; float g; bool hv; const int over = ui_over(x, y, w, hh); ui_hot(x, y, w, hh, &g, &hv);
  for (int p = 0; p < 4; p++) if (over >> p & 1 && h->mask >> p & 1 && pads[p].down & (B_A | (pads[p].ir ? 0 : B_2)) && h->pend != c) { h->sel = i; h->drag = p; h->dx = pads[p].x; h->dy = pads[p].y; h->moved = false; snd("click"); }
}
// for two people: a narrow strip beside each board, with the Mana standing up next to the four cards
static void hand_strip(Hand *h, int p) {
  const bool wide = gW > 700; const float in = wide ? 5 : 3, sw = gW / 2 - 18 * TS - in, m = wide ? 22 : 16, x0 = p ? gW - sw : 0, L = p ? x0 + 5 : m, w = sw - m - 5, R = L + w, mid = L + w / 2; const s8 *hh = hand_of(h); const double e = fmax(0, fmin(10, mana(h))); char b[24];
  rect(x0, 0, sw, GH, 0x1c120cd8); rect(p ? x0 : x0 + sw - 2, 0, 2, GH, 0x22130aff); const CrProf *me = p ? O.duo ? &O.mate : &O.opp : &O.me; lt_fit(wide ? 16 : 13, mid, 25, w, AC, p ? 0xffc0a0ff : 0x9ad0ffff, me->name);
  float c; bool ot; CrPhase ph; int cr[2]; clock_(&c, &ot, &ph, cr); const float cs = wide ? 22 : 17; for (int k = 0; k < 2; k++) { const float X = L + w * (k ? .76f : .26f); icon_(k ? IC_RED : IC_BLUE, X - cs * .45f, 50, cs, WHITE); sprintf(b, "%d", cr[k ? 1 - h->side : h->side]); lt(cs * .85f, X + cs * .5f, 51, AC, WHITE, b); }
  const float y0 = 68, bw = wide ? 20 : 15, H_ = 462 - y0, gap = 6, ch = fminf((H_ - 3 * gap) / 4, (w - bw - 6 - 6) / .83f + 6), cw = (ch - 6) * .83f + 6, all = 4 * ch + 3 * gap, top = y0 + (H_ - all) / 2, cx = p ? L : R - cw, bx = p ? L + cw + 7 : R - cw - 7 - bw; const int full = floor(e + 1e-6);
  for (int i = 0; i < 4; i++) {
    const int k = hh[i]; const float y = top + i * (ch + gap); rrect(cx, y, cw, ch, 7, 0x00000050, 0x00000050); if (h->n_shown[i] != k) { h->n_shown[i] = k; h->in[i] = 0; } h->in[i] = fminf(1, h->in[i] + dt * 4); if (k < 0) continue; const double cost = cr_def(k)->cost, miss = fmax(0, fmin(1, (cost - e) / cost)); const bool sel = h->sel == i; const float sh = h->shake > 0 && sel ? sinf(h->shake * 50) * 5 : 0;
    gfx_push(cx + cw / 2 + sh, y + ch / 2, .6f + .4f * sinf(h->in[i] * 1.5708f) + (sel ? .03f : 0), h->in[i]); card_(k, -cw / 2, -ch / 2, cw, CF_COST | CF_NAME | (sel ? CF_SEL : 0) | (miss > 0 ? CF_PALE : 0)); if (miss > 0) { const float q = (ch - 4) * miss; rect(-cw / 2 + 2, ch / 2 - 2 - q, cw - 4, q, 0x0000008c); } gfx_pop(); slot_(h, i, k, cx, y, cw, ch);
  }
  const float by = top + 26, bh = all - 26, seg = (bh - 4) / 10; rrect(bx, by, bw, bh, 5, 0x120610ff, 0x120610ff); rect(bx + 2, by + 2, bw - 4, bh - 4, 0x2a1430ff); if (full < 10) rect(bx + 2, by + bh - 2 - seg * e, bw - 4, seg * (e - full), 0xffa0fa73); if (full) rect(bx + 2, by + bh - 2 - seg * full, bw - 4, seg * full, 0xd23ce0ff), rect(bx + 3, by + bh - 2 - seg * full, (bw - 4) * .35f, seg * full, 0xffa8f880); for (int i = 1; i < 10; i++) rect(bx + 2, by + bh - 2.5f - seg * i, bw - 4, 1.5f, 0x120610ff);
  ell(bx + bw / 2, top + 10, bw * .68f + 2, bw * .74f + 2, 0x4a0a5aff); ell(bx + bw / 2, top + 10, bw * .68f, bw * .74f, 0xc636d2ff); sprintf(b, "%d", full); lt(wide ? 17 : 13, bx + bw / 2, top + 11, AC, WHITE, b);
  const int nx = next_of(h); if (nx >= 0 && w - cw - bw - 7 > 26) card_(nx, p ? R - 24 : L, top + all - 32, 24, 0); if (h->shake > 0) h->shake -= dt;
}
static void middle(void) {                         // the time, between the two boards
  float c; bool ot; CrPhase ph; int cr[2]; clock_(&c, &ot, &ph, cr); const int s = fmaxf(0, ceilf(c)); const float w = 84, x = gW / 2 - w / 2; char b[12]; rect(gW / 2 - 2, 0, 4, GH, 0x1b1b26ff); box2(x, 8, w, 44, 8, 0x1b1b26ff, 0x3c3c4eff, 0x2b2b38ff); rrect(x + 2, 10, w - 4, 15, 5, ot ? 0xd8302aff : 0x46465aff, ot ? 0xd8302aff : 0x46465aff); lt_fit(11, gW / 2, 18, w - 8, AC, ot ? WHITE : 0xffd0a0ff, ph == CP_TB ? "Tiebreaker" : ot ? "Overtime" : "Time left"); sprintf(b, "%d:%02d", s / 60, s % 60); lt(22, gW / 2, 39, AC, WHITE, b);
  if ((ot || c <= 60) && ph == CP_PLAY) { ell(gW / 2, 68, 16, 17, 0x4a0a5aff); ell(gW / 2, 68, 14, 15, 0xc636d2ff); lt(14, gW / 2, 68, AC, WHITE, ot && c <= 60 ? "x3" : "x2"); }
}
static void hand_draw(Hand *h, int where) {
  float x0, w; corner(where, &x0, &w); const s8 *hh = hand_of(h); const double e = fmax(0, fmin(10, mana(h))); const float gap = 8, cw = fminf(92, (w - 26 - gap) / 2), chh = (cw - 6) / .83f + 6, tw = cw * 2 + gap + 22, tx = x0 + (w - tw) / 2, ty = 470 - (chh * 2 + gap + 56), th = chh * 2 + gap + 50;
  rrect(tx - 3, ty + 4, tw + 6, th, 12, 0x00000050, 0x00000050); rrect(tx - 3, ty - 3, tw + 6, th + 4, 12, 0x22130aff, 0x22130aff); rrect(tx, ty, tw, th - 2, 10, 0xa06a3aff, 0x6a4020ff); rrect(tx + 5, ty + 5, tw - 10, th - 12, 7, 0x22130aff, 0x22130aff); rrect(tx + 7, ty + 7, tw - 14, th - 16, 6, 0x4b2f1aff, 0x3a2312ff); for (int i = 1; i < 8; i++) rect(tx + 8, ty + 7 + i * (th - 16) / 8, tw - 16, 1.5f, 0x00000038);
  { const int nx = next_of(h); const float nw = 40; if (nx >= 0) { rrect(tx + tw - nw - 14, ty - 47, nw + 14, 52, 9, 0x22130aff, 0x22130aff); rrect(tx + tw - nw - 12, ty - 45, nw + 10, 48, 8, 0x8a5a30ff, 0x5a3a20ff); card_(nx, tx + tw - nw - 7, ty - 42, nw, CF_COST); lt(13, tx + tw - nw - 20, ty - 12, AR, 0xffe7b0ff, "Next"); } }
  for (int i = 0; i < 4; i++) {
    const int c = hh[i]; const float x = tx + 11 + (i & 1) * (cw + gap), y0 = ty + 12 + (i >> 1) * (chh + gap); rrect(x, y0, cw, chh, 7, 0x140a0460, 0x140a0460); if (h->n_shown[i] != c) { h->n_shown[i] = c; h->in[i] = 0; } h->in[i] = fminf(1, h->in[i] + dt * 4); if (c < 0) continue;
    const double cost = cr_def(c)->cost, miss = fmax(0, fmin(1, (cost - e) / cost)); const bool sel = h->sel == i, pend = h->pend == c; const float k = .6f + .4f * sinf(h->in[i] * 1.5708f) + (sel ? .04f : 0), sh = h->shake > 0 && sel ? sinf(h->shake * 50) * 5 : 0;
    gfx_push(x + cw / 2 + sh, y0 + chh / 2 - (sel ? 4 : 0) + (1 - h->in[i]) * 24, k, (pend ? .4f : 1) * h->in[i]); card_(c, -cw / 2, -chh / 2, cw, CF_COST | CF_NAME | (sel ? CF_SEL : 0) | (miss > 0 ? CF_PALE : 0)); if (miss > 0) { const float q = (chh - 4) * miss; rect(-cw / 2 + 2, chh / 2 - 2 - q, cw - 4, q, 0x0000008c); } gfx_pop();
    slot_(h, i, c, x, y0, cw, chh);
  }
  const float my = ty + th - 32, mw = tw - 50; const int full = floor(e + 1e-6); rrect(tx + 36, my, mw, 20, 5, 0x120610ff, 0x120610ff); rrect(tx + 38, my + 2, mw - 4, 16, 4, 0x2a1430ff, 0x2a1430ff); const float seg = (mw - 4) / 10; if (full) rect(tx + 38, my + 2, seg * full, 16, 0xd23ce0ff), rect(tx + 38, my + 2, seg * full, 6, 0xffa8f8a0), rect(tx + 38, my + 15, seg * full, 3, 0x5a006e60); if (full < 10) rect(tx + 38 + seg * full, my + 2, seg * (e - full), 16, 0xffa0fa73); for (int i = 1; i < 10; i++) rect(tx + 37.5f + seg * i, my + 2, 1.5f, 16, 0x120610ff);
  ell(tx + 24, my + 9, 17, 19, 0x4a0a5aff); ell(tx + 24, my + 9, 15, 17, 0xc636d2ff); ell(tx + 20, my + 3, 9, 8, 0xff9cf870); ltf(20, tx + 24, my + 10, AC, WHITE, "%d", full); if (full == 10) lt(9, tx + 38 + (mw - 4) / 2, my + 10, AC, 0xfff0ffff, "MAX"); if (h->shake > 0) h->shake -= dt;
}
static void who_tag(const CrProf *p, const CrProf *p2, float x, float y, float w, bool mine) {
  const float h = p2 ? 56 : 48; rrect(x, y + 4, w, h, 9, 0x0a0a1480, 0x0a0a1480); box2(x, y, w, h, 9, CINK, mine ? 0x3a7ad8ff : 0xd8443cff, mine ? 0x23529cff : 0x9a2620ff); rect(x + 8, y + 2.5f, w - 16, 2, 0xffffff38); char b[48];
  if (p2) { lt_fit(16, x + 12, y + 17, w - 24, AL, WHITE, p->name); lt_fit(16, x + 12, y + 38, w - 24, AL, 0xe8e8ffff, p2->name); return; }
  lt_fit(18, x + 12, y + 16, w - 24, AL, WHITE, p->name); icon_(IC_TROPHY, x + 19, y + 34, 15, WHITE); snprintf(b, sizeof b, "%d", p->tr); lt(14, x + 30, y + 34, AL, WHITE, b); snprintf(b, sizeof b, "Lv %d", p->kl); lt(14, x + w - 12, y + 34, AR, 0xffe7b0ff, b);
}
static void crown_box(float x, float y, int n, bool mine) { rrect(x, y + 3, 62, 34, 7, 0x0a0a1490, 0x0a0a1490); box2(x, y, 62, 34, 7, 0x1b1b26ff, mine ? 0x6ab8ffff : 0xff7a6aff, mine ? 0x2a6ad0ff : 0xc82a24ff); icon_(IC_WHITE, x + 19, y + 17, 23, WHITE); ltf(21, x + 45, y + 18, AC, WHITE, "%d", n); }
static void info(void) {
  float c; bool ot; CrPhase ph; int cr[2]; clock_(&c, &ot, &ph, cr); float x, w; corner(0, &x, &w); const float y0 = 22;
  who_tag(&O.opp, O.duo ? &O.opp2 : NULL, x, y0, w, false); const float y = y0 + (O.duo ? 66 : 58), cx = x + w - 66; const int s = fmaxf(0, ceilf(c));
  const float tw = w - 76; box2(x, y, tw, 52, 8, 0x1b1b26ff, 0x3c3c4eff, 0x2b2b38ff); rrect(x + 2, y + 2, tw - 4, 17, 5, ot ? 0xd8302aff : 0x46465aff, ot ? 0xd8302aff : 0x46465aff); lt_fit(12, x + tw / 2, y + 11, tw - 8, AC, ot ? WHITE : 0xffd0a0ff, ph == CP_TB ? "Tiebreaker" : ot ? "Overtime" : "Time left"); ltf(26, x + tw / 2, y + 36, AC, WHITE, "%d:%02d", s / 60, s % 60);
  crown_box(cx, y + 2, cr[1 - O.side], false); crown_box(cx, y + 46, cr[O.side], true);
  if ((ot || c <= 60) && ph == CP_PLAY) { const float b = sinf(fmod(now * 5, TAU)) * 3, X = x + 24, Y = y + 74 + b; { ell(X, Y, 22, 25, 0x4a0a5aff); ell(X, Y, 20, 23, 0xc636d2ff); ell(X - 5, Y - 7, 11, 10, 0xff9cf870); lt(19, X, Y, AC, WHITE, ot && c <= 60 ? "x3" : "x2"); } }
  if (!emo_) {
    who_tag(&O.me, O.duo ? &O.mate : NULL, x, 404 - (O.duo ? 8 : 0), w, true);
    if (O.feed) { static const char *const V[5] = {"", "Speed: 1x", "Speed: 2x", "", "Speed: 4x"}; if (cbtn(x, 340, fminf(w - 54, 130), 40, CB_BLUE, !ended, V[speed_]) || (!ended && any.down & B_MINUS)) speed_ = speed_ == 4 ? 1 : speed_ * 2; }
    else if (!O.watch) { if (cbtn(x, 340, fminf(w - 54, 130), 40, CB_BLUE, !ended, "Emotes")) emo_ = true, ui_refocus(); }
    if (cbtn(x + w - 46, 340, 46, 40, CB_GREY, !ended, "+")) { menu_ = true; sure = false; ui_refocus(); }
    if (O.duo && !O.watch) { const Hand m = {.side = O.side, .seat = !O.seat}; const s8 *q = hand_of(&m); lt(12, x + 2, 284, AL, 0xffe7b0ff, "Partner’s cards"); for (int i = 0; i < 4; i++) if (q[i] >= 0) card_(q[i], x + i * 34, 293, 30, 0); }
    else if (!O.watch && !O.feed && SIDE > 250) { static const char *const T[3] = {"A: pick a card, then place it", "+ Pad or C and Z: next card", "− emotes    + menu"}; for (int i = 0; i < 3; i++) lt(12, x + 2, 256 + i * 20, AL, 0xffffffb0, T[i]); }
  }
}
static bool rate_ok(void) { int n = 0; for (int i = 0; i < 4; i++) n += now - chat_at[i] < 6 && chat_at[i]; if (n >= 4) { toast("Slow down a little", 1.8f); return false; } for (int i = 0; i < 4; i++) if (!(now - chat_at[i] < 6 && chat_at[i])) { chat_at[i] = now; break; } return true; }
void fight_bubble(int s, int k, const char *t) {
  if (!going_ || (s && muted) || (k < 0 && !(t && *t))) return; if (k >= EMOTES) return;
  bub[s].em = k; bub[s].at = now; bub[s].till = now + (k < 0 ? 4.5 : 2.6); if (k < 0) { char *r = ui_readable(t); snprintf(bub[s].s, sizeof bub[s].s, "%.180s", r ? r : ""); free(r); if (!bub[s].s[0]) bub[s].till = 0; } snd("emote");
}
static void say(int k, const char *t) { if (!rate_ok()) return; emo_ = false; fight_bubble(0, k, t); if (O.mode == FM_BOT) { bot_says = now + 1.3; bot_what = -1; if (k >= 0 && rand() & 1) bot_says = 0; } else cr_net_say(k, t); }
static void emotes(void) {
  float x, w; corner(0, &x, &w); panel_(x - 4, 150, w + 8, 314); const u8 *e = cr_my_emotes(); int k = 0; const float s = (w - 24) / 4; ui_first();
  for (int i = 0; i < 4; i++) { float g = 0; const float X = x + 3 + i * (s + 6), Y = 160; if (ui_hot(X, Y, s, 46, &g, NULL)) say(e[i], NULL); rrect(X, Y + 3, s, 46, 9, CINK, CINK); box2(X, Y, s, 46, 9, CINK, WHITE, lerpc(0xe4eaf2ff, 0xfff2b0ff, g)); emoji(crEmotes[e[i]].em, X + s / 2, Y + 23, 32, 1); }
  static const char *const Q[7] = {"gl", "wp", "wow", "ty", "oops", "gg", "close"};
  for (k = 0; k < 7; k++) { float g = 0; const int c = emote_ix(Q[k]); const float X = x + 3 + (k & 1) * (w / 2), Y = 216 + (k >> 1) * 38, W = w / 2 - 6; if (ui_hot(X, Y, W, 31, &g, NULL)) say(c, NULL); rrect(X, Y + 3, W, 31, 8, CINK, CINK); box2(X, Y, W, 31, 8, CINK, WHITE, lerpc(0xe4eaf2ff, 0xfff2b0ff, g)); text_fit(FX, 14, X + W / 2, Y + 16, W - 8, AC, 0x222222ff, crEmotes[c].t); }
  if (cbtn(x + 3, 374, w * .58f, 34, CB_BLUE, true, "Write")) { typing = true; kb_open("Message", "", 60, KB_TEXT); } if (cbtn(x + w * .62f + 3, 374, w * .38f - 6, 34, CB_GREY, true, muted ? "Unmute" : "Mute")) { muted = !muted; toast(muted ? "Opponent muted" : "Opponent unmuted", 1.8f); }
  if (cbtn(x + 3, 418, w - 6, 34, CB_RED, true, "Close")) emo_ = false;
}
static void bubbles(void) {
  for (int s = 0; s < 2; s++) {
    if (now > bub[s].till) continue; const V *k = NULL; for (int i = 0; i < nv; i++) if (view[i].k == 't' && view[i].c == CR_KING && (view[i].side == O.side) == !s) k = &view[i];
    const float x = k ? sx(k->x) : gW / 2, y = s ? (k ? sy(k->y) : 60) + 66 : (k ? sy(k->y) : 430) - TS * 3.6f - 8, in = fmin(1, (now - bub[s].at) * 5); const int em = bub[s].em; gfx_push(x, y - 14, .4f + .6f * in, fmin(1, (bub[s].till - now) * 4));
    if (em >= 0 && crEmotes[em].em >= 0) emoji(crEmotes[em].em, 0, 0, 50, 1);
    else { const char *t = em >= 0 ? crEmotes[em].t : bub[s].s; const Font f = em >= 0 ? FX : FY; const float px = em >= 0 ? 17 : 15, W = fminf(230, text_w(f, px, t)); const int n = text_lines(f, px, 232, t); const float h = 18 + n * 18 - 6; rrect(-W / 2 - 12, -h / 2 - 2, W + 24, h + 4, 12, 0x1b1b26ff, 0x1b1b26ff); rrect(-W / 2 - 10, -h / 2, W + 20, h, 10, WHITE, WHITE); text_wrap_mid(f, px, 0, -(n - 1) * 9, 234, 18, 4, 0x222222ff, t); }
    gfx_pop();
  }
}
static void versus(void) {
  const float t = now - started; if (t > 2.65f) return; const float a = t > 2.2f ? 1 - (t - 2.2f) / .45f : 1; gfx_push(0, 0, 1, a); rect(0, 0, gW, GH, 0x1b1b26ff);
  if (O.two && !O.duo) {                           // the two sides of the screen, as the boards will be
    const float half = gW / 2, cw = fminf(58, half / 5.2f); for (int i = 0; i < 2; i++) { const CrProf *p = i ? &O.opp : &O.me; const float x = i ? half + 3 : 0, mid = x + (half - 3) / 2; vgrad(x, 0, half - 3, GH, i ? 0xd8443cff : 0x3a7ae0ff, i ? 0xb02a24ff : 0x2458b0ff); lt_fit(32, mid, 110, half - 50, AC, WHITE, p->name); for (int k = 0; k < 8; k++) card_(p->deck[k], mid - 2 * (cw + 6) + k % 4 * (cw + 6) + 3, 300 + k / 4 * (cw * 1.25f + 8), cw, 0); }
    const float k = fminf(1, t * 2.2f); gfx_push(gW / 2, 220, .3f + .7f * sinf(k * 1.5708f) * (1 + .15f * sinf(k * 3.14f)), 1); lt(76, 0, 0, AC, GOLDY, "VS"); gfx_pop(); gfx_pop(); return;
  }
  vgrad(0, 0, gW, 236, 0xd8443cff, 0xb02a24ff); vgrad(0, 244, gW, 236, 0x3a7ae0ff, 0x2458b0ff); char b[80];
  for (int i = 0; i < 2; i++) { const CrProf *p = i ? &O.me : &O.opp, *q = O.duo ? i ? &O.mate : &O.opp2 : NULL; const float y = i ? 390 : 74; if (q) snprintf(b, sizeof b, "%s & %s", p->name, q->name); else snprintf(b, sizeof b, "%s", p->name); lt_fit(36, gW / 2, y - (i ? 74 : 0), gW - 80, AC, WHITE, b); snprintf(b, sizeof b, "%d · Lv %d", p->tr, p->kl); const float w = text_w(FX, 22, b); icon_(IC_TROPHY, gW / 2 - w / 2 - 14, y + (i ? -38 : 38), 24, WHITE); lt(22, gW / 2 + 2, y + (i ? -38 : 38), AC, WHITE, b); }
  if (!O.two) for (int i = 0; i < 8; i++) card_(O.me.deck[i], gW / 2 - 8 * 29 + i * 58 + 3, 388, 52, 0);
  const float k = fminf(1, t * 2.2f); gfx_push(gW / 2, 240, .3f + .7f * sinf(k * 1.5708f) * (1 + .15f * sinf(k * 3.14f)), 1); lt(76, 0, 0, AC, GOLDY, "VS"); gfx_pop(); gfx_pop();
}
static void crowns_row(float y, int n, bool red) { for (int i = 0; i < 3; i++) icon_(i < n ? red ? IC_RED : IC_BLUE : IC_WHITE, gW / 2 - 56 + i * 56, y, 48, i < n ? WHITE : 0xffffff2a); }
static void graph(float x, float y, float w, float h) {
  rrect(x, y, w, h, 9, 0x05142899, 0x05142899); const float X0 = x + 10, W = w - 24, Y0 = y + 8, HH = h - 50, tm = fmaxf(180, gr.t[gr.n - 1]); char b[64];
  for (int v = 0; v <= 10; v += 5) { const float Y = Y0 + HH * (1 - v / 10.f); rect(X0, Y, W, 1, 0xffffff20); snprintf(b, sizeof b, "%d", v); text(FY, 10, x + w - 3, Y + 4, AR, 0xc8e1ffb0, b); }
  for (int t = 60; t < tm; t += 60) { const float X = X0 + W * t / tm; rect(X, Y0, 1, HH, 0xffffff16); snprintf(b, sizeof b, "%d:00", t / 60); text(FY, 10, X, Y0 + HH + 8, AC, 0xc8e1ffb0, b); }
  if (tm > 120) rect(X0 + W * 120 / tm, Y0, W * (fminf(tm, 180) - 120) / tm, HH, 0xff8cf416); static float p[CR_GRAPH][2];
  for (int k = 0; k < 2; k++) { const float *v = k ? gr.me : gr.op; for (int i = 0; i < gr.n; i++) { p[i][0] = X0 + W * gr.t[i] / tm; p[i][1] = Y0 + HH * (1 - fminf(10, v[i]) / 10); } gfx_once(true); stroke((const float (*)[2])p, gr.n, 2, k ? 0xff8cf4ff : 0xffb36aff, NULL); gfx_once(false); }
  const float ky = y + h - 24; rect(x + 12, ky, 10, 3, 0xff8cf4ff); snprintf(b, sizeof b, "%s (spent %d)", O.watch ? "Bottom" : O.two && !O.duo ? O.me.name : "You", gr.spent_me); text_fit(FY, 12, x + 27, ky + 2, w / 2 - 28, AL, 0xcfe6ffff, b);
  rect(x + w / 2 + 4, ky, 10, 3, 0xffb36aff); snprintf(b, sizeof b, "%s (spent %d)", O.watch ? "Top" : O.two && !O.duo ? O.opp.name : "Opponent", gr.spent_op); text_fit(FY, 12, x + w / 2 + 19, ky + 2, w / 2 - 24, AL, 0xcfe6ffff, b);
  if (!O.watch && !(O.two && !O.duo)) { if (gr.leak >= 1) snprintf(b, sizeof b, "Full Mana for %ds (wasted)", (int)(gr.leak + .5f)); else strcpy(b, "No Mana wasted. Nice!"); text(FY, 12, x + w / 2, ky + 16, AC, 0xcfe6ffff, b); }
}
static void result(void) {
  if (now - over_at < 1.6) return; const int me = O.side; char b[90];
  if (!shown) { shown = true; fin.out = outcome; fin.mine = crowns_[me]; fin.theirs = crowns_[1 - me]; fin.left = left_; fin.crowns[0] = crowns_[0]; fin.crowns[1] = crowns_[1]; fin.rec = recs; fin.graph = &gr; rew = meta_end(&O, &fin); snd(outcome > 0 ? "win" : "lose"); ui_nav(true); ui_refocus(); }
  const float in = fmin(1, (now - over_at - 1.6) * 4); rect(0, 0, gW, GH, 0x0a1e3c00 | (u32)(in * 225)); ui_nav(true);
  if (O.duo) snprintf(b, sizeof b, "%s & %s", O.opp.name, O.opp2.name); else snprintf(b, sizeof b, "%s", O.opp.name); lt_fit(22, gW / 2, 36, gW - 80, AC, WHITE, b); crowns_row(72, crowns_[1 - me], true);
  const bool odd = O.watch || (O.two && !O.duo); if (odd) snprintf(b, sizeof b, outcome ? "%s wins!" : "Draw", outcome > 0 ? O.me.name : O.opp.name); else strcpy(b, outcome > 0 ? "Winner!" : outcome ? "Defeat" : "Draw"); gfx_push(gW / 2, 121, .6f + .4f * sinf(in * 1.5708f), 1); lt_fit(46, 0, 0, gW - 80, AC, GOLDY, b); gfx_pop();
  crowns_row(168, crowns_[me], false); if (O.duo) snprintf(b, sizeof b, "%s & %s", O.me.name, O.mate.name); else snprintf(b, sizeof b, "%s", O.me.name); lt_fit(22, gW / 2, 205, gW - 80, AC, WHITE, b);
  struct { int ic; char s[48]; } it[5]; int n = 0; if (rew.has_tr) { it[n].ic = IC_TROPHY; snprintf(it[n++].s, 48, "%s%d", rew.tr > 0 ? "+" : "", rew.tr); } if (rew.gold) { it[n].ic = IC_COIN; snprintf(it[n++].s, 48, "+%d", rew.gold); } if (rew.xp) { it[n].ic = -1; snprintf(it[n++].s, 48, "XP +%d", rew.xp); } if (rew.chest >= 0) { it[n].ic = -2; snprintf(it[n++].s, 48, "%s", crChests[rew.chest].n); }
  float W = 0; for (int i = 0; i < n; i++) W += text_w(FX, 20, it[i].s) + (it[i].ic == -1 ? 24 : 50) + 10; float x = gW / 2 - (W - 10) / 2; for (int i = 0; i < n; i++) { const float w = text_w(FX, 20, it[i].s) + (it[i].ic == -1 ? 24 : 50); rrect(x, 224, w, 38, 9, 0x051428a0, 0x051428a0); if (it[i].ic >= 0) icon_(it[i].ic, x + 22, 243, 24, WHITE); else if (it[i].ic == -2) chest(rew.chest, false, x + 22, 242, 34, 1); lt(20, x + w - 12, 243, AR, WHITE, it[i].s); x += w + 10; }
  const bool g = gr.n > 4; const float gw = g ? fminf(300, gW * .42f) : 0, tw = g ? fminf(340, gW - 60 - gw - 16) : gW - 120, L = gW / 2 - (gw + tw + (g ? 16 : 0)) / 2, X = L + gw + (g ? 16 : 0), mid = X + tw / 2; float y = 284;
  if (g) graph(L, 274, gw, 130);
  if (rew.text[0]) { lt_fit(16, mid, y, tw, AC, 0xbfe0ffff, rew.text); y += 22; } for (int i = 0; i < 6; i++) if (rew.lines[i][0]) { lt_fit(15, mid, y, tw, AC, 0xffe7b0ff, rew.lines[i]); y += 20; }
  if (rew.tip[0]) { const int room = (408 - y + 8) / 18; if (room > 1) { const int k = text_lines(FY, 14, tw - 36, rew.tip); const int m = k < room ? k : room; rrect(X, y - 8, tw, m * 17 + 10, 9, 0xffe27a2e, 0xffe27a2e); emoji(EI_TIP, X + 16, y + 4, 20, 1); text_wrap(FY, 14, X + 30, y + 5, tw - 36, 17, m, 0xfff3c8ff, rew.tip); } }
  ui_first(); if (cbtn(gW / 2 - 90, 412, 180, 48, CB_BLUE, now - over_at > 2, "OK")) { cr_net_leave(); cr_after(&O, &fin, &rew); fight_leave(); }
}
static void menu(void) {
  dim(.72f); const float w = 380, x = gW / 2 - w / 2; panel_(x, 110, w, 262); const bool net = O.mode != FM_BOT || O.watch; lt(28, gW / 2, 142, AC, WHITE, O.feed ? "Replay" : O.watch ? "TV Royale" : net ? "Menu" : "Paused");
  text_wrap_mid(FY, 16, gW / 2, 180, w - 40, 20, 3, 0xe0f0ffff, O.feed || O.watch ? "Leaving doesn’t change anything for the players." : sure ? "Are you sure? Leaving now counts as a defeat." : net ? "The battle keeps going online while this is open." : "The battle waits until you go on.");
  ui_first(); if (cbtn(gW / 2 - 130, 226, 260, 48, CB_YEL, true, "Resume") || any.down & (B_B | B_PLUS)) { menu_ = false; return; }
  if (cbtn(gW / 2 - 130, 300, 260, 44, CB_RED, true, O.feed || O.watch ? "Leave" : sure ? "Yes, leave" : "Leave the battle")) {
    if (O.feed || O.watch || (O.two && !O.duo)) { cr_net_leave(); cr_after(&O, NULL, NULL); fight_leave(); return; }
    if (!sure) { sure = true; return; }
    float c; bool ot; CrPhase ph; int cr[2]; clock_(&c, &ot, &ph, cr); cr[1 - O.side] = 3; menu_ = false; if (O.mode == FM_HOST) { fight_finish(1 - O.side, cr, false); } else { ended = true; over_at = now; outcome = -1; crowns_[0] = cr[0]; crowns_[1] = cr[1]; cr_net_leave(); }
  }
}

static void control(Hand *h) {
  const s8 *hh = hand_of(h); h->over = false; if (ended) return;
  for (int i = 0; i < 4; i++) {
    if (!(h->mask >> i & 1) || !pads[i].on) continue; Pad *p = &pads[i];
    const u32 d = p->down; int step = 0;
    if (!p->ir) {
      if (h->sel < 0) h->sel = 0;
      if (p->repeat & (B_UP | B_DOWN | B_LEFT | B_RIGHT)) { float x = (p->x - OX) / TS, y = (p->y - OY) / TS; if (!p->ptr || x < 0 || x > 18 || y < 0 || y > 32) { x = 9; y = 22; } else { x = floorf(x) + .5f; y = floorf(y) + .5f; if (p->repeat & B_LEFT) x--; if (p->repeat & B_RIGHT) x++; if (p->repeat & B_UP) y--; if (p->repeat & B_DOWN) y++; } input_warp(i, OX + fmaxf(.5f, fminf(17.5f, x)) * TS, OY + fmaxf(.5f, fminf(30.5f, y)) * TS); }
      if (d & (B_C | B_B | B_1)) step = 1; if (d & B_Z) step = -1;
    } else { if (d & (B_RIGHT | B_DOWN | B_C | B_1)) step = 1; if (d & (B_LEFT | B_UP | B_Z | B_2)) step = -1; if (d & B_B) h->sel = -1; }
    if (step) { for (int k = 0; k < 4; k++) { h->sel = h->sel < 0 ? (step > 0 ? 0 : 3) : (h->sel + step) & 3; if (hh[h->sel] >= 0) break; } snd("click"); }
    if (h->sel < 0 || hh[h->sel] < 0 || !p->ptr) continue;
    const bool in = p->x > OX - 4 && p->x < OX + 18 * TS + 4 && p->y > OY - 10; if (!in) continue;
    float x = (p->x - OX) / TS, y = (p->y - OY) / TS; if (flip_()) { x = 18 - x; y = 32 - y; } h->over = true; h->at = place(h->side, hh[h->sel], x, y);
    bool go = (d & (B_A | (p->ir ? 0 : B_2))) != 0; if (h->drag == i && !(p->held & (B_A | B_2))) { if (hypotf(p->x - h->dx, p->y - h->dy) > 12) go = true; }
    if (go) { const bool ok = put(h); if (ok && p->ir) h->sel = -1; h->drag = -1; if (ok) { h->over = false; rumble(i, 3); } }
  }
  if (h->drag >= 0 && !(pads[h->drag].held & (B_A | B_2))) h->drag = -1;
}
static int by_y(const void *a, const void *b) { const V *p = &view[*(const s16 *)a], *q = &view[*(const s16 *)b]; return p->sy < q->sy ? -1 : p->sy > q->sy; }
static void board(const Hand *own, float X, float Y) {
  gfx_push(X, Y, 1, 1); Tex *bg = cr_field(O.arena);
  if (bg) { const float q = TS / 14.5f, x0 = OX - 297.5f * q, y0 = OY - 20 * q, x1 = x0 + 856 * q, y1 = y0 + 480 * q; float a[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; tex_part(bg, a, 0, 0, 1, 1, WHITE); if (y0 > 0) { float t[4][2] = {{x0, 0}, {x1, 0}, {x1, y0 + 1}, {x0, y0 + 1}}; tex_part(bg, t, 0, .06f, 1, .002f, WHITE); } if (y1 < GH) { float t[4][2] = {{x0, y1 - 1}, {x1, y1 - 1}, {x1, GH}, {x0, GH}}; tex_part(bg, t, 0, .998f, 1, .94f, WHITE); } } else rect(vl, 0, vr - vl, GH, 0x4f7a2eff); water();
  for (int i = 0; i < nv; i++) if (view[i].k == 's' && cr_def(view[i].c)->sp.dur) cloud(&view[i]);
  for (int i = 0; i < nfx; i++) if (fx[i].k == F_BOOM && is(fx[i].bk, "freeze")) { const Fx *f = &fx[i]; const float x = sx(f->x), y = sy(f->y), r = f->r * TS, a = fminf(1, (f->dur - f->t) / .4f) * .9f; ell(x, y, r, r, al(0xb4e6ff59, a)); ring(x, y, r, r, 1.6f, al(0xffffffb3, a), 0, TAU); for (int k = 0; k < 8; k++) spr_turn(&crFly, FLY_FREEZE, x + cosf(k * .785f) * r * .6f, y + sinf(k * .785f) * r * .6f, TS * .5f, 0, al(WHITE, a)); }
  if (nh && own->over && own->sel >= 0) zone(own, own->at.c);
  s16 o[CR_ENTS]; for (int i = 0; i < nv; i++) { o[i] = i; view[i].sy = sy(view[i].y) + (view[i].air ? 1e4f : 0); } qsort(o, nv, sizeof *o, by_y);
  for (int i = 0; i < nv; i++) if (view[i].k != 's') shadow_(&view[i]);
  for (int i = 0; i < nv; i++) { const V *v = &view[o[i]]; if (v->k == 't') tower(v); else if (v->k != 's') unit(v); else if (cr_def(v->c)->sp.log) log_(v); }
  int n = 0; for (int i = 0; i < nbeam; i++) { if (beam[i].until < now) continue; const V *a = by_id(beam[i].a), *t = by_id(beam[i].tg); if (a && t) { static const Col C[3] = {0xff5a28cc, 0xffa028e6, 0xfff096f2}; const float y1 = sy(a->y) - TS * 1.35f, y2 = sy(t->y) - (t->air ? TS * .95f : 0) - TS * .4f; ln(sx(a->x), y1, sx(t->x), y2, TS * (.12f + beam[i].lvl * .08f), C[beam[i].lvl > 2 ? 2 : beam[i].lvl]); ln(sx(a->x), y1, sx(t->x), y2, 1, WHITE); } beam[n++] = beam[i]; } nbeam = n;
  effects(); for (int i = 0; i < nv; i++) bars(&view[o[i]]);
  n = 0; for (int i = 0; i < ntxt; i++) { txt[i].t += dt; if (txt[i].t >= 1.1f) continue; lt(13, sx(txt[i].x), sy(txt[i].y) - TS * (1.4f + txt[i].t), AC, al(0xff8cf4ff, 1 - txt[i].t / 1.1f), txt[i].s); txt[n++] = txt[i]; } ntxt = n;
  for (const Hand *h = own; h && nh; h = NULL) { if (!h->over || h->sel < 0 || ended) continue; const Place *p = &h->at; const CrDef *d = cr_def(p->c); ghost(h, p->c, p->x, p->y, p->ok ? .6f : .3f, !p->ok); name_tag(d->name, sx(p->x), sy(p->y) - (d->type == CT_SPELL ? d->sp.log ? TS * .6f : (d->sp.r ? d->sp.r : 1) * TS + TS * .55f : TS * 2.6f), p->ok ? 0x141e32d9 : 0x781e1ed9, 1); }
  for (int i = 0; i < nfx; i++) if (fx[i].k == F_GHOST) ghost(own, fx[i].c, fx[i].x, fx[i].y, .45f, false);
  gfx_pop();
}
void fight_frame(void) {
  now = secs(); dt = fmin(.05, now - (last ? last : now)); cr_net_frame(now < intro_until); if (!going_) return;
  if (nh == 2) for (int i = 0; i < 4; i++) if (pads[i].on && !((H[0].mask | H[1].mask) >> i & 1)) {       // one that woke up late, or came back
    int c[2] = {0, 0}; for (int k = 0; k < 4; k++) if (pads[k].on) for (int j = 0; j < 2; j++) c[j] += H[j].mask >> k & 1;
    H[c[1] < c[0]].mask |= 1 << i;
  }
  ui_nav(menu_ || emo_ || shown || typing); ui_block(typing || (menu_ && !typing));
  run(); if (!going_) return;
  if (O.mode == FM_GUEST) view_snaps(); else view_sim();
  for (int i = 0; i < nh; i++) if (!menu_ && !emo_ && !typing) { set_view(i); control(&H[i]); }
  if (!ended && !typing && !menu_) { if (any.down & B_PLUS) { menu_ = true; sure = false; ui_refocus(); } else if (any.down & B_MINUS && nh == 1 && !O.watch) { emo_ = !emo_; ui_refocus(); } else if (emo_ && any.down & B_B) emo_ = false; }
  float X = 0, Y = 0; if (shake > 0) { shake -= dt; X = ((rand() & 255) / 255.f - .5f) * 14 * shake; Y = ((rand() & 255) / 255.f - .5f) * 14 * shake; }
  if (nh == 2) {
    const float d = dt; for (int i = 0; i < 2; i++) { set_view(i); gfx_clip_x(vl, vr); board(&H[i], X, Y); dt = 0; } dt = d; gfx_clip_x(0, gW); ui_block(menu_ || typing); for (int i = 0; i < 2; i++) hand_strip(&H[i], i); middle(); set_view(0);
  } else { set_view(0); board(&H[0], X, Y); ui_block(menu_ || typing); if (nh) hand_draw(&H[0], 1); info(); if (emo_) emotes(); bubbles(); }
  { const float t = now - ban.at; if (t < 2.2f) { const float a = t < .26f ? t / .26f : t > 1.76f ? (2.2f - t) / .44f : 1; gfx_push(gW / 2, 196, t < .26f ? 2 - t / .26f : 1, a); lt(40, 0, 0, AC, ban.c, ban.a); if (ban.b[0]) lt(20, 0, 34, AC, ban.c, ban.b); gfx_pop(); } }
  static bool said; if (now - started < 2.2) said = false; else if (!said) { said = true; if (!ended) { banner("Battle!", NULL, GOLDY); snd("deploy"); } }
  versus(); ui_block(typing); if (ended) result(); if (!going_) return; if (menu_) menu(); if (!going_) return;
  ui_block(false); if (typing) { char b[204]; const int k = kb_frame(b); if (k) typing = false; if (k == 1) { char *s = b; while (*s == ' ') s++; b[60 + (s - b)] = 0; if (*s) say(-1, s); } }
  if (now < toast_till) { float px = 17, cx = gW / 2, y = 78; if (toast_h >= 0) { set_view(toast_h); cx = OX + 9 * TS; y = 150; px = gW > 700 ? 16 : 14; set_view(0); } const float w = text_w(FX, px, toast_) + 28; rrect(cx - w / 2 - 2, y - 18, w + 4, 36, 10, 0x061c34ff, 0x061c34ff); rrect(cx - w / 2, y - 16, w, 32, 9, 0x0a1428eb, 0x0a1428eb); lt(px, cx, y, AC, WHITE, toast_); }
}
