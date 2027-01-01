#include "krilldata.h"
#include <string.h>

static const uint8_t *D;
static int count;
static const uint8_t *table;
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int r16(const uint8_t *p) { return p[0] << 8 | p[1]; }

typedef struct { const char *q; const uint8_t *list, *who, *pts; int n, from, listno; bool xmas, big; } Prompt;
static Prompt prompt(int i) {
  const uint8_t *t = table + i * 24;
  uint32_t who = r32(t + 8), nf = r32(t + 16), f = r32(t + 20);
  return (Prompt){(const char *)D + r32(t), D + r32(t + 4), who ? D + who : NULL, D + r32(t + 12), nf >> 16, nf & 0xffff, f >> 8, f & 1, f & 2};
}
bool kd_open(const uint8_t *d) {
  if (!d || memcmp(d, "KRL1", 4)) return false;
  D = d; count = r32(d + 4); table = d + r32(d + 8);
  return true;
}
int kd_count(void) { return count; }
const char *kd_question(int i) { return i >= 0 && i < count ? prompt(i).q : ""; }

// ---------- names ----------
// the website's norm(), for plain letters (tools/krill.cjs worked out the others)
static bool sp(char c) { return c == ' ' || (c >= 9 && c <= 13); }
static int norm(const char *s, int len, bool brackets, char *out, int cap) {
  char b[256];
  int n = 0;
  for (int i = 0; i < len && n < 250; i++) {
    if (!brackets) {                                      // leave out " (...)"
      int j = i;
      while (j < len && sp(s[j])) j++;
      if (j < len && s[j] == '(') { int k = j; while (k < len && s[k] != ')') k++; if (k < len) { i = k; continue; } }
    }
    char c = s[i];
    if (c == '&') { b[n++] = 'a'; b[n++] = 'n'; b[n++] = 'd'; } else b[n++] = c >= 'A' && c <= 'Z' ? c + 32 : c;
  }
  b[n] = 0;
  char *p = b;
  if (!strncmp(p, "the", 3) && sp(p[3])) { p += 3; while (sp(*p)) p++; }
  static const struct { const char *is, *as; } pre[] = {{"mount", "mount"}, {"mt.", "mount"}, {"mt", "mount"}, {"saint", "saint"}, {"st.", "saint"}, {"st", "saint"}};
  int o = 0;
  for (int i = 0; i < 6; i++) {
    int l = strlen(pre[i].is);
    if (!strncmp(p, pre[i].is, l) && sp(p[l])) { for (const char *a = pre[i].as; *a && o < cap - 1; a++) out[o++] = *a; p += l; break; }
  }
  for (; *p && o < cap - 1; p++) if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) out[o++] = *p;
  out[o] = 0;
  return o;
}
typedef struct { char k[2][200]; int n[2]; const char *show; } Name;
// the next of an entry's names, or NULL after the last
static const char *next_name(const char *p, Name *m) {
  if (!*p) return NULL;
  if (*p == 1) {
    for (int i = 0; i < 2; i++) { p += !i; m->n[i] = strlen(p); memcpy(m->k[i], p, m->n[i] + 1); p += m->n[i] + 1; }
    m->show = p;
    return p + strlen(p) + 1;
  }
  int l = strlen(p);
  m->show = p;
  m->n[0] = norm(p, l, true, m->k[0], 200);
  m->n[1] = memchr(p, '(', l) ? norm(p, l, false, m->k[1], 200) : 0;
  return p + l + 1;
}
static const char *answer(const Prompt *P, int i, int *mask) {
  int e = i;
  *mask = 0xffff;
  if (P->who) { e = r16(P->who + i * 4); *mask = r16(P->who + i * 4 + 2); }
  return (const char *)D + r32(P->list + e * 4);
}
bool kd_name(int pr, int i, char *out, int cap) {
  Prompt P = prompt(pr);
  Name m;
  int mask;
  *out = 0;
  if (i < 0 || i >= P.n) return false;
  const char *p = answer(&P, i, &mask);
  for (int b = 0; (p = next_name(p, &m)); b++) if (mask >> (b > 15 ? 15 : b) & 1) { strncpy(out, m.show, cap - 1); out[cap - 1] = 0; return true; }
  return false;
}

