// The save in the account is a group of the page's localStorage keys, {key: text}, with a hash and the time it was put there. Like the site's
// account.js: whichever side hasn't changed since they last matched takes the other's; if both have, the one with more played is kept.
#include "gysync.h"
#include "gfx.h"
#include "net.h"
#include "save.h"
#include <ctype.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define KEY "gambleLifeSave"
#define PATH "/acct/game?g=gamble-your-life-away"
#define MOST 16000                             // longer than any real one
typedef struct { double at; char h[36]; } Mark;     // the account's copy, when this Wii last had the same
static char *kept, *sent, file[12]; static Mark mark; static json_t *group; static double base; static int no;
static bool asking, putting, can, fresh; static u64 began, last;

static void hash(json_t *d, char *out) {       // account.js hash(), over the same keys in the same order
  u32 a = 0x811c9dc5, b = 0x12345; const char *k; json_t *v; int n = json_object_size(d), i = 0; const char **ks = malloc((n + 1) * sizeof *ks); if (!ks) { out[0] = 0; return; }
  json_object_foreach(d, k, v) { int j = i++; while (j > 0 && strcmp(ks[j - 1], k) > 0) ks[j] = ks[j - 1], j--; ks[j] = k; }
#define IN(c) (a = (a ^ (c)) * 16777619u, b = (b ^ (c)) * 2246822507u + 13)
#define TEXT(s) for (const u8 *p = (const u8 *)(s); *p;) { u32 c = *p++; int m = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; if (m) c &= 0x3f >> m; while (m-- && *p) c = c << 6 | (*p++ & 63); if (c > 0xffff) { c -= 0x10000; IN(0xd800 | c >> 10); c = 0xdc00 | (c & 1023); } IN(c); }
  for (i = 0; i < n; i++) { TEXT(ks[i]); IN(1); TEXT(json_string_value(json_object_get(d, ks[i]))); IN(2); }
  free(ks); char t[3][9]; u32 w[3] = {a, b, n};
  for (i = 0; i < 3; i++) { char *p = t[i] + 8; *p = 0; do *--p = "0123456789abcdefghijklmnopqrstuvwxyz"[w[i] % 36]; while (w[i] /= 36); memmove(t[i], p, strlen(p) + 1); }
  snprintf(out, 36, "%s%s%s", t[0], t[1], t[2]);
}
static void hash_with(const char *s, char *out) { json_t *d = group ? json_copy(group) : json_object(); json_object_set_new(d, KEY, json_string(s)); hash(d, out); json_decref(d); }
static double played(const char *s) { json_t *j = s ? json_loads(s, 0, NULL) : NULL; const double r = j ? json_number_value(json_object_get(j, "rounds")) + json_number_value(json_object_get(j, "peak")) * 1e-6 : -1; json_decref(j); return r; }

static void put(const char *s, int n) { char *k = malloc(n + 1); if (!k) return; memcpy(k, s, n); k[n] = 0; free(kept); kept = k; }
static void write_(void) {                     // with the mark in front of it
  if (!kept) return;
  const int n = strlen(kept); char *b = malloc(n + 80); if (!b) return;
  const int m = snprintf(b, 80, "%.0f %s\n", mark.at, mark.h[0] ? mark.h : "-"); memcpy(b + m, kept, n); file_write(file, b, m + n); free(b);
}
static bool read_(const char *name) {
  char *b = malloc(MOST + 100); const int n = b ? file_read(name, b, MOST + 90) : -1; if (n > 0) b[n] = 0;
  char *s = n > 0 ? strchr(b, '\n') : NULL; const bool ok = s && s[1] == '{' && sscanf(b, "%lf %35s", &mark.at, mark.h) == 2;
  if (ok) { put(s + 1, strlen(s + 1)); if (!strcmp(mark.h, "-")) mark.h[0] = 0; } else memset(&mark, 0, sizeof mark);
  free(b); return ok;
}

static void got(int st, json_t *o, int tag) {
  if (tag != no || !asking) return;
  asking = false; if (st != 200 || !o) return;
  json_t *d = json_object_get(o, "d"); const char *c = json_string_value(json_object_get(d, KEY)); const double at = json_number_value(json_object_get(o, "at"));
  if (json_is_object(d)) group = json_deep_copy(d);
  base = at; if (c && strlen(c) > MOST) return;
  can = true; if (!c) { fresh = kept; return; }
  char mine[36] = ""; if (kept) hash_with(kept, mine);
  const bool same = kept && !strcmp(kept, c), still = kept && mark.at > 0 && !strcmp(mine, mark.h);
  if (!same && kept && !still && (mark.at == at || played(kept) >= played(c))) { fresh = true; return; }        // this Wii's is the newer
  if (!same) put(c, strlen(c));
  mark.at = at; hash_with(kept, mark.h); write_();
}
static void done(int st, json_t *o, int tag) {
  putting = false; const double at = o ? json_number_value(json_object_get(o, "at")) : 0;
  if (tag == no) {
    if (st == 200 && at > 0 && sent) { base = mark.at = at; hash_with(sent, mark.h); if (kept) write_(); } else { fresh = true; if (st == 409 || st == 401 || st == 400) can = false; }     // 409: it was played somewhere else too. That's settled the next time the casino is opened
  }
  free(sent); sent = NULL;
}
void gys_begin(void) {
  no++; asking = can = fresh = false; began = gettime(); last = 0; free(kept); kept = NULL; json_decref(group); group = NULL; base = 0; snprintf(file, sizeof file, "gyla");
  if (!signed_in()) { read_(file); return; }
  u32 h = 2166136261u; for (const char *p = save.name; *p; p++) h = (h ^ tolower((u8)*p)) * 16777619u;
  snprintf(file, sizeof file, "gy%06x", (unsigned)(h & 0xffffff)); if (!read_(file)) { read_("gyla"); memset(&mark, 0, sizeof mark); }       // an account's first time here starts with what was played without one
  asking = net_state() == NET_UP && net_ask("GET", PATH, true, NULL, got, no);
}
bool gys_ready(void) { if (asking && ticks_to_millisecs(gettime() - began) > 6000) { asking = false; no++; } return !asking && !putting; }
const char *gys_kept(void) { return kept; }
void gys_keep(const char *s, int n) { if (n > MOST || (kept && strlen(kept) == n && !memcmp(kept, s, n))) return; put(s, n); fresh = true; write_(); }
void gys_frame(bool now) {
  if (!can || !fresh || putting || (!now && ticks_to_millisecs(gettime() - last) < 12000)) return;
  last = gettime(); char h[36]; hash_with(kept, h); json_t *d = group ? json_copy(group) : json_object(); json_object_set_new(d, KEY, json_string(kept));
  json_t *b = json_pack("{s:o,s:s}", "d", d, "h", h); if (base > 0) json_object_set_new(b, "base", json_integer((json_int_t)base));
  free(sent); sent = strdup(kept); fresh = false; putting = net_ask("PUT", PATH, true, b, done, no); if (!putting) fresh = true;
}
