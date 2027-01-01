#include "snakegame.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

const int8_t sk_dx[4] = {0, 1, 0, -1}, sk_dy[4] = {-1, 0, 1, 0};
static double rnd(uint32_t *a) {                    // mulberry32
  *a += 0x6D2B79F5u;
  uint32_t t = (*a ^ *a >> 15) * (1 | *a);
  t = (t + (t ^ t >> 7) * (61 | t)) ^ t;
  return (t ^ t >> 14) / 4294967296.0;
}
#define RND() rnd(&S->rng)
#define PICK(n) ((int)(RND() * (n)))
static uint32_t hash(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void event(SnakeSim *S, int t, int s, int c) { if (S->nev < 64) S->ev[S->nev++] = (SkEvent){t, s, c}; }
static void keep(Snake *s) { memcpy(s->prev, s->body, s->len * 2); s->plen = s->len; }
static void flip(Snake *s) { for (int i = 0, j = s->len - 1; i < j; i++, j--) { uint16_t t = s->body[i]; s->body[i] = s->body[j]; s->body[j] = t; } }

// ---------- setting up ----------
static void slot(const SnakeSim *S, int i, int n, int *x, int *y, int *d) {
  if (n == 1) { *x = S->w / 4 + 3 < S->w - 2 ? S->w / 4 + 3 : S->w - 2; *y = S->h / 2; *d = 1; return; }
  *y = clampi((int)floor((double)((i + 1) * S->h) / (n + 1) + .5), 1, S->h - 2);
  *x = i % 2 ? S->w - 5 : 4; *d = i % 2 ? 3 : 1;
}
static void rocks(SnakeSim *S, int n) {
  bool safe[64] = {false};
  for (int i = 0; i < n; i++) { int x, y, d; slot(S, i, n, &x, &y, &d); safe[y - 1] = safe[y] = safe[y + 1] = true; }
  int want = (int)floor(S->n * .045 + .5), have = 0;
  for (int k = 0; have < want && k < 2000; k++) {
    int x = PICK(S->w), y = PICK(S->h);
    if (safe[y]) continue;
    bool near = false;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int c = (y + dy) * S->w + x + dx; if (c >= 0 && c < S->n && S->solid[c] == 2) near = true; }
    if (!near) { S->solid[y * S->w + x] = 2; have++; }
  }
}
static int fruit_at(const SnakeSim *S, int c) { for (int i = 0; i < S->nf; i++) if (S->f[i].c == c) return i; return -1; }
static int beside(const SnakeSim *S, int c, int d) {
  int x = c % S->w + sk_dx[d], y = c / S->w + sk_dy[d];
  if (x < 0 || y < 0 || x >= S->w || y >= S->h) { if (!(S->rules & (R_WRAP | R_GHOST))) return -1; x = (x + S->w) % S->w; y = (y + S->h) % S->h; }
  return y * S->w + x;
}
static void bodies(const SnakeSim *S, uint8_t *g) {
  memset(g, 0, S->n);
  for (int i = 0; i < S->ns; i++) if (S->s[i].alive) for (int k = 0; k < S->s[i].len; k++) g[S->s[i].body[k]] = 1;
}
static bool is_free(const SnakeSim *S, const uint8_t *g, int c, int away) {
  if (g[c] || S->solid[c] || fruit_at(S, c) >= 0) return false;
  for (int i = 0; away && i < S->ns; i++) if (S->s[i].alive) { int dx = S->s[i].body[0] % S->w - c % S->w, dy = S->s[i].body[0] / S->w - c / S->w; if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < away) return false; }
  return true;
}
static int free_cell(SnakeSim *S, int away) {       // an empty one, away from every head when it can be
  uint8_t g[SK_CELLS];
  uint16_t list[SK_CELLS];
  int n = 0;
  bodies(S, g);
  for (int t = 0; t < 300; t++) { int c = PICK(S->n); if (is_free(S, g, c, away)) return c; }
  for (int c = 0; c < S->n; c++) if (is_free(S, g, c, 0)) list[n++] = c;
  return n ? list[PICK(n)] : -1;
}
static int count(const SnakeSim *S, char t) { int n = 0; for (int i = 0; i < S->nf; i++) n += S->f[i].t == t; return n; }
static void put(SnakeSim *S, char t, int c, int p) { if (S->nf < SK_FRUIT) S->f[S->nf++] = (SkFruit){t, p, c, 0, 0}; }
static void fill(SnakeSim *S) {
  if (S->rules & R_PORTAL) {
    uint32_t live = 0;
    int pairs = 0;
    for (int i = 0; i < S->nf; i++) if (S->f[i].t == 'o') live |= 1u << S->f[i].p;
    for (int p = 0; p < 32; p++) pairs += live >> p & 1;
    while (pairs < S->fruit_n) {
      int a = free_cell(S, 3), p = 1;
      if (a < 0) break;
      while (live >> p & 1) p++;
      put(S, 'o', a, p);
      int b = free_cell(S, 3);
      if (b < 0) { S->nf--; break; }
      put(S, 'o', b, p); live |= 1u << p; pairs++;
    }
  } else for (int k = count(S, 'a'); k < S->fruit_n; k++) { int c = free_cell(S, 3); if (c < 0) break; put(S, 'a', c, 0); }
  if (S->rules & R_POISON) for (int k = count(S, 'p'); k < S->fruit_n; k++) { int c = free_cell(S, 3); if (c < 0) break; put(S, 'p', c, 0); }
  if (S->ns == 1 && count(S, 'p') == S->nf && free_cell(S, 3) < 0) S->over = S->won = true;
}
void sk_make(SnakeSim *S, const SkSetup *o, const SkPlayer *p, int n) {
  memset(S, 0, sizeof *S);
  S->w = o->w; S->h = o->h; S->n = o->w * o->h; S->rules = o->rules; S->fruit_n = o->fruit_n ? o->fruit_n : 1; S->ms = o->ms;
  S->rng = o->seed; S->limit = o->time * 1000.0; S->match = o->match; S->gold_rate = o->gold_rate ? o->gold_rate : .14;
  if (S->rules & R_ROCKS) rocks(S, n);
  for (S->ns = 0; S->ns < n; S->ns++) {
    Snake *s = &S->s[S->ns];
    int x, y, d;
    slot(S, S->ns, n, &x, &y, &d);
    for (int k = 0; k < 4; k++) s->body[k] = (y - sk_dy[d] * k) * S->w + x - sk_dx[d] * k;
    s->len = 4; keep(s);
    snprintf(s->name, sizeof s->name, "%s", p[S->ns].name); snprintf(s->uid, sizeof s->uid, "%s", p[S->ns].uid ? p[S->ns].uid : "");
    s->skin = p[S->ns].skin; s->bot = p[S->ns].bot; s->skill = p[S->ns].skill; s->dir = d; s->alive = true;
  }
  fill(S);
}

