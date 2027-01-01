#include "live.h"
#include "net.h"
#include "rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef LIVE_HOST
#define LIVE_HOST "playthearcade.github.io"
#define LIVE_PORT 443
#endif
#define EACH 12                                // as many notes a game as are built in
#define MAXN 400
#define MAXG 96

typedef struct { int n; News news[MAXN]; short game[MAXN]; char updated[MAXG][12]; } Live;
static Live *volatile fresh, *volatile now_, *old;
static volatile bool busy;
static u32 next;

// ---------- reading games.js ----------
// It's JavaScript, not JSON, so this reads just what's needed of its object literals: strings, numbers and nested lists.
static char *utf8(char *w, unsigned c) {
  if (c < 0x80) *w++ = c;
  else if (c < 0x800) { *w++ = 0xc0 | c >> 6; *w++ = 0x80 | (c & 63); }
  else if (c < 0x10000) { *w++ = 0xe0 | c >> 12; *w++ = 0x80 | (c >> 6 & 63); *w++ = 0x80 | (c & 63); }
  else { *w++ = 0xf0 | c >> 18; *w++ = 0x80 | (c >> 12 & 63); *w++ = 0x80 | (c >> 6 & 63); *w++ = 0x80 | (c & 63); }
  return w;
}
// the string starting at s (at its quote) is unpacked where it stands; returns what follows it, or NULL if it never ends
static char *string(char *s, char **out) {
  char q = *s++, *w = s;
  unsigned high = 0;
  *out = s;
  while (*s && *s != q) {
    if (*s != '\\') { *w++ = *s++; continue; }
    char c = s[1];
    if (!c) return NULL;
    s += 2;
    if (c == 'n') *w++ = '\n'; else if (c == 't') *w++ = ' ';
    else if (c == 'u' || c == 'x') {
      unsigned v = 0;
      int n = c == 'u' ? 4 : 2;
      for (int i = 0; i < n; i++, s++) { char h = *s | 32; if (h >= '0' && h <= '9') v = v * 16 + h - '0'; else if (h >= 'a' && h <= 'f') v = v * 16 + h - 'a' + 10; else return NULL; }
      if (v >= 0xd800 && v < 0xdc00) high = v;
      else { if (v >= 0xdc00 && v < 0xe000) { if (!high) continue; v = 0x10000 + ((high - 0xd800) << 10) + (v - 0xdc00); } high = 0; w = utf8(w, v); }
    } else if (c != '\n') *w++ = c;
  }
  if (*s != q) return NULL;
  s++; *w = 0;
  return s;
}
static char *space(char *s) {
  for (;;) {
    while (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t') s++;
    if (s[0] == '/' && s[1] == '/') while (*s && *s != '\n') s++;
    else if (s[0] == '/' && s[1] == '*') { s = strstr(s + 2, "*/"); if (!s) return ""; s += 2; }
    else return s;
  }
}
// past one value of any kind
static char *skip(char *s) {
  int deep = 0;
  while (*s) {
    s = space(s);
    if (*s == '\'' || *s == '"' || *s == '`') { char *t; s = string(s, &t); if (!s) return NULL; continue; }
    if (*s == '{' || *s == '[' || *s == '(') deep++;
    else if (*s == '}' || *s == ']' || *s == ')') { if (!deep) return s; deep--; }
    else if (*s == ',' && !deep) return s;
    if (*s) s++;
  }
  return NULL;
}
static char *tidy(const char *s) { char *r = ui_readable(s), *w = r, *p = r; for (; *p; p++) if (!((*p == ' ' || *p == '\n') && (w == r || w[-1] == ' '))) *w++ = *p == '\n' ? ' ' : *p; *w = 0; return r; }
static int find(const char *id) { for (int i = 0; i < ngames; i++) if (!strcmp(games[i].id, id)) return i; return -1; }
static bool day_ok(const char *d) { for (int i = 0; i < 10; i++) if (i == 4 || i == 7 ? d[i] != '-' : d[i] < '0' || d[i] > '9') return false; int m = atoi(d + 5); return m >= 1 && m <= 12; }
static void add(Live *l, const char *date, const char *game, const char *head, const char *text) {
  static const char *const mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int g = game ? find(game) : -1, have = 0;
  if (g < 0 || !date || !text || !day_ok(date) || l->n == MAXN) return;
  for (int i = 0; i < l->n; i++) have += l->game[i] == g;
  if (have >= EACH) return;
  char d[24], *t = tidy(text), *h = head && *head ? tidy(head) : NULL;
  sprintf(d, "%d %s %.4s", atoi(date + 8), mon[atoi(date + 5) - 1], date);
  if (!h) {                                    // as tools/catalog.mjs does: the first sentence, if it's short
    char *dot = strstr(t, ". ");
    if (dot && dot > t && dot - t < 70) { h = strndup(t, dot - t); memmove(t, dot + 2, strlen(dot + 2) + 1); }
    else { h = malloc(strlen(games[g].title) + 8); sprintf(h, "%s update", games[g].title); }
  }
  l->game[l->n] = g;
  l->news[l->n++] = (News){strdup(d), h, t};
}
static void drop(Live *l) { if (!l) return; for (int i = 0; i < l->n; i++) { free((void *)l->news[i].date); free((void *)l->news[i].title); free((void *)l->news[i].text); } free(l); }
static Live *read_(char *js) {
  Live *l = calloc(1, sizeof *l);
  char *s = strstr(js, "window.NEWS = ["), *end;
  // when each game last changed
  for (char *p = js; l && s && (p = strstr(p, "\n    id: '")) && p < s; ) {
    char *id = p + 10, *e = strchr(id, '\''), *u = strstr(id, "updated: '"), *n = strstr(id, "\n    id: '");
    p = id;
    if (!e || !u || (n && u > n) || u > s || !day_ok(u + 10)) continue;
    *e = 0;
    int g = find(id);
    *e = '\'';
    if (g >= 0 && g < MAXG) { memcpy(l->updated[g], u + 10, 10); l->updated[g][10] = 0; }
  }
  if (!l || !s) { free(l); return NULL; }
  s += 15;
  for (;;) {
    s = space(s);
    if (*s == ',') { s++; continue; }
    if (*s != '{') break;
    const char *date = NULL, *game = NULL, *head = NULL, *text = NULL;
    s++;
    for (;;) {                                 // key: value, key: value }
      s = space(s);
      if (*s == ',') { s++; continue; }
      if (*s == '}' || !*s) break;
      char *k = s, *v = NULL;
      if (*s == '\'' || *s == '"') { s = string(s, &k); if (!s) goto bad; end = NULL; } else { while ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || *s == '_' || (*s >= '0' && *s <= '9')) s++; end = s; if (end == k) goto bad; }
      s = space(s);
      if (*s != ':') goto bad;
      if (end) *end = 0;
      s = space(s + 1);
      bool str = *s == '\'' || *s == '"' || *s == '`';
      if (str) { s = string(s, &v); if (!s) goto bad; char *n = space(s); if (*n != ',' && *n != '}') v = NULL; }
      s = skip(s);
      if (!s) goto bad;
      if (!v) continue;
      if (!strcmp(k, "date")) date = v; else if (!strcmp(k, "game")) game = v; else if (!strcmp(k, "headline")) head = v; else if (!strcmp(k, "text")) text = v;
    }
    if (*s != '}') break;
    // string() leaves its closing quote's place free for the 0, so these are still whole here
    add(l, date, game, head, text);
    s++;
  }
bad:
  if (l->n < 20) { drop(l); return NULL; }      // not what was expected: the built-in ones are better
  return l;
}

