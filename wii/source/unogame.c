#include "unogame.h"
#include <stdio.h>
#include <string.h>

const UnoMode uno_modes[3] = {
  {"classic", "Classic", "The original. Match colour, number or symbol. First to 500 points.", 10, 500, 0, false},
  {"nomercy", "No Mercy", "Stack the +2/+4/+6/+10, 0s pass hands, 7s swap. Hit 25 cards and you're OUT.", 8, 1000, 25, true},
  {"flip", "Flip", "Light side & dark side. A Flip card turns the whole deck over: darker colours, harsher cards.", 10, 500, 0, false},
};
static const char LIGHT[] = "rygb", DARK[] = "oput";
int (*uno_rnd)(int n);
const char *uno_colors(const Uno *u) { return u->side ? DARK : LIGHT; }

static int ncards;
static void add(UFace *to, int *n, char c, int k, int num, int rev) { to[(*n)++] = (UFace){c, k, num, rev}; }
static void build(Uno *u) {
  static UFace li[UNO_CARDS], da[UNO_CARDS];
  int a = 0, b = 0;
  if (u->mode == U_FLIP) {
    for (int c = 0; c < 4; c++) { add(li, &a, LIGHT[c], K_NUM, 0, 0); for (int n = 1; n < 10; n++) for (int i = 0; i < 2; i++) add(li, &a, LIGHT[c], K_NUM, n, 0); }
    for (int c = 0; c < 4; c++) { add(da, &b, DARK[c], K_NUM, 0, 0); for (int n = 1; n < 10; n++) for (int i = 0; i < 2; i++) add(da, &b, DARK[c], K_NUM, n, 0); }
    for (int c = 0; c < 4; c++) for (int i = 0; i < 2; i++) { add(li, &a, LIGHT[c], K_DRAW, 1, 0); add(li, &a, LIGHT[c], K_SKIP, 0, 0); add(li, &a, LIGHT[c], K_REV, 0, 0); add(li, &a, LIGHT[c], K_FLIP, 0, 0); }
    for (int c = 0; c < 4; c++) for (int i = 0; i < 2; i++) { add(da, &b, DARK[c], K_DRAW, 5, 0); add(da, &b, DARK[c], K_SKIPALL, 0, 0); add(da, &b, DARK[c], K_REV, 0, 0); add(da, &b, DARK[c], K_FLIP, 0, 0); }
    for (int i = 0; i < 4; i++) { add(li, &a, 'w', K_WILD, 0, 0); add(li, &a, 'w', K_WILDDRAW, 2, 0); add(da, &b, 'w', K_WILD, 0, 0); add(da, &b, 'w', K_WILDCOLOR, 0, 0); }
    for (int s = 0; s < 2; s++) { UFace *f = s ? da : li; for (int i = (s ? b : a) - 1; i > 0; i--) { int j = uno_rnd(i + 1); UFace t = f[i]; f[i] = f[j]; f[j] = t; } }
  } else {
    bool hard = u->mode == U_NOMERCY;
    for (int c = 0; c < 4; c++) {
      for (int i = 0; i < (hard ? 2 : 1); i++) add(li, &a, LIGHT[c], K_NUM, 0, 0);
      for (int n = 1; n < 10; n++) for (int i = 0; i < 2; i++) add(li, &a, LIGHT[c], K_NUM, n, 0);
      for (int i = 0; i < 2; i++) { add(li, &a, LIGHT[c], K_SKIP, 0, 0); add(li, &a, LIGHT[c], K_REV, 0, 0); add(li, &a, LIGHT[c], K_DRAW, 2, 0); }
      if (hard) { add(li, &a, LIGHT[c], K_SKIPALL, 0, 0); add(li, &a, LIGHT[c], K_DRAW, 4, 0); add(li, &a, LIGHT[c], K_DISCARDALL, 0, 0); }
    }
    if (hard) {
      for (int i = 0; i < 4; i++) add(li, &a, 'w', K_WILD, 0, 0);
      for (int i = 0; i < 2; i++) { add(li, &a, 'w', K_WILDDRAW, 6, 0); add(li, &a, 'w', K_WILDCOLOR, 0, 0); }
      add(li, &a, 'w', K_WILDDRAW, 10, 0);
      for (int i = 0; i < 2; i++) add(li, &a, 'w', K_WILDDRAW, 4, 1);
    } else for (int i = 0; i < 4; i++) { add(li, &a, 'w', K_WILD, 0, 0); add(li, &a, 'w', K_WILDDRAW, 4, 0); }
    memcpy(da, li, sizeof da);
  }
  ncards = a;
  u->round++;
  for (int i = 0; i < a; i++) { u->card[i].f[0] = li[i]; u->card[i].f[1] = da[i]; snprintf(u->card[i].id, sizeof u->card[i].id, "w%dc%d", u->round % 1000, i); u->draw[i] = i; }
  u->ndraw = a;
}
static void shuffle(uint8_t *a, int n) { for (int i = n - 1; i > 0; i--) { int j = uno_rnd(i + 1); uint8_t t = a[i]; a[i] = a[j]; a[j] = t; } }