// ---------- a move ----------
void sk_turn(SnakeSim *S, int i, int d) {
  Snake *s = &S->s[i];
  if (i < 0 || i >= S->ns || !s->alive) return;
  if (S->rules & R_MIRROR) d = (d + 2) % 4;
  int last = s->nq ? s->q[s->nq - 1] : s->dir;
  if (d == last || s->nq >= 3) return;
  if (d == (last + 2) % 4) {                        // before the first move, turning round turns the snake round
    if (!S->tick && !s->nq) { flip(s); keep(s); s->dir = d; }
    return;
  }
  s->q[s->nq++] = d;
}
static int heading(const SnakeSim *S, int from, int to) {
  int dx = to % S->w - from % S->w, dy = to / S->w - from / S->w;
  if (dx > 1) dx = -1; else if (dx < -1) dx = 1;
  if (dy > 1) dy = -1; else if (dy < -1) dy = 1;
  for (int d = 0; d < 4; d++) if (sk_dx[d] == dx && sk_dy[d] == dy) return d;
  return -1;
}
static void respawn(SnakeSim *S, Snake *s) {
  uint8_t g[SK_CELLS];
  bodies(S, g);
  for (int t = 0; t < 400; t++) {
    int x = 2 + PICK(S->w - 4), y = 1 + PICK(S->h - 2), d = x < S->w / 2.0 ? 1 : 3;
    uint16_t cells[4];
    bool ok = true;
    for (int k = -3; k < 4 && ok; k++) {
      int cx = x + sk_dx[d] * k, c = y * S->w + cx;
      if (cx < 0 || cx >= S->w || g[c] || S->solid[c]) ok = false; else if (k <= 0) cells[-k] = c;
    }
    if (!ok) continue;
    memcpy(s->body, cells, sizeof cells);
    s->len = 4; keep(s); s->dir = d; s->nq = 0; s->alive = true; s->grow = s->respawn_at = 0; s->kill = SD_NONE;
    event(S, SE_SPAWN, s - S->s, cells[0]);
    return;
  }
  s->respawn_at = S->tick + 4;
}
static void die(SnakeSim *S, Snake *s, int why) {
  s->alive = false; s->kill = why;
  if (why != SD_POISON) { memcpy(s->body, s->prev, s->plen * 2); s->len = s->plen; }
  s->die_order = ++S->deaths; s->dead_tick = S->tick;
  event(S, SE_DIE, s - S->s, s->body[0]);
  if (S->match == SM_SCORE) s->respawn_at = S->tick + (int)ceil(2200 / S->ms);
}
static void after_eating(SnakeSim *S, Snake *s) {
  if (S->rules & R_WALLS) { int c = free_cell(S, 4); if (c >= 0) { if (!S->solid[c]) S->wall[S->nwall++] = c; S->solid[c] = 1; event(S, SE_WALL, -1, c); } }
  if (S->rules & R_REVERSE && s->len > 1) {
    flip(s); keep(s); s->nq = 0;
    int d = heading(S, s->body[1], s->body[0]);
    if (d >= 0) s->dir = d;
    event(S, SE_FLIP, s - S->s, s->body[0]);
  }
  if (S->rules & R_SPEEDUP) S->ms = S->ms * .965 > 50 ? S->ms * .965 : 50;
  if (S->rules & R_POISON) for (int i = 0; i < S->nf; i++) if (S->f[i].t == 'p') { int c = free_cell(S, 3); if (c >= 0) S->f[i].c = c; }
  if (S->rules & R_GOLD && !count(S, 'g') && RND() < S->gold_rate) {
    int c = free_cell(S, 3), life = (int)ceil(5000 / S->ms);
    if (c >= 0) { put(S, 'g', c, 0); S->f[S->nf - 1].exp = S->tick + life; S->f[S->nf - 1].life = life; }
  }
}
static int near_head(const SnakeSim *S, int c) {
  int m = 1000000000;
  for (int i = 0; i < S->ns; i++) if (S->s[i].alive) {
    int h = S->s[i].body[0], dx = h % S->w - c % S->w, dy = h / S->w - c / S->w;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (S->rules & R_WRAP) { if (S->w - dx < dx) dx = S->w - dx; if (S->h - dy < dy) dy = S->h - dy; }
    if (dx + dy < m) m = dx + dy;
  }
  return m;
}
static void run_away(SnakeSim *S) {
  uint8_t g[SK_CELLS];
  bodies(S, g);
  for (int i = 0; i < S->nf; i++) {
    SkFruit *f = &S->f[i];
    if (f->t == 'p' || f->t == 'o') continue;
    int best = f->c;
    double far = near_head(S, f->c);
    if (far > 5 && RND() < .6) continue;
    for (int d = 0; d < 4; d++) {
      int c = beside(S, f->c, d);
      if (c < 0 || g[c] || S->solid[c] || fruit_at(S, c) >= 0) continue;
      double v = near_head(S, c) + RND() * .9;
      if (v > far) { far = v; best = c; }
    }
    f->c = best;
  }
}

