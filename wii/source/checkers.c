// American checkers, as on the website: taking is optional, a man crowned mid-jump stops there.
#include "rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RM = 1, RK, BM = 9, BK };                  // red man and king ("white", moves first), black man and king
#define ISW(p) ((p) < 8)
#define KING(p) (!((p) & 1))
typedef struct { uint8_t path[14], caps[13], n, nc, p, pr; int o; } Mv;     // n squares in the path, nc taken
typedef struct { uint8_t b[64]; bool w; int16_t h; } G;                     // small, so the search just copies it

static const int8_t D4[4][2] = {{-1,-1},{-1,1},{1,-1},{1,1}};

static void jumps(const G *g, int org, int cur, int p, Mv *m, Mv *out, int *n) {
  bool any = false;
  for (int i = 0; i < 4; i++) {
    if (!KING(p) && (D4[i][0] < 0) != ISW(p)) continue;
    int r = (cur >> 3) + D4[i][0] * 2, c = (cur & 7) + D4[i][1] * 2;
    if (r < 0 || r > 7 || c < 0 || c > 7) continue;
    int mid = cur + D4[i][0] * 8 + D4[i][1], land = r * 8 + c, q = g->b[mid];
    bool dup = false;
    for (int k = 0; k < m->nc; k++) dup |= m->caps[k] == mid;
    if (!q || ISW(q) == ISW(p) || dup || (g->b[land] && land != org)) continue;
    any = true;
    m->path[m->n++] = land; m->caps[m->nc++] = mid;
    if (!KING(p) && r == (ISW(p) ? 0 : 7)) { if (*n < MAXMOVES) { out[*n] = *m; out[(*n)++].pr = p + 1; } }
    else jumps(g, org, land, p, m, out, n);
    m->n--; m->nc--;
  }
  if (!any && m->nc && *n < MAXMOVES) out[(*n)++] = *m;
}
static int gen(const G *g, Mv *o, bool caps) {
  int n = 0;
  for (int s = 0; s < 64; s++) {
    int p = g->b[s];
    if (!p || ISW(p) != g->w) continue;
    Mv m = {.n = 1, .p = p};
    m.path[0] = s;
    jumps(g, s, s, p, &m, o, &n);
  }
  if (caps) return n;
  for (int s = 0; s < 64; s++) {
    int p = g->b[s];
    if (!p || ISW(p) != g->w) continue;
    for (int i = 0; i < 4; i++) {
      if (!KING(p) && (D4[i][0] < 0) != ISW(p)) continue;
      int r = (s >> 3) + D4[i][0], c = (s & 7) + D4[i][1];
      if (r < 0 || r > 7 || c < 0 || c > 7 || g->b[r * 8 + c] || n >= MAXMOVES) continue;
      Mv m = {.n = 2, .p = p, .pr = !KING(p) && r == (ISW(p) ? 0 : 7) ? p + 1 : 0};
      m.path[0] = s; m.path[1] = r * 8 + c;
      o[n++] = m;
    }
  }
  return n;
}
static void make(G *g, const Mv *m) {
  g->b[m->path[0]] = 0;
  for (int i = 0; i < m->nc; i++) g->b[m->caps[i]] = 0;
  g->b[m->path[m->n - 1]] = m->pr ? m->pr : m->p;
  g->h = m->nc || !KING(m->p) ? 0 : g->h + 1;
  g->w = !g->w;
}
static void name(const Mv *m, char *s) {
  for (int i = 0; i < m->n; i++) s += sprintf(s, "%s%d", i ? (m->nc ? "x" : "-") : "", (m->path[i] >> 3) * 4 + ((m->path[i] & 7) >> 1) + 1);
}

