#include "online.h"
#include "catalog.h"
#include "net.h"
#include "rules.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define CAP 200
typedef struct { char n[17]; short game; bool awake; } Who;          // game: its place in games[], -1 the home page, -2 the chat
static Chan *ch;
static u32 again, wait_, said_at;
static char said[24], said_as[20];
static Who who[CAP];
static int nwho, total = -1, in[96], want = -1;
static u32 want_at;

static int place(const char *g) {
  if (!strcmp(g, "chat")) return -2;
  for (int i = 0; i < ngames; i++) if (!strcmp(games[i].id, g)) return i;
  return -1;
}
static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static void count(json_t *s) {                 // one entry for each browser or Wii; a game counts over the home page
  const char *k;
  json_t *l, *m;
  size_t i;
  int t = 0;
  nwho = 0;
  memset(in, 0, sizeof in);
  json_object_foreach(s, k, l) {
    int g = -1;
    json_array_foreach(l, i, m) {
      int p = place(str(m, "game"));
      const char *n = str(m, "n");
      if (p >= 0 || (g < 0 && p == -2)) g = p;
      if (!*n || strlen(n) > 16) continue;
      Who *w = NULL;
      for (int j = 0; j < nwho; j++) if (!strcasecmp(who[j].n, n)) w = &who[j];
      if (!w) { if (nwho == CAP) continue; w = &who[nwho++]; strcpy(w->n, n); w->game = p; w->awake = false; }
      if (w->game == -1) w->game = p;
      if (!json_integer_value(json_object_get(m, "sb"))) w->awake = true;
    }
    if (g >= 0 && g < 96) in[g]++;
    t++;
  }
  // the first number shows straight away; after that one has to hold for a moment, so moving between pages doesn't flicker
  if (total < 0) total = t;
  want = t; want_at = now_ms();
}
void online_frame(const char *where) {
  u32 t = now_ms();
  json_t *m;
  if (!ch) {
    if ((s32)(t - again) < 0) return;
    if (net_state() == NET_OFF) net_begin();
    if (net_state() != NET_UP) { again = t + 1000; return; }
    ch = chan_open("online:arcade", save.dev);
    said[0] = 0;
  }
  while ((m = chan_recv(ch))) { if (!strcmp(str(m, "t"), "state")) count(json_object_get(m, "s")); json_decref(m); }
  if (want >= 0 && want != total && t - want_at > 2500) total = want;
  if (chan_state(ch) == CH_LOST) {
    chan_close(ch); ch = NULL;
    total = want = -1; nwho = 0; memset(in, 0, sizeof in);
    wait_ = wait_ ? wait_ * 2 : 5000;
    if (wait_ > 300000) wait_ = 300000;
    again = t + wait_;
    return;
  }
  const char *me = signed_in() ? save.name : "";
  if (chan_state(ch) == CH_JOINED && (strcmp(said, where) || strcmp(said_as, me)) && t - said_at > 800) {
    json_t *p = json_pack("{s:s,s:s}", "game", where, "on", "wii");
    if (*me) json_object_set_new(p, "n", json_string(me));
    chan_send(ch, json_pack("{s:s,s:o}", "t", "track", "p", p));
    snprintf(said, sizeof said, "%s", where); snprintf(said_as, sizeof said_as, "%s", me);
    said_at = t; wait_ = 0;
  }
}
int online_total(void) { return total; }
int online_in(const char *game) { int p = place(game); return p >= 0 && p < 96 ? in[p] : 0; }
bool online_name(const char *name, char *out, int n) {
  for (int i = 0; i < nwho; i++) if (!strcasecmp(who[i].n, name)) {
    if (!out) return true;
    if (!who[i].awake) snprintf(out, n, "Standby");
    else if (who[i].game >= 0) snprintf(out, n, "Playing %s", games[who[i].game].title);
    else snprintf(out, n, who[i].game == -2 ? "In the Global chat" : "Online");
    return true;
  }
  return false;
}
float online_badge(float x, float y, Align a, float px, int n, const char *what) {
  char b[40];
  sprintf(b, n >= CAP ? "%d+ %s" : "%d %s", n, what);
  float w = text_w(FM, px, b) + px * .9f;
  if (a == AR) x -= w; else if (a == AC) x -= w / 2;
  float r = px * .28f, k = save.still ? 0 : (gFrame % 100) / 100.0f;
  circle(x + r, y, r + r * 1.1f * k, alpha(0x35c46aff, .5f * (1 - k)));
  circle(x + r, y, r, 0x35c46aff);
  text(FM, px, x + px * .9f, y, AL, INK2, b);
  return w;
}