// ---------- bots ----------
typedef struct { int d, c, room, bad; } Way;
static int better(const Way *a, const Way *b, int dir) { return a->bad != b->bad ? a->bad - b->bad : a->room != b->room ? b->room - a->room : a->d == dir ? -1 : 1; }
static void sort_ways(Way *w, int n, int dir) {     // as a browser sorts a short list: a run at the start, then each of the rest put in its place
  if (n < 2) return;
  int run = 2;
  if (better(&w[1], &w[0], dir) < 0) {
    while (run < n && better(&w[run], &w[run - 1], dir) < 0) run++;
    for (int i = 0, j = run - 1; i < j; i++, j--) { Way t = w[i]; w[i] = w[j]; w[j] = t; }
  } else while (run < n && better(&w[run], &w[run - 1], dir) >= 0) run++;
  for (; run < n; run++) {
    Way t = w[run];
    int l = 0, r = run;
    while (l < r) { int m = l + (r - l) / 2; if (better(&t, &w[m], dir) < 0) r = m; else l = m + 1; }
    memmove(&w[l + 1], &w[l], (run - l) * sizeof t);
    w[l] = t;
  }
}
static int room(const SnakeSim *S, const uint8_t *bl, int from, int lim) {
  uint8_t seen[SK_CELLS];
  uint16_t q[SK_CELLS];
  int nq = 1, n = 0;
  memset(seen, 0, S->n);
  q[0] = from; seen[from] = 1;
  while (nq && n < lim) { int x = q[--nq]; n++; for (int d = 0; d < 4; d++) { int y = beside(S, x, d); if (y >= 0 && !seen[y] && !bl[y]) { seen[y] = 1; q[nq++] = y; } } }
  return n;
}
static void think(SnakeSim *S, Snake *s) {
  uint8_t bl[SK_CELLS], danger[SK_CELLS], seen[SK_CELLS];
  int8_t first[SK_CELLS];
  uint16_t q[SK_CELLS];
  bool ghost = S->rules & R_GHOST && S->ns == 1, want = false;
  Way w[4];
  int n = 0, head = s->body[0], step = -1, pick = -1;
  for (int c = 0; c < S->n; c++) bl[c] = S->solid[c] != 0;
  for (int i = 0; i < S->ns; i++) if (S->s[i].alive) { int len = S->s[i].len - (S->s[i].grow > 0 ? 0 : 1); for (int k = 0; k < len; k++) bl[S->s[i].body[k]] = 1; }
  for (int i = 0; i < S->nf; i++) if (S->f[i].t == 'p') bl[S->f[i].c] = 1; else want = true;
  memset(danger, 0, sizeof danger);
  // keep clear of where other heads can go next: normal bots notice most of the time, hard ones always
  if (s->skill >= 2 || (s->skill == 1 && RND() < .8)) for (int i = 0; i < S->ns; i++) if (&S->s[i] != s && S->s[i].alive) for (int d = 0; d < 4; d++) { int c = beside(S, S->s[i].body[0], d); if (c >= 0) danger[c] = 1; }
  for (int d = 0; d < 4; d++) if (d != (s->dir + 2) % 4) { int c = beside(S, head, d); if (c >= 0 && (!bl[c] || ghost)) w[n++] = (Way){d, c, 99, 0}; }
  if (!n) return;
  if (want) {                                       // the shortest way to a fruit
    int a = 0, b = 0;
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < n; i++) if (!seen[w[i].c]) { seen[w[i].c] = 1; first[w[i].c] = w[i].d; q[b++] = w[i].c; }
    for (; a < b; a++) {
      int c = q[a], f = fruit_at(S, c);
      if (f >= 0 && S->f[f].t != 'p') { step = first[c]; break; }
      for (int d = 0; d < 4; d++) { int y = beside(S, c, d); if (y < 0 || seen[y] || (bl[y] && !ghost)) continue; seen[y] = 1; first[y] = first[c]; q[b++] = y; }
    }
  }
  if (s->skill == 0 && RND() < .3) pick = w[PICK(n)].d;
  else if (RND() < (s->skill == 0 ? .05 : s->skill == 1 ? .03 : 0)) pick = w[PICK(n)].d;
  if (pick < 0) {
    int need = s->len + 2 < 30 ? s->len + 2 : 30;
    for (int i = 0; i < n; i++) { if (s->skill) w[i].room = room(S, bl, w[i].c, s->len * 2 + 4); w[i].bad = danger[w[i].c]; }
    for (int i = 0; i < n; i++) if (w[i].d == step && w[i].room >= need && !w[i].bad) pick = step;
    if (pick < 0) { sort_ways(w, n, s->dir); pick = w[0].d; }
  }
  s->q[0] = pick; s->nq = 1;
}