// ---------- is it an answer? ----------
static int lev(const char *a, int la, const char *b, int lb) {          // how many slips apart, swapped letters counting as one
  static uint8_t d[204][204];
  for (int i = 0; i <= la; i++) d[i][0] = i;
  for (int j = 1; j <= lb; j++) d[0][j] = j;
  for (int i = 1; i <= la; i++) for (int j = 1; j <= lb; j++) {
    int v = d[i - 1][j] + 1, w = d[i][j - 1] + 1, x = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
    if (w < v) v = w;
    if (x < v) v = x;
    if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] && d[i - 2][j - 2] + 1 < v) v = d[i - 2][j - 2] + 1;
    d[i][j] = v;
  }
  return d[la][lb];
}
int kd_match(int pr, const char *typed, char *name, int cap, int *points) {
  Prompt P = prompt(pr);
  char t[200];
  while (sp(*typed)) typed++;
  int len = strlen(typed);
  while (len && sp(typed[len - 1])) len--;
  int n = norm(typed, len, true, t, sizeof t), found[3] = {-1, -1, -1}, best = -1, bd = 9;
  if (n < 2) return -1;
  // as typed, then without a plural s, then without es
  int tl[3] = {n, t[n - 1] == 's' ? n - 1 : n, n > 1 && t[n - 1] == 's' && t[n - 2] == 'e' ? n - 2 : n};
  for (int i = 0; i < P.n && found[0] < 0; i++) {
    int mask;
    const char *p = answer(&P, i, &mask);
    Name m;
    for (int b = 0; (p = next_name(p, &m)); b++) if (mask >> (b > 15 ? 15 : b) & 1) for (int k = 0; k < 2; k++) {
      int l = m.n[k];
      if (l < 2) continue;
      for (int q = 0; q < 3; q++) if (found[q] < 0 && l == tl[q] && !memcmp(m.k[k], t, l)) found[q] = i;
      int slip = l >= 9 ? 2 : 1;
      if (n >= 4 && found[0] < 0 && l - n <= slip && n - l <= slip && bd > 1) { int d = lev(t, n, m.k[k], l); if (d <= slip && d < bd) { bd = d; best = i; } }
    }
  }
  int i = found[0] >= 0 ? found[0] : found[1] >= 0 ? found[1] : found[2] >= 0 ? found[2] : best;
  if (i < 0) return -1;
  kd_name(pr, i, name, cap);
  *points = P.pts[i];
  return i;
}

// ---------- which prompts ----------
static uint32_t seed;
static uint32_t rnd(void) {
  seed += 0x6D2B79F5;
  uint32_t t = (seed ^ seed >> 15) * (1 | seed);
  t = (t + (t ^ t >> 7) * (61 | t)) ^ t;
  return t ^ t >> 14;
}
static KdRandom other;
static int roll(int n) { return other ? (int)(other() * n) : (int)((uint64_t)rnd() * n >> 32); }
static int pick(int *ids, int day, bool xmas) {
  static uint16_t pool[2048];
  static uint8_t used[1024];
  int n = 0, out = 0, guard = 0;
  memset(used, 0, sizeof used);
  for (int i = 0; i < count && n < 2048; i++) { Prompt P = prompt(i); if (P.xmas == xmas && P.big && !(day && day < P.from)) pool[n++] = i; }
  while (out < KD_ROUNDS && n && guard++ < 5000) {
    int k = roll(n), id = pool[k], l = prompt(id).listno;
    memmove(pool + k, pool + k + 1, (--n - k) * sizeof *pool);
    if (used[l]) {
      if (!xmas) continue;
      bool fresh = false;                                  // Christmas has few lists: only then may one come up twice
      for (int i = 0; i < n && !fresh; i++) fresh = !used[prompt(pool[i]).listno];
      if (fresh) { pool[n++] = id; continue; }
    }
    used[l] = 1;
    ids[out++] = id;
  }
  return out;
}
void kd_date(int day, char o[11]) {
  int z = day + 20762 + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  int dd = doy - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9, yy = yoe + era * 400 + (mm <= 2);
  strcpy(o, "0000-00-00");
  for (int i = 3, v = yy; i >= 0; i--, v /= 10) o[i] = '0' + v % 10;
  o[5] = '0' + mm / 10; o[6] = '0' + mm % 10; o[8] = '0' + dd / 10; o[9] = '0' + dd % 10;
}
int kd_pick(int *ids, int day) {
  char s[24] = "krill-dive:";                             // the seed is the date, as the website writes it
  kd_date(day, s + 11);
  uint32_t h = 2166136261u;
  for (const char *c = s; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
  seed = h; other = 0;
  return pick(ids, day, false);
}
int kd_pick_random(int *ids, KdRandom r, bool christmas) { other = r; int n = pick(ids, 0, christmas); other = 0; return n; }