typedef struct { char *b; int n, cap; } Buf;
static bool take(void *a, const char *b, int n) {
  Buf *o = a;
  if (o->n + n + 1 > o->cap) { int c = o->cap ? o->cap * 2 : 256 * 1024; if (c > 1100000) return false; char *m = realloc(o->b, c); if (!m) return false; o->b = m; o->cap = c; if (o->n + n + 1 > c) return false; }
  memcpy(o->b + o->n, b, n); o->n += n; o->b[o->n] = 0;
  return true;
}
static void fetch(void *arg) {
  Buf o = {0};
  int code = http_get(LIVE_HOST, LIVE_PORT, "/games.js", take, &o);
  Live *l = code == 200 && o.n ? read_(o.b) : NULL;
#ifdef TRACE
  SYS_Report("LIVE %d, %d bytes, %d notes\n", code, o.n, l ? l->n : -1);
#endif
  free(o.b);
  fresh = l;
  busy = false;
}
void live_frame(void) {
  u32 t = now_ms();
  if (fresh && !busy) { drop(old); old = now_; now_ = fresh; fresh = NULL; }
  if (busy || net_state() != NET_UP || t < 3000 || (next && (s32)(t - next) < 0)) return;
  busy = true;
  next = t + (now_ ? 20 * 60000 : 5 * 60000);
  job(fetch, NULL);
}
static int own(const GameInfo *g) { return g->play && g->nnews ? 1 : 0; }              // "Now on the Wii" comes first
static int live_count(int g) { int n = 0; for (int i = 0; now_ && i < now_->n; i++) n += now_->game[i] == g; return n; }
int game_nnews(const GameInfo *g) { int n = live_count(g - games); return n ? n + own(g) : g->nnews; }
News game_news(const GameInfo *g, int i) {
  if (!live_count(g - games) || i < own(g)) return news[g->news + i];
  i -= own(g);
  for (int k = 0; k < now_->n; k++) if (now_->game[k] == g - games && !i--) return now_->news[k];
  return news[g->news];
}
bool live_newer(const char *game) { int g = find(game); return now_ && g >= 0 && g < MAXG && games[g].updated && strcmp(now_->updated[g], games[g].updated) > 0; }