void sk_step(SnakeSim *S) {
  if (S->over) return;
  S->nev = 0; S->tick++; S->t += S->ms;
  for (int i = 0; i < S->ns; i++) { Snake *s = &S->s[i]; if (!s->alive && !s->left && S->match == SM_SCORE && s->respawn_at && S->tick >= s->respawn_at) respawn(S, s); }
  for (int i = 0; i < S->ns; i++) if (S->s[i].alive && S->s[i].bot) think(S, &S->s[i]);
  bool solo = S->ns == 1, ghost = S->rules & R_GHOST;
  // turn, and work out where each head goes
  for (int i = 0; i < S->ns; i++) {
    Snake *s = &S->s[i];
    keep(s); s->kill = SD_NONE; s->portal = 0;
    if (!s->alive) continue;
    if (s->nq) { s->dir = s->q[0]; memmove(s->q, s->q + 1, --s->nq); }
    int c = beside(S, s->body[0], s->dir), f, m;
    if (c < 0) { s->kill = SD_WALL; continue; }
    if ((f = fruit_at(S, c)) >= 0 && S->f[f].t == 'o') for (m = 0; m < S->nf; m++) if (m != f && S->f[m].t == 'o' && S->f[m].p == S->f[f].p) { s->portal = S->f[f].p; c = S->f[m].c; break; }
    s->next = c;
  }
  // move: tails leave first, so a snake can follow its own
  for (int i = 0; i < S->ns; i++) {
    Snake *s = &S->s[i];
    if (!s->alive || s->kill) continue;
    bool longer = s->grow > 0 && s->len < SK_LEN;
    if (s->grow > 0) s->grow--;
    memmove(s->body + 1, s->body, (longer ? s->len : s->len - 1) * 2);
    s->body[0] = s->next; s->len += longer;
  }
  // crashes
  int8_t own[SK_CELLS];
  memset(own, -1, sizeof own);
  for (int i = 0; i < S->ns; i++) { Snake *s = &S->s[i]; if (s->alive && !s->kill) for (int k = 1; k < s->len; k++) { int c = s->body[k]; own[c] = own[c] == -1 || own[c] == i ? i : -2; } }
  for (int i = 0; i < S->ns; i++) {
    Snake *s = &S->s[i];
    if (!s->alive || s->kill) continue;
    int c = s->body[0], o = own[c];
    if (S->solid[c] && !ghost) { s->kill = SD_WALL; continue; }
    if (o != -1 && !(ghost && (o == i || solo))) s->kill = o == i ? SD_SELF : SD_SNAKE;
  }
  for (int a = 0; a < S->ns; a++) for (int b = a + 1; b < S->ns; b++) { Snake *p = &S->s[a], *q = &S->s[b]; if (p->alive && q->alive && !p->kill && !q->kill && p->body[0] == q->body[0]) p->kill = q->kill = SD_HEAD; }
  if (solo && ghost) S->s[0].kill = SD_NONE;
  for (int i = 0; i < S->ns; i++) if (S->s[i].alive && S->s[i].kill) die(S, &S->s[i], S->s[i].kill);
  // eat
  for (int i = 0; i < S->ns; i++) {
    Snake *s = &S->s[i];
    if (!s->alive) continue;
    if (s->portal) {
      int k = 0;
      for (int j = 0; j < S->nf; j++) if (!(S->f[j].t == 'o' && S->f[j].p == s->portal)) S->f[k++] = S->f[j];
      S->nf = k;
      s->score++; s->eaten++; s->grow++;
      event(S, SE_PORTAL, i, s->body[0]); after_eating(S, s);
      continue;
    }
    int c = s->body[0], f = fruit_at(S, c);
    if (f < 0) continue;
    char t = S->f[f].t;
    memmove(&S->f[f], &S->f[f + 1], (--S->nf - f) * sizeof S->f[0]);
    if (t == 'p') {
      if (ghost && solo) { int cut = s->len - 2 < 3 ? s->len - 2 : 3; if (cut > 0) s->len -= cut; if (s->score) s->score--; event(S, SE_POISON, i, c); }
      else die(S, s, SD_POISON);
      continue;
    }
    s->score += t == 'g' ? 5 : 1; s->eaten++; s->grow += t == 'g' ? 2 : 1;
    event(S, t == 'g' ? SE_GOLD : SE_EAT, i, c);
    after_eating(S, s);
  }
  // gold runs out, fruit runs away, and what was eaten comes back
  int k = 0;
  for (int j = 0; j < S->nf; j++) if (!(S->f[j].t == 'g' && S->tick >= S->f[j].exp)) S->f[k++] = S->f[j];
  S->nf = k;
  if (S->rules & R_MOVING && S->tick % 3 == 0) run_away(S);
  fill(S);
  if (S->limit && S->t >= S->limit) S->over = S->time_up = true;
  int alive = 0, people = 0;
  bool any = false;
  for (int i = 0; i < S->ns; i++) { any |= !S->s[i].bot; if (S->s[i].alive && !S->s[i].left) { alive++; people += !S->s[i].bot; } }
  if (solo) { if (!alive) S->over = true; }
  else if (S->match == SM_SURVIVAL && (alive <= 1 || (!people && any))) S->over = true;
}
static int ahead(const SnakeSim *S, int x, int y) {
  const Snake *a = &S->s[x], *b = &S->s[y];
  if (S->match == SM_SCORE) return a->score != b->score ? b->score - a->score : b->len - a->len;
  if (a->alive != b->alive) return b->alive - a->alive;
  int d = a->alive ? b->len - a->len : b->die_order - a->die_order;
  return d ? d : b->score - a->score;
}
int sk_rank(const SnakeSim *S, int *out) {
  int n = 0;
  for (int i = 0; i < S->ns; i++) if (!S->s[i].left) { int k = n++; while (k && ahead(S, out[k - 1], i) > 0) { out[k] = out[k - 1]; k--; } out[k] = i; }
  return n;
}