int uno_alive(const Uno *u) { int n = 0; for (int i = 0; i < u->np; i++) n += u->p[i].alive; return n; }
int uno_next(const Uno *u, int i, int step) {
  for (int k = 0; k < u->np; k++) { i = (i + step + u->np) % u->np; if (u->p[i].alive) break; }
  return i;
}
static void refill(Uno *u) {
  if (u->ndisc <= 1) return;
  int top = u->disc[u->ndisc - 1], n = u->ndisc - 1;
  memcpy(u->draw, u->disc, n);
  shuffle(u->draw, n);
  u->ndraw = n; u->disc[0] = top; u->ndisc = 1;
}
static int pop(Uno *u) { if (!u->ndraw) refill(u); return u->ndraw ? u->draw[--u->ndraw] : -1; }
static void mercy(Uno *u, int pi) {
  if (!uno_modes[u->mode].mercy || !u->p[pi].alive || u->p[pi].n < uno_modes[u->mode].mercy) return;
  u->p[pi].alive = false; u->p[pi].out = true;
  u->ev.ev = EV_MERCY; u->ev.a = pi;
  if (uno_alive(u) <= 1) { for (int i = 0; i < u->np; i++) if (u->p[i].alive) u->champion = i; u->phase = U_GAME; }
}
void uno_give(Uno *u, int pi, int n) {
  UPlayer *p = &u->p[pi];
  for (int c; n-- && (c = pop(u)) >= 0;) p->hand[p->n++] = c;
  p->said = false;
  mercy(u, pi);
}
static void flip(Uno *u) {
  u->side ^= 1;
  const UFace *t = uno_top(u);
  u->color = uno_wild(t) ? uno_colors(u)[uno_rnd(4)] : t->c;
  u->ev.ev = EV_FLIP;
}
void uno_deal(Uno *u) {
  u->side = 0; u->dir = 1; u->pend = u->last = 0; u->swap = -1; u->chal.victim = -1; u->winner = -1;
  for (int i = 0; i < u->np; i++) { u->p[i].n = 0; u->p[i].said = false; }
  build(u);
  shuffle(u->draw, u->ndraw);
  u->ndisc = 0;
  for (int r = 0; r < 7; r++) for (int i = 0; i < u->np; i++) if (u->p[i].alive) u->p[i].hand[u->p[i].n++] = u->draw[--u->ndraw];
  for (;;) {
    int top = u->draw[--u->ndraw], k = uno_face(u, top)->k;
    if (k != K_WILDDRAW && k != K_WILDCOLOR) { u->disc[u->ndisc++] = top; break; }
    memmove(u->draw + 1, u->draw, u->ndraw++);                 // not to start with: back in, and mix again
    u->draw[0] = top;
    shuffle(u->draw, u->ndraw);
  }
  const UFace f = *uno_top(u);
  u->color = uno_wild(&f) ? LIGHT[uno_rnd(4)] : f.c;
  for (u->turn = 0; !u->p[u->turn].alive; u->turn++);
  u->phase = U_PLAY;
  // the first card counts for the first player
  if (f.k == K_SKIP || f.k == K_SKIPALL) u->turn = uno_next(u, u->turn, u->dir);
  else if (f.k == K_REV) { u->dir = -u->dir; if (uno_alive(u) > 2) u->turn = uno_next(u, u->turn, u->dir); }
  else if (f.k == K_DRAW) { uno_give(u, u->turn, f.n); u->turn = uno_next(u, u->turn, u->dir); }
  else if (f.k == K_FLIP) flip(u);
}
void uno_new(Uno *u, int mode) {
  u->mode = mode; u->target = uno_modes[mode].target; u->champion = -1; u->ev.ev = EV_NONE; u->before = 0;
  for (int i = 0; i < u->np; i++) { u->p[i].score = 0; u->p[i].alive = true; u->p[i].out = false; }
  uno_deal(u);
}
bool uno_can(const Uno *u, int card) {
  const UFace *f = uno_face(u, card), *t = uno_top(u);
  if (u->pend > 0) return uno_modes[u->mode].stack && (f->k == K_DRAW || f->k == K_WILDDRAW) && f->n > 0 && f->n >= u->last;
  if (f->k == K_FLIP || uno_wild(f) || f->c == u->color) return true;
  return f->k == K_NUM ? t->k == K_NUM && f->n == t->n : f->k == t->k;
}
int uno_legal(const Uno *u, int pi, uint8_t *pos) {
  int n = 0;
  for (int i = 0; i < u->p[pi].n; i++) if (uno_can(u, u->p[pi].hand[i])) pos[n++] = i;
  return n;
}
static int points(const UFace *f) {
  if (f->k == K_NUM) return f->n;
  if (uno_wild(f)) return 50;
  if (f->k == K_DRAW) return f->n >= 4 ? 40 : 20;
  return f->k == K_DISCARDALL || f->k == K_SKIPALL ? 30 : 20;
}
static void finish(Uno *u, int w) {
  for (int i = 0; i < u->np; i++) if (i != w && u->p[i].alive) for (int k = 0; k < u->p[i].n; k++) u->p[w].score += points(uno_face(u, u->p[i].hand[k]));
  u->winner = w; u->phase = U_ROUND;
  if (u->mode == U_NOMERCY ? uno_alive(u) <= 1 : u->p[w].score >= u->target) { u->champion = w; u->phase = U_GAME; }
}
static void take(UPlayer *p, int pos) { memmove(p->hand + pos, p->hand + pos + 1, --p->n - pos); }
void uno_play(Uno *u, int pi, int pos, char color) {
  UPlayer *p = &u->p[pi];
  bool stack = uno_modes[u->mode].stack, skip = false, again = false;
  int cd = p->hand[pos];
  const UFace f = *uno_face(u, cd);
  if (uno_wild(&f)) u->before = u->color;
  take(p, pos);
  u->disc[u->ndisc++] = cd;
  u->color = uno_wild(&f) ? (color ? color : uno_colors(u)[0]) : f.c;
  u->ev.ev = EV_PLAY; u->ev.a = pi; u->ev.b = cd;
  if (p->n != 1) p->said = false;
  if (!p->n) { finish(u, pi); return; }
  int nx = uno_next(u, pi, u->dir);
  switch (f.k) {
    case K_NUM:
      if (u->mode == U_NOMERCY && f.n == 0) {                  // everyone passes their hand on
        static uint8_t h[UNO_MAX][UNO_CARDS];
        int ids[UNO_MAX], n[UNO_MAX], m = 0;
        for (int i = 0; i < u->np; i++) if (u->p[i].alive) { memcpy(h[m], u->p[i].hand, UNO_CARDS); n[m] = u->p[i].n; ids[m++] = i; }
        for (int k = 0; k < m; k++) { UPlayer *to = &u->p[ids[(k + (u->dir == 1 ? 1 : m - 1)) % m]]; memcpy(to->hand, h[k], UNO_CARDS); to->n = n[k]; to->said = n[k] == 1; }
        u->ev.ev = EV_ZERO;
      } else if (u->mode == U_NOMERCY && f.n == 7) { u->swap = pi; return; }
      break;
    case K_SKIP: skip = true; break;
    case K_SKIPALL: again = true; break;
    case K_REV: u->dir = -u->dir; if (uno_alive(u) == 2) skip = true; break;
    case K_DISCARDALL:
      for (int i = 0; i < p->n;) { const UFace *q = uno_face(u, p->hand[i]); if (!uno_wild(q) && q->c == f.c) { u->disc[u->ndisc++] = p->hand[i]; take(p, i); } else i++; }
      if (!p->n) { finish(u, pi); return; }
      break;
    case K_FLIP: flip(u); break;
    case K_WILDCOLOR: {                                        // the next player draws until the colour turns up
      for (int i = 0, c; i < 40 && (c = pop(u)) >= 0; i++) { u->p[nx].hand[u->p[nx].n++] = c; if (uno_face(u, c)->c == u->color) break; }
      mercy(u, nx);
      skip = true;
      break;
    }
    case K_DRAW: case K_WILDDRAW:
      if (f.rev) { u->dir = -u->dir; nx = uno_next(u, pi, u->dir); }
      u->pend += f.n; u->last = f.n;
      if (f.k == K_WILDDRAW && u->mode == U_CLASSIC) { u->chal.by = pi; u->chal.victim = nx; u->chal.amount = f.n; u->chal.prev = u->before; return; }
      if (!stack) { uno_give(u, nx, u->pend); u->pend = u->last = 0; skip = true; }
      break;
  }
  int t = uno_next(u, pi, u->dir);
  if (skip) t = uno_next(u, t, u->dir);
  u->turn = again ? pi : t;
}
void uno_swap(Uno *u, int target) {
  static uint8_t h[UNO_CARDS];
  UPlayer *a = &u->p[u->swap], *b = &u->p[target];
  int n = a->n, by = u->swap;
  memcpy(h, a->hand, UNO_CARDS); memcpy(a->hand, b->hand, UNO_CARDS); memcpy(b->hand, h, UNO_CARDS);
  a->n = b->n; b->n = n;
  a->said = a->n == 1; b->said = b->n == 1;
  u->swap = -1;
  u->ev.ev = EV_SWAP; u->ev.a = by; u->ev.b = target;
  u->turn = uno_next(u, by, u->dir);
}
void uno_answer(Uno *u, bool challenge) {
  int by = u->chal.by, v = u->chal.victim, n = u->chal.amount;
  bool guilty = false;
  u->chal.victim = -1; u->pend = u->last = 0;
  for (int i = 0; i < u->p[by].n; i++) { const UFace *f = uno_face(u, u->p[by].hand[i]); guilty |= !uno_wild(f) && f->c == u->chal.prev; }
  if (challenge && guilty) { uno_give(u, by, n); u->ev.ev = EV_CHALWIN; u->ev.a = v; u->ev.b = by; }
  else if (challenge) { uno_give(u, v, n + 2); u->ev.ev = EV_CHALLOSE; u->ev.a = v; }
  else uno_give(u, v, n);
  u->turn = uno_next(u, v, u->dir);
}
void uno_pull(Uno *u, int pi) {
  UPlayer *p = &u->p[pi];
  if (u->pend > 0) { uno_give(u, pi, u->pend); u->pend = u->last = 0; u->turn = uno_next(u, pi, u->dir); return; }
  int c = pop(u);
  if (c < 0) { u->turn = uno_next(u, pi, u->dir); return; }
  p->hand[p->n++] = c; p->said = false;
  if (u->mode == U_NOMERCY && !uno_can(u, c)) {                // keep drawing until one can be played
    for (int i = 0; i < 30 && (c = pop(u)) >= 0; i++) { p->hand[p->n++] = c; if (uno_can(u, c)) break; }
    mercy(u, pi);
  }
  if (!p->alive || !uno_can(u, p->hand[p->n - 1])) u->turn = uno_next(u, pi, u->dir);      // otherwise it's theirs to play or not
}

