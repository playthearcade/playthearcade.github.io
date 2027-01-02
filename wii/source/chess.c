// Chess: the same rules, scoring and search as the website's Chess, in C.
#include "rules.h"
#include <stdlib.h>
#include <string.h>

enum { P = 1, N, B, R, Q, K };                     // white; black is +8
#define BLACK 8
#define T(p) ((p) & 7)
#define ISW(p) ((p) < 8)

typedef struct { uint8_t from, to, p, cap, pr; char fl; int o; } Mv;      // fl: d = two squares, e = en passant, c = castling
typedef struct { Mv m; uint8_t c; int8_t ep; int16_t h; } Un;
typedef struct { uint8_t b[64]; bool w; uint8_t c; int8_t ep; int16_t h; uint8_t k[2]; int n; Un u[96]; } G;

static const int8_t NO[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
static const int8_t QD[8][2] = {{-1,-1},{-1,1},{1,-1},{1,1},{-1,0},{1,0},{0,-1},{0,1}};   // bishops: the first four; rooks: the last four

static bool attacked(const G *g, int s, bool byW) {
  const uint8_t *b = g->b;
  int r = s >> 3, f = s & 7, me = byW ? 0 : BLACK;
  int pr = r + (byW ? 1 : -1);
  if (pr >= 0 && pr < 8) {
    if (f > 0 && b[pr * 8 + f - 1] == P + me) return true;
    if (f < 7 && b[pr * 8 + f + 1] == P + me) return true;
  }
  for (int i = 0; i < 8; i++) {
    int rr = r + NO[i][0], ff = f + NO[i][1];
    if (rr >= 0 && rr < 8 && ff >= 0 && ff < 8 && b[rr * 8 + ff] == N + me) return true;
  }
  for (int i = 0; i < 8; i++) {
    int rr = r + QD[i][0], ff = f + QD[i][1], n = 0;
    while (rr >= 0 && rr < 8 && ff >= 0 && ff < 8) {
      int q = b[rr * 8 + ff];
      if (q) {
        if (ISW(q) == byW) { int t = T(q); if (t == Q || (n == 0 && t == K) || t == (i < 4 ? B : R)) return true; }
        break;
      }
      rr += QD[i][0]; ff += QD[i][1]; n++;
    }
  }
  return false;
}
static bool in_check(const G *g, bool w) { return attacked(g, g->k[w ? 0 : 1], !w); }

static int add_p(Mv *o, int n, int from, int to, int p, int cap, bool last, bool w) {
  static const uint8_t pr[4] = {Q, R, B, N};
  if (!last) { o[n++] = (Mv){from, to, p, cap, 0, 0, 0}; return n; }
  for (int i = 0; i < 4; i++) o[n++] = (Mv){from, to, p, cap, pr[i] + (w ? 0 : BLACK), 0, 0};
  return n;
}
static int gen(const G *g, Mv *o, bool caps) {
  const uint8_t *b = g->b;
  bool w = g->w;
  int n = 0;
  for (int s = 0; s < 64; s++) {
    int p = b[s];
    if (!p || ISW(p) != w) continue;
    int t = T(p), r = s >> 3, f = s & 7;
    if (t == P) {
      int dir = w ? -1 : 1, r1 = r + dir, last = w ? 0 : 7;
      if (r1 < 0 || r1 > 7) continue;
      int s1 = r1 * 8 + f;
      if (!b[s1] && (!caps || r1 == last)) {
        n = add_p(o, n, s, s1, p, 0, r1 == last, w);
        if (!caps && r == (w ? 6 : 1) && !b[s1 + dir * 8]) o[n++] = (Mv){s, s1 + dir * 8, p, 0, 0, 'd', 0};
      }
      for (int df = -1; df <= 1; df += 2) {
        int ff = f + df;
        if (ff < 0 || ff > 7) continue;
        int t2 = r1 * 8 + ff, q = b[t2];
        if (q && ISW(q) != w) n = add_p(o, n, s, t2, p, q, r1 == last, w);
        else if (!q && t2 == g->ep) o[n++] = (Mv){s, t2, p, w ? P + BLACK : P, 0, 'e', 0};
      }
    } else if (t == N || t == K) {
      const int8_t (*d)[2] = t == N ? NO : QD;
      for (int i = 0; i < 8; i++) {
        int rr = r + d[i][0], ff = f + d[i][1];
        if (rr < 0 || rr > 7 || ff < 0 || ff > 7) continue;
        int t2 = rr * 8 + ff, q = b[t2];
        if ((q && ISW(q) == w) || (caps && !q)) continue;
        o[n++] = (Mv){s, t2, p, q, 0, 0, 0};
      }
      if (t == K && !caps) {
        int h = w ? 56 : 0, me = w ? 0 : BLACK;
        if (s == h + 4) {
          if (g->c & (w ? 1 : 4) && !b[h + 5] && !b[h + 6] && b[h + 7] == R + me && !attacked(g, h + 4, !w) && !attacked(g, h + 5, !w) && !attacked(g, h + 6, !w)) o[n++] = (Mv){s, h + 6, p, 0, 0, 'c', 0};
          if (g->c & (w ? 2 : 8) && !b[h + 3] && !b[h + 2] && !b[h + 1] && b[h] == R + me && !attacked(g, h + 4, !w) && !attacked(g, h + 3, !w) && !attacked(g, h + 2, !w)) o[n++] = (Mv){s, h + 2, p, 0, 0, 'c', 0};
        }
      }
    } else {
      for (int i = t == R ? 4 : 0; i < (t == B ? 4 : 8); i++) {
        int rr = r + QD[i][0], ff = f + QD[i][1];
        while (rr >= 0 && rr < 8 && ff >= 0 && ff < 8) {
          int t2 = rr * 8 + ff, q = b[t2];
          if (!q) { if (!caps) o[n++] = (Mv){s, t2, p, 0, 0, 0, 0}; }
          else { if (ISW(q) != w) o[n++] = (Mv){s, t2, p, q, 0, 0, 0}; break; }
          rr += QD[i][0]; ff += QD[i][1];
        }
      }
    }
  }
  return n;
}
static uint8_t castle_mask(int s) {
  switch (s) { case 60: return 12; case 63: return 14; case 56: return 13; case 4: return 3; case 7: return 11; case 0: return 7; }
  return 15;
}
static void make(G *g, const Mv *m) {
  uint8_t *b = g->b;
  g->u[g->n++] = (Un){*m, g->c, g->ep, g->h};
  b[m->from] = 0;
  if (m->fl == 'e') b[m->to + (g->w ? 8 : -8)] = 0;
  b[m->to] = m->pr ? m->pr : m->p;
  if (m->fl == 'c') { int h = m->to & 56; if ((m->to & 7) == 6) { b[h + 5] = b[h + 7]; b[h + 7] = 0; } else { b[h + 3] = b[h]; b[h] = 0; } }
  if (T(m->p) == K) g->k[g->w ? 0 : 1] = m->to;
  g->c &= castle_mask(m->from) & castle_mask(m->to);
  g->ep = m->fl == 'd' ? (m->from + m->to) >> 1 : -1;
  g->h = T(m->p) == P || m->cap ? 0 : g->h + 1;
  g->w = !g->w;
}
static void unmake(G *g) {
  Un *u = &g->u[--g->n];
  Mv *m = &u->m;
  uint8_t *b = g->b;
  g->w = !g->w;
  b[m->from] = m->p; b[m->to] = 0;
  if (m->fl == 'e') b[m->to + (g->w ? 8 : -8)] = m->cap; else if (m->cap) b[m->to] = m->cap;
  if (m->fl == 'c') { int h = m->to & 56; if ((m->to & 7) == 6) { b[h + 7] = b[h + 5]; b[h + 5] = 0; } else { b[h] = b[h + 3]; b[h + 3] = 0; } }
  if (T(m->p) == K) g->k[g->w ? 0 : 1] = m->from;
  g->c = u->c; g->ep = u->ep; g->h = u->h;
}
static int legal(G *g, Mv *o) {
  int n = gen(g, o, false), k = 0;
  for (int i = 0; i < n; i++) { make(g, &o[i]); bool bad = attacked(g, g->k[g->w ? 1 : 0], g->w); unmake(g); if (!bad) o[k++] = o[i]; }
  return k;
}
static uint64_t key(const G *g) {
  static uint64_t z[16][64], zc[16], ze[65], zw;
  if (!zw) {
    uint64_t x = 0x9E3779B97F4A7C15ull;
#define NEXT (x ^= x << 13, x ^= x >> 7, x ^= x << 17, x * 0x2545F4914F6CDD1Dull)
    for (int i = 0; i < 16; i++) { for (int s = 0; s < 64; s++) z[i][s] = NEXT; zc[i] = NEXT; }
    for (int s = 0; s < 65; s++) ze[s] = NEXT;
    zw = NEXT;
  }
  uint64_t k = zc[g->c] ^ ze[g->ep + 1] ^ (g->w ? zw : 0);
  for (int s = 0; s < 64; s++) if (g->b[s]) k ^= z[g->b[s]][s];
  return k;
}

// ---------- evaluation ----------
static const int VAL[7] = {0, 100, 320, 330, 500, 900, 0}, PHASE[7] = {0, 0, 1, 1, 2, 4, 0};
static const int8_t PST[7][64] = {{0},
  {0,0,0,0,0,0,0,0,50,50,50,50,50,50,50,50,10,10,20,30,30,20,10,10,5,5,10,25,25,10,5,5,0,0,0,20,20,0,0,0,5,-5,-10,0,0,-10,-5,5,5,10,10,-20,-20,10,10,5,0,0,0,0,0,0,0,0},
  {-50,-40,-30,-30,-30,-30,-40,-50,-40,-20,0,0,0,0,-20,-40,-30,0,10,15,15,10,0,-30,-30,5,15,20,20,15,5,-30,-30,0,15,20,20,15,0,-30,-30,5,10,15,15,10,5,-30,-40,-20,0,5,5,0,-20,-40,-50,-40,-30,-30,-30,-30,-40,-50},
  {-20,-10,-10,-10,-10,-10,-10,-20,-10,0,0,0,0,0,0,-10,-10,0,5,10,10,5,0,-10,-10,5,5,10,10,5,5,-10,-10,0,10,10,10,10,0,-10,-10,10,10,10,10,10,10,-10,-10,5,0,0,0,0,5,-10,-20,-10,-10,-10,-10,-10,-10,-20},
  {0,0,0,0,0,0,0,0,5,10,10,10,10,10,10,5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,0,0,0,5,5,0,0,0},
  {-20,-10,-10,-5,-5,-10,-10,-20,-10,0,0,0,0,0,0,-10,-10,0,5,5,5,5,0,-10,-5,0,5,5,5,5,0,-5,0,0,5,5,5,5,0,-5,-10,5,5,5,5,5,0,-10,-10,0,5,0,0,0,0,-10,-20,-10,-10,-5,-5,-10,-10,-20},
  {-30,-40,-40,-50,-50,-40,-40,-30,-30,-40,-40,-50,-50,-40,-40,-30,-30,-40,-40,-50,-50,-40,-40,-30,-30,-40,-40,-50,-50,-40,-40,-30,-20,-30,-30,-40,-40,-30,-30,-20,-10,-20,-20,-20,-20,-20,-20,-10,20,20,0,0,0,0,20,20,20,30,10,0,0,10,30,20}};
static const int8_t KE[64] = {-50,-40,-30,-20,-20,-30,-40,-50,-30,-20,-10,0,0,-10,-20,-30,-30,-10,20,30,30,20,-10,-30,-30,-10,30,40,40,30,-10,-30,-30,-10,30,40,40,30,-10,-30,-30,-10,20,30,30,20,-10,-30,-30,-30,0,0,0,0,-30,-30,-50,-30,-30,-30,-30,-30,-30,-50};
static int imax(int a, int b) { return a > b ? a : b; }
static int evaluate(const G *g) {
  const uint8_t *b = g->b;
  int s = 0, phase = 0, wb = 0, bb = 0;
  for (int i = 0; i < 64; i++) phase += PHASE[T(b[i])];
  bool end = phase <= 6;
  for (int i = 0; i < 64; i++) {
    int p = b[i];
    if (!p) continue;
    bool w = ISW(p);
    int t = T(p), sq = w ? i : i ^ 56, v = VAL[t] + (t == K && end ? KE[sq] : PST[t][sq]);
    if (t == B) { if (w) wb++; else bb++; }
    s += w ? v : -v;
  }
  if (wb >= 2) s += 30;
  if (bb >= 2) s -= 30;
  if (end && abs(s) > 250) {       // push the losing king to the edge and bring the kings together
    bool sw = s > 0;
    int lk = g->k[sw ? 1 : 0], wk = g->k[sw ? 0 : 1], lr = lk >> 3, lf = lk & 7;
    int cd = imax(3 - lr, lr - 4) + imax(3 - lf, lf - 4), kd = abs(lr - (wk >> 3)) + abs(lf - (wk & 7));
    int bonus = cd * 10 + (14 - kd) * 4;
    s += sw ? bonus : -bonus;
  }
  return g->w ? s : -s;
}

// ---------- search ----------
#define MATE 100000
#define INF 1000000000
#define MAXPLY 40
typedef struct { uint32_t nodes, end; bool stop; volatile bool *quit; Mv kill[MAXPLY + 2][2]; uint64_t seen[640]; int nseen; } St;

static bool same(const Mv *a, const Mv *b) { return a->from == b->from && a->to == b->to && a->pr == b->pr; }
static void sort(Mv *m, int n, St *S, int ply, const Mv *pv) {
  for (int i = 0; i < n; i++) {
    int s = 0;
    if (pv && same(&m[i], pv)) s = 10000000;
    else {
      if (m[i].cap) s += 100000 + VAL[T(m[i].cap)] * 10 - VAL[T(m[i].p)];
      if (m[i].pr) s += 90000 + VAL[T(m[i].pr)];
      if (S && !m[i].cap) for (int k = 0; k < 2; k++) if (S->kill[ply][k].p && S->kill[ply][k].from == m[i].from && S->kill[ply][k].to == m[i].to) { s += 50000; break; }
    }
    m[i].o = s;
  }
  for (int i = 1; i < n; i++) { Mv x = m[i]; int j = i; while (j && m[j - 1].o < x.o) { m[j] = m[j - 1]; j--; } m[j] = x; }
}
static bool tick(St *S) {
  if ((++S->nodes & 255) == 0 && ((int32_t)(now_ms() - S->end) > 0 || *S->quit)) S->stop = true;
  return S->stop;
}
static int qs(G *g, int a, int b, St *S, int d) {
  if (tick(S)) return 0;
  int stand = evaluate(g);
  if (stand >= b) return stand;
  if (stand > a) a = stand;
  if (d > 6) return stand;
  Mv m[MAXMOVES];
  int n = gen(g, m, true);
  sort(m, n, NULL, 0, NULL);
  for (int i = 0; i < n; i++) {
    make(g, &m[i]);
    if (attacked(g, g->k[g->w ? 1 : 0], g->w)) { unmake(g); continue; }
    int v = -qs(g, -b, -a, S, d + 1);
    unmake(g);
    if (S->stop) return 0;
    if (v >= b) return v;
    if (v > a) a = v;
  }
  return a;
}
static int search(G *g, int depth, int a, int b, int ply, St *S) {
  if (tick(S)) return 0;
  if (g->h >= 100) return 0;
  uint64_t k = key(g);
  for (int i = S->nseen - 1; i >= 0; i--) if (S->seen[i] == k) return 0;
  bool chk = in_check(g, g->w);
  if (chk) depth++;
  if (depth <= 0 || ply >= MAXPLY) return qs(g, a, b, S, 0);
  int best = -INF, legalN = 0;
  S->seen[S->nseen++] = k;
  Mv m[MAXMOVES];
  int n = gen(g, m, false);
  sort(m, n, S, ply, NULL);
  for (int i = 0; i < n; i++) {
    make(g, &m[i]);
    if (attacked(g, g->k[g->w ? 1 : 0], g->w)) { unmake(g); continue; }
    legalN++;
    int v = -search(g, depth - 1, -b, -a, ply + 1, S);
    unmake(g);
    if (S->stop) { S->nseen--; return 0; }
    if (v > best) best = v;
    if (v > a) a = v;
    if (a >= b) { if (!m[i].cap) { S->kill[ply][1] = S->kill[ply][0]; S->kill[ply][0] = m[i]; } break; }
  }
  S->nseen--;
  if (!legalN) return chk ? -MATE + ply : 0;
  return best;
}

// ---------- the game being played ----------
static G gm;
static uint64_t keys[600];
static int nkeys;

static void reset(void) {
  static const uint8_t back[8] = {R, N, B, Q, K, B, N, R};
  memset(&gm, 0, sizeof gm);
  for (int i = 0; i < 8; i++) { gm.b[i] = back[i] + BLACK; gm.b[8 + i] = P + BLACK; gm.b[48 + i] = P; gm.b[56 + i] = back[i]; }
  gm.w = true; gm.c = 15; gm.ep = -1; gm.k[0] = 60; gm.k[1] = 4;
  nkeys = 0; keys[nkeys++] = key(&gm);
}
static void to_uci(const Mv *m, char *s) {
  *s++ = 'a' + (m->from & 7); *s++ = '8' - (m->from >> 3); *s++ = 'a' + (m->to & 7); *s++ = '8' - (m->to >> 3);
  if (m->pr) *s++ = " pnbrqk"[T(m->pr)];
  *s = 0;
}
static int moves(BMove *o) {
  Mv m[MAXMOVES];
  int n = legal(&gm, m);
  for (int i = 0; i < n; i++) { o[i] = (BMove){m[i].from, m[i].to, m[i].cap != 0, m[i].pr ? " pnbrqk"[T(m[i].pr)] : 0, ""}; to_uci(&m[i], o[i].s); }
  return n;
}
static void play(const BMove *b) {
  Mv m[MAXMOVES];
  int n = legal(&gm, m);
  for (int i = 0; i < n; i++) {
    char s[8];
    to_uci(&m[i], s);
    if (strcmp(s, b->s)) continue;
    make(&gm, &m[i]);
    gm.n = 0;
    if (nkeys < 600) keys[nkeys++] = key(&gm);
    return;
  }
}
static bool wtm(void) { return gm.w; }
static int piece(int s) { int p = gm.b[s]; return p ? T(p) + (ISW(p) ? 0 : 6) : 0; }
static int check_sq(void) { return in_check(&gm, gm.w) ? gm.k[gm.w ? 0 : 1] : -1; }
static bool insufficient(void) {
  int n = 0, minor = 0, cols = 0, bish = 0;
  for (int s = 0; s < 64; s++) {
    int t = T(gm.b[s]);
    if (!t || t == K) continue;
    n++;
    if (t == N || t == B) minor++;
    if (t == B) { bish++; cols |= 1 << (((s >> 3) + (s & 7)) & 1); }
  }
  return !n || (n == 1 && minor == 1) || (bish == n && cols != 3);
}
static int result(const char **why) {
  Mv m[MAXMOVES];
  if (!legal(&gm, m)) {
    if (!in_check(&gm, gm.w)) { *why = "by stalemate"; return R_DRAW; }
    *why = "by checkmate";
    return gm.w ? R_BLACK : R_WHITE;
  }
  if (gm.h >= 100) { *why = "by the 50-move rule"; return R_DRAW; }
  int c = 0;
  for (int i = 0; i < nkeys; i++) c += keys[i] == keys[nkeys - 1];
  if (c >= 3) { *why = "by repetition"; return R_DRAW; }
  if (insufficient()) { *why = "not enough pieces to checkmate"; return R_DRAW; }
  return R_NONE;
}

// levels: 0 easy, 1 casual, 2 medium, 3 hard, 4 master
static bool think(int level, uint32_t seed, volatile bool *quit, char *out) {
  static G g;
  static St S;
  static struct { Mv m; int v; } sc[MAXMOVES];
  Mv m[MAXMOVES];
  g = gm;
  memset(&S, 0, sizeof S);
  S.quit = quit;
  srand(seed);
  int n = legal(&g, m);
  if (!n) return false;
  Mv best = m[0];
  // the game so far, leaving room for the search's own line
  for (int i = nkeys > 560 ? nkeys - 560 : 0; i < nkeys; i++) S.seen[S.nseen++] = keys[i];
  float r = rand() / (RAND_MAX + 1.0f);
  if (n == 1) { to_uci(&best, out); return true; }
  if (level <= 2) {
    if ((level == 0 && r < 0.3f) || (level == 1 && r < 0.1f)) { to_uci(&m[rand() % n], out); return !*quit; }
    int depth = level == 0 ? 0 : level == 1 ? 1 : 3, k = 0;
    for (;; depth--) {
      S.stop = false; S.end = now_ms() + 3500; k = 0;
      sort(m, n, &S, 0, NULL);
      for (int i = 0; i < n; i++) {
        make(&g, &m[i]);
        int v = level == 0 ? -evaluate(&g) : -search(&g, depth - 1, -INF, INF, 1, &S);
        unmake(&g);
        if (S.stop) break;
        sc[k].m = m[i]; sc[k++].v = v;
      }
      if (*quit) return false;
      if (!S.stop || depth <= 1) break;       // out of time: look one move less far
    }
    if (!k) { to_uci(&best, out); return true; }
    int top = -INF, room = level == 0 ? 150 : level == 1 ? 60 : rand() % 100 < 12 ? 60 : 15, c = 0;
    for (int i = 0; i < k; i++) if (sc[i].v > top) { top = sc[i].v; best = sc[i].m; }
    if (top < MATE / 2) for (int i = 0; i < k; i++) if (sc[i].v >= top - room && rand() % ++c == 0) best = sc[i].m;
    to_uci(&best, out);
    return true;
  }
  S.end = now_ms() + (level == 4 ? 5000 : 2000);
  for (int d = 1; d <= (level == 4 ? 12 : 8); d++) {
    int a = -INF;
    Mv here = {0};
    sort(m, n, &S, 0, &best);
    for (int i = 0; i < n; i++) {
      make(&g, &m[i]);
      int v = -search(&g, d - 1, -INF, -a, 1, &S);
      unmake(&g);
      if (S.stop) break;
      if (v > a || !here.p) { a = v; here = m[i]; }
    }
    if (here.p) best = here;
    if (S.stop || a > MATE / 2) break;
  }
  to_uci(&best, out);
  return !*quit;
}

static void note(const BMove *b, char *o) {
  Mv m[MAXMOVES];
  int n = legal(&gm, m), i = 0;
  char u[8];
  for (; i < n; i++) { to_uci(&m[i], u); if (!strcmp(u, b->s)) break; }
  if (i == n) { *o = 0; return; }
  Mv x = m[i];
  int t = T(x.p);
  if (x.fl == 'c') o += strlen(strcpy(o, (x.to & 7) == 6 ? "O-O" : "O-O-O"));
  else {
    if (t == P) { if (x.cap) { *o++ = 'a' + (x.from & 7); *o++ = 'x'; } }
    else {
      bool amb = false, f = false, r = false;
      for (i = 0; i < n; i++) if (m[i].p == x.p && m[i].to == x.to && m[i].from != x.from) { amb = true; f |= (m[i].from & 7) == (x.from & 7); r |= m[i].from >> 3 == x.from >> 3; }
      *o++ = " PNBRQK"[t];
      if (amb && (!f || r)) *o++ = 'a' + (x.from & 7);
      if (amb && f) *o++ = '8' - (x.from >> 3);
      if (x.cap) *o++ = 'x';
    }
    *o++ = 'a' + (x.to & 7); *o++ = '8' - (x.to >> 3);
    if (x.pr) { *o++ = '='; *o++ = " PNBRQK"[T(x.pr)]; }
  }
  make(&gm, &x);
  if (in_check(&gm, gm.w)) *o++ = legal(&gm, m) ? '+' : '#';
  unmake(&gm);
  *o = 0;
}

const Rules chess_rules = {"chess", "Chess", "ch", "ch-lobby2", "White", "Black", true, true, 0xebecd0ff, 0x739552ff,
  reset, moves, play, wtm, piece, result, check_sq, note, think};