static int centre(int s) { int r = s >> 3, c = s & 7; return r >= 2 && r <= 5 && c >= 2 && c <= 5; }
static int evaluate(const G *g) {
  int sc = 0, rm = 0, bm = 0, rk = 0, bk = 0;
  for (int s = 0; s < 64; s++) {
    int p = g->b[s], r = s >> 3, c = s & 7, side = c == 0 || c == 7, edge = side || r == 0 || r == 7;
    if (p == RM) { rm++; sc += 100 + (7 - r) * 3 + centre(s) * 4 + (r == 7 ? 6 : 0) + (side ? 2 : 0); }
    else if (p == BM) { bm++; sc -= 100 + r * 3 + centre(s) * 4 + (r == 0 ? 6 : 0) + (side ? 2 : 0); }
    else if (p == RK) { rk++; sc += 155 + centre(s) * 8 - (edge ? 4 : 0); }
    else if (p == BK) { bk++; sc -= 155 + centre(s) * 8 - (edge ? 4 : 0); }
  }
  int red = rm + rk, black = bm + bk, total = red + black;
  if (red != black && total < 20) sc += (red > black ? 1 : -1) * (24 - total) * 4;
  if (!rm && !bm && red == black) sc /= 4;
  if (total <= 8 && red != black) {        // the stronger side's kings close in
    bool strong = red > black;
    int d = 0;
    for (int a = 0; a < 64; a++) if (g->b[a] && ISW(g->b[a]) == strong && KING(g->b[a]))
      for (int b = 0; b < 64; b++) if (g->b[b] && ISW(g->b[b]) != strong) { int y = abs((a >> 3) - (b >> 3)), x = abs((a & 7) - (b & 7)); d += y > x ? y : x; }
    sc += (strong ? -1 : 1) * d;
  }
  return g->w ? sc : -sc;
}

#define WIN 100000
#define INF 1000000000
#define MAXPLY 60
typedef struct { uint32_t nodes, end; bool stop; volatile bool *quit; uint16_t kill[MAXPLY + 2]; int hist[4096]; } St;
#define ID(m) ((m)->path[0] * 64 + (m)->path[(m)->n - 1])
static void sort(Mv *m, int n, St *S, int ply) {
  for (int i = 0; i < n; i++) m[i].o = m[i].nc * 6400 + (m[i].pr ? 3200 : 0) + (S->kill[ply] == ID(&m[i]) ? 1920 : 0) + S->hist[ID(&m[i])];
  for (int i = 1; i < n; i++) { Mv x = m[i]; int j = i; while (j && m[j - 1].o < x.o) { m[j] = m[j - 1]; j--; } m[j] = x; }
}
static int search(const G *g, int depth, int a, int b, int ply, St *S) {
  if ((++S->nodes & 255) == 0 && ((int32_t)(now_ms() - S->end) > 0 || *S->quit)) S->stop = true;
  if (S->stop) return 0;
  Mv m[64];                                 // more than any real position has
  static Mv pool[MAXMOVES];
  int n = gen(g, pool, false);
  if (n > 64) n = 64;
  memcpy(m, pool, n * sizeof *m);
  if (!n) return -WIN + ply;
  if (g->h >= 80) return 0;
  int best = -INF;
  if (depth <= 0) {
    int stand = evaluate(g), k = 0;
    for (int i = 0; i < n; i++) if (m[i].nc) m[k++] = m[i];
    if (!k || ply > MAXPLY - 2) return stand;
    best = stand;
    if (stand > a) a = stand;
    if (a >= b) return stand;
    n = k;
  }
  sort(m, n, S, ply);
  for (int i = 0; i < n; i++) {
    G h = *g;
    make(&h, &m[i]);
    int v = -search(&h, depth - 1, -b, -a, ply + 1, S);
    if (S->stop) return 0;
    if (v > best) best = v;
    if (v > a) a = v;
    if (a >= b) { if (!m[i].nc && depth > 0) { S->kill[ply] = ID(&m[i]); S->hist[ID(&m[i])] += depth * depth; } break; }
  }
  return best;
}

static G gm;
static G past[500];
static int npast;