int uno_bot(const Uno *u, int pi, char *color) {
  const UPlayer *p = &u->p[pi];
  uint8_t pos[UNO_CARDS];
  int n = uno_legal(u, pi, pos), best = -1, cnt[4] = {0}, col = 0;
  bool low = u->p[uno_next(u, pi, u->dir)].n <= 2;
  float top = -1e9f;
  for (int i = 0; i < n; i++) {
    const UFace *f = uno_face(u, p->hand[pos[i]]);
    static const uint8_t worth[K_N] = {10, 24, 18, 30, 24, 40, 8, 12, 20, 16};
    float s = worth[f->k] + (f->k == K_NUM ? -.1f * f->n : f->k == K_DRAW ? 2 * f->n : f->k == K_WILDDRAW ? f->n : 0);
    if (low && (f->k == K_DRAW || f->k == K_SKIP || f->k == K_SKIPALL || f->k == K_WILDDRAW || f->k == K_WILDCOLOR)) s += 30;
    if (u->pend > 0) s = 100 - f->n;
    if (s > top) { top = s; best = pos[i]; }
  }
  for (int i = 0; i < p->n; i++) for (int c = 0; c < 4; c++) cnt[c] += uno_face(u, p->hand[i])->c == uno_colors(u)[c];
  for (int c = 1; c < 4; c++) if (cnt[c] > cnt[col]) col = c;
  *color = uno_colors(u)[col];
  return best;
}
int uno_bot_swap(const Uno *u, int pi) {
  int t = -1;
  for (int i = 0; i < u->np; i++) if (i != pi && u->p[i].alive && (t < 0 || u->p[i].n < u->p[t].n)) t = i;
  return t;
}