// ---------- the daily challenges ----------
const SkDaily sk_daily[20] = {
  {"Warm-up Lap", "Plain snake. Just eat and grow.", 0, 1, 1, 0, 0, {10, 20, 30}},
  {"No Edges", "Every edge wraps round to the other side.", R_WRAP, 1, 2, 0, 0, {15, 25, 40}},
  {"Brick by Brick", "Each bite drops a wall somewhere on the board.", R_WALLS, 1, 1, 0, 0, {10, 18, 28}},
  {"Wormholes", "Fruit come in pairs. Eat one, pop out of the other.", R_PORTAL, 1, 1, 1, 0, {10, 20, 30}},
  {"Bad Apples", "Purple fruit are poison. One bite and you're out.", R_POISON, 1, 1, 1, 0, {10, 18, 26}},
  {"Flip Side", "Every bite turns you round, tail first.", R_REVERSE, 1, 1, 0, 0, {8, 15, 24}},
  {"Need for Speed", "You get faster with every fruit.", R_SPEEDUP, 1, 1, 0, 0, {12, 22, 32}},
  {"Lights Out", "Thick fog. You only see what's near your head.", R_FOG, 1, 0, 1, 0, {8, 15, 22}},
  {"Runaway Fruit", "The fruit run away from you. Corner them!", R_MOVING, 1, 1, 1, 0, {8, 15, 24}},
  {"Mirror World", "Controls are flipped: left is right, up is down.", R_MIRROR, 1, 0, 0, 0, {6, 12, 20}},
  {"Rock Garden", "Rocks all over a big board. Weave between them.", R_ROCKS, 2, 1, 1, 0, {10, 20, 30}},
  {"Gold Fever", "Gold fruit worth 5 keep popping up. Grab them fast.", R_GOLD, 1, 1, 1, 0, {25, 50, 80}, .4},
  {"Sixty Seconds", "One minute on the clock. Eat as much as you can.", 0, 1, 2, 2, 60, {12, 20, 28}},
  {"Tiny Box", "A tiny board. Every turn counts.", 0, 0, 1, 0, 0, {10, 18, 26}},
  {"Big Country", "A huge board at top speed.", 0, 2, 3, 2, 0, {15, 30, 45}},
  {"Zen Garden", "No game over. 90 seconds to eat all you can.", R_GHOST | R_WRAP, 1, 2, 1, 90, {25, 40, 55}},
  {"Portal Maze", "Portals and growing walls at the same time.", R_PORTAL | R_WALLS, 2, 1, 1, 0, {8, 15, 22}},
  {"Toxic Rush", "Poison on the board, and faster every bite.", R_POISON | R_SPEEDUP, 1, 1, 1, 0, {8, 15, 22}},
  {"Night Builders", "Fog, and every bite drops a wall.", R_FOG | R_WALLS, 1, 0, 1, 0, {6, 12, 18}},
  {"Total Chaos", "Wrap round, flip on every bite, and the fruit run away.", R_WRAP | R_REVERSE | R_MOVING, 1, 1, 1, 0, {8, 15, 22}},
};
int sk_daily_index(int y, int m, int d) {           // each month has its own order of the 20; day 21 starts it again
  char b[40];
  int a[20];
  sprintf(b, "snakerush-month-%d-%d", y, m);
  uint32_t r = hash(b);
  for (int i = 0; i < 20; i++) a[i] = i;
  for (int i = 19; i > 0; i--) { int j = (int)(rnd(&r) * (i + 1)), t = a[i]; a[i] = a[j]; a[j] = t; }
  return a[(d - 1) % 20];
}
uint32_t sk_day_seed(int y, int m, int d) { char b[48]; sprintf(b, "snakerush-day-%d-%02d-%02d", y, m + 1, d); return hash(b); }