static void reset(void) {
  memset(&gm, 0, sizeof gm);
  for (int s = 0; s < 64; s++) { int r = s >> 3; if ((r + (s & 7)) & 1) gm.b[s] = r < 3 ? BM : r > 4 ? RM : 0; }
  gm.w = true; npast = 0; past[npast++] = gm;
}
static int moves(BMove *o) {
  static Mv m[MAXMOVES];
  int n = gen(&gm, m, false);
  for (int i = 0; i < n; i++) { o[i] = (BMove){m[i].path[0], m[i].path[m[i].n - 1], m[i].nc, 0, ""}; name(&m[i], o[i].s); }
  return n;
}
static void play(const BMove *b) {
  static Mv m[MAXMOVES];
  int n = gen(&gm, m, false);
  for (int i = 0; i < n; i++) {
    char s[44];
    name(&m[i], s);
    if (strcmp(s, b->s)) continue;
    make(&gm, &m[i]);
    if (npast < 500) past[npast++] = gm;
    return;
  }
}
static bool wtm(void) { return gm.w; }
static int piece(int s) { int p = gm.b[s]; return p ? (ISW(p) ? p : p - 2) : 0; }
static int check_sq(void) { return -1; }
static bool eq(const G *a, const G *b) { return a->w == b->w && !memcmp(a->b, b->b, 64); }
static int result(const char **why) {
  static Mv m[MAXMOVES];
  if (!gen(&gm, m, false)) {
    bool left = false;
    for (int s = 0; s < 64; s++) left |= gm.b[s] && ISW(gm.b[s]) == gm.w;
    *why = left ? "with no moves left" : "by taking every piece";
    return gm.w ? R_BLACK : R_WHITE;
  }
  if (gm.h >= 80) { *why = "40 moves each without a capture"; return R_DRAW; }
  int c = 0;
  for (int i = 0; i < npast; i++) c += eq(&past[i], &past[npast - 1]);
  if (c >= 3) { *why = "by repetition"; return R_DRAW; }
  return R_NONE;
}
static bool think(int level, uint32_t seed, volatile bool *quit, char *out) {
  static St S;
  static Mv m[MAXMOVES];
  static int v[MAXMOVES];
  G g = gm;
  memset(&S, 0, sizeof S);
  S.quit = quit;
  srand(seed);
  int n = gen(&g, m, false);
  if (!n) return false;
  Mv best = m[0];
  float r = rand() / (RAND_MAX + 1.0f);
  if (n == 1) { name(&best, out); return true; }
  if ((level == 0 && r < 0.35f) || (level == 1 && r < 0.12f)) { name(&m[rand() % n], out); return true; }
  static const int depth[5] = {1, 3, 5, 16, 30}, ms[5] = {3000, 3000, 3000, 1800, 4500}, room[5] = {60, 30, 8, 0, 0};
  S.end = now_ms() + ms[level];
  for (int d = level < 3 ? depth[level] : 1; d <= depth[level]; d++) {
    int top = -INF, k = 0;
    Mv here = best;
    for (int i = 0; i < n; i++) {
      G h = g;
      make(&h, &m[i]);
      v[i] = -search(&h, d - 1, -INF, level < 3 ? INF : -top, 1, &S);
      if (S.stop) break;
      if (v[i] > 0) for (int j = 0; j < npast; j++) if (eq(&past[j], &h)) { v[i] -= 40; break; }   // don't repeat when ahead
      k++;
      if (v[i] > top) { top = v[i]; here = m[i]; }
    }
    if (*quit) return false;
    if (k) {
      best = here;
      int c = 0, rm = level == 2 && rand() % 100 < 15 ? 25 : room[level];
      if (rm && top < WIN / 2) for (int i = 0; i < k; i++) if (v[i] >= top - rm && rand() % ++c == 0) best = m[i];
    }
    if (S.stop || top > WIN / 2) break;
    for (int i = 1; i < n; i++) if (!memcmp(m[i].path, best.path, best.n) && m[i].n == best.n) { Mv x = m[i]; memmove(&m[1], &m[0], i * sizeof x); m[0] = x; break; }
  }
  name(&best, out);
  return true;
}

static void note(const BMove *b, char *o) {          // 22x15x8, with a proper times sign
  for (const char *s = b->s; *s && s - b->s < 20; s++) if (*s == 'x') o += strlen(strcpy(o, "×")); else *o++ = *s;
  *o = 0;
}

const Rules checkers_rules = {"checkers", "Checkers", "ck2", "ck2-lobby", "Red", "Black", false, false, 0xeecd9fff, 0xa8652dff,
  reset, moves, play, wtm, piece, result, check_sq, note, think};
