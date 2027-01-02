#include "match.h"
#include "net.h"
#include "rules.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

Match match;
static char base[8], lobby_name[16], expect[40], host_id[40];
static char mode[8]; static int ver;
static Chan *lobby, *table;
static bool tracked, pairing, private_join;
static u32 deadline;
static double queue_t, my_r = -1, my_rd;
static json_t *held;

static void fail(const char *s) {
  match_leave();
  snprintf(match.error, sizeof match.error, "%s", s);
  match.st = M_FAILED;
}
static void lost(Chan *c) {
  int h = chan_http(c);
  if (h == 403) fail("The Arcade's server isn't letting Wiis in yet. It needs its small Wii update first.");
  else if (h == 429) fail("The server is busy. Wait a minute, then try again.");
  else if (net_state() == NET_FAILED) fail("This Wii isn't connected to the Internet. Check Wii Settings > Internet.");
  else fail("Couldn't connect to The Arcade. Check your Internet and try again.");
}

static void start(const char *b, const char *tc) {
  match_leave();
  memset(&match, 0, sizeof match);
  snprintf(base, sizeof base, "%s", b);
  snprintf(match.tc, sizeof match.tc, "%s", tc);
  rand_id(match.me, 6);
  match.opp_r = -1;
  match.st = M_JOINING;
}
void match_kind(const char *m, int v) { snprintf(mode, sizeof mode, "%s", m ? m : ""); ver = m ? v : 0; }
static void track(void) {
  json_t *p = json_pack("{s:s,s:s,s:b}", "id", match.me, "n", save.name, "h", match.host);
  if (match.tc[0]) json_object_set_new(p, "tc", json_string(match.tc));
  if (ver) { json_object_set_new(p, "m", json_string(mode)); json_object_set_new(p, "v", json_integer(ver)); }
  else if (my_r >= 0) { json_object_set_new(p, "r", json_integer((int)(my_r + .5))); json_object_set_new(p, "rd", json_integer((int)(my_rd + .5))); }
  chan_send(table, json_pack("{s:s,s:o}", "t", "track", "p", p));
}
void match_rating(double r, double rd) {
  if (r == my_r && rd == my_rd) return;
  my_r = r; my_rd = rd < 30 ? 30 : rd > 350 ? 350 : rd;
  if (table && tracked) track();
}
static void seat(const char *key, const char *host, const char *exp) {
  char t[64];
  snprintf(match.key, sizeof match.key, "%s", key);
  snprintf(host_id, sizeof host_id, "%s", host);
  snprintf(expect, sizeof expect, "%s", exp);
  match.host = !strcmp(host, match.me);
  snprintf(t, sizeof t, "%s-t-%s", base, key);
  table = chan_open(t, match.me);
  tracked = false;
}
void match_quick(const char *b, const char *l, const char *tc) {
  char keep[16];
  snprintf(keep, sizeof keep, "%s", l);       // l may be our own copy
  start(b, tc);
  snprintf(lobby_name, sizeof lobby_name, "%s", keep);
  lobby = chan_open(lobby_name, match.me);
  queue_t = (double)time(NULL) * 1000;
}
void match_create(const char *b, const char *tc) {
  char key[8];
  start(b, tc);
  rand_bytes(match.code, 5);
  for (int i = 0; i < 5; i++) match.code[i] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"[(u8)match.code[i] % 31];
  match.code[5] = 0;
  snprintf(key, sizeof key, "c%s", match.code);
  seat(key, match.me, "");
}
void match_join(const char *b, const char *tc, const char *code) {
  char key[8];
  start(b, tc);
  snprintf(match.code, sizeof match.code, "%.5s", code);
  snprintf(key, sizeof key, "c%.5s", code);
  private_join = true;
  seat(key, "", "");
}
void match_leave(void) {
  chan_close(lobby); chan_close(table);
  lobby = table = NULL;
  tracked = pairing = private_join = false;
  deadline = 0;
  match.st = M_IDLE;
}
void match_send(const char *ev, json_t *p) {
  if (!table || chan_state(table) != CH_JOINED) { json_decref(p); return; }
  json_object_set_new(p, "f", json_string(match.me));
  chan_send(table, json_pack("{s:s,s:s,s:o,s:b}", "t", "b", "e", ev, "p", p, "s", 0));
}

static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static double num(json_t *o, const char *k, double d) { json_t *v = json_object_get(o, k); return json_is_number(v) ? json_number_value(v) : d; }
// one entry for everyone in the room: the first thing each says about itself
#define EACH(state, m) const char *k_; json_t *l_, *m; json_object_foreach(state, k_, l_) if ((m = json_array_get(l_, 0)) && json_is_string(json_object_get(m, "id")))

static bool known_tc(const char *s) {
  static const char *const k[] = {"15+0","30+0","0+1","60+0","60+1","120+1","180+0","180+2","300+0","300+3","600+0","600+5","900+10","1800+0","3600+30","5400+30"};
  for (unsigned i = 0; i < sizeof k / sizeof *k; i++) if (!strcmp(k[i], s)) return true;
  return false;
}
typedef struct { const char *id; double t; } Waiter;
static int by_age(const void *a, const void *b) {
  const Waiter *x = a, *y = b;
  return x->t != y->t ? (x->t < y->t ? -1 : 1) : strcmp(x->id, y->id);
}
static void on_lobby(json_t *state) {
  Waiter q[200];
  int n = 0, me = -1;
  EACH(state, m) {
    const char *tc = str(m, "tc");
    if (match.tc[0] && strcmp(known_tc(tc) ? tc : "m90", match.tc)) continue;
    if (ver && num(m, "v", 0) != ver) continue;
    if (n < 200) q[n++] = (Waiter){str(m, "id"), num(m, "t", 0)};
  }
  qsort(q, n, sizeof *q, by_age);
  for (int i = 0; i < n; i++) if (!strcmp(q[i].id, match.me)) me = i;
  if (me < 0) return;
  match.waiting = n; match.st = M_QUEUE;
  int o = me % 2 == 0 ? me + 1 : me - 1;
  if (o >= n || pairing) return;
  // the older of each two is the host
  char key[24], other[40];
  snprintf(other, sizeof other, "%s", q[o].id);
  const char *h = me % 2 == 0 ? match.me : other, *g = me % 2 == 0 ? other : match.me;
  snprintf(key, sizeof key, "q%s%.*s%.*s", mode, ver ? 8 : 11, h, ver ? 8 : 11, g);
  pairing = true;
  match.st = M_SEATING;
  seat(key, h, other);
  deadline = now_ms() + 8000;
}
static MatchEvent on_table(json_t *state) {
  json_t *pick = NULL;
  int others = 0;
  bool here = false;
  EACH(state, m) {
    const char *id = str(m, "id");
    json_t *s = json_object_get(m, "s");
    if (!strcmp(id, match.me) || (s && json_number_value(s) != 0)) continue;      // us, or someone watching
    others++;
    if (match.opp[0]) { if (!strcmp(id, match.opp)) { here = true; pick = m; } }
    else if (expect[0]) { if (!strcmp(id, expect)) pick = m; }
    else if (match.host) { if (!pick) pick = m; }
    else if (json_is_true(json_object_get(m, "h")) && !pick) pick = m;
  }
  if (match.opp[0]) {
    if (here) { match.opp_r = num(pick, "r", -1); match.opp_rd = num(pick, "rd", 350); }
    else if (!match.left) { match.left = true; return EV_LEFT; }
    return EV_NONE;
  }
  if (!host_id[0] && others > 1) { fail(ver ? "That room is full." : "That table is full."); return EV_LOST; }
  if (!pick) return EV_NONE;
  snprintf(match.opp, sizeof match.opp, "%s", str(pick, "id"));
  if (!host_id[0]) snprintf(host_id, sizeof host_id, "%s", match.opp);
  char *w = match.name;
  for (const char *p = str(pick, "n"); *p && w < match.name + 16; p++) if (strchr(" _.'-", *p) || (*p >= '0' && *p <= '9') || ((*p | 32) >= 'a' && (*p | 32) <= 'z')) *w++ = *p;
  *w = 0;
  if (!match.name[0]) strcpy(match.name, "Opponent");
  if (ver && num(pick, "v", 0) != ver) { char b[90]; snprintf(b, sizeof b, "%s has a different version of the game. Update them both.", match.name); fail(b); return EV_LOST; }
  const char *tc = str(pick, "tc");
  snprintf(match.opp_tc, sizeof match.opp_tc, "%s", known_tc(tc) ? tc : "m90");
  match.opp_r = num(pick, "r", -1); match.opp_rd = num(pick, "rd", 350);
  deadline = 0;
  match.st = M_PLAYING;
  return EV_MATCHED;
}

MatchEvent match_update(json_t **payload) {
  json_t *m;
  if (payload) *payload = NULL;
  if (held) { json_decref(held); held = NULL; }
  if (lobby) {
    if (!tracked && chan_state(lobby) == CH_JOINED) {
      json_t *p = json_pack("{s:s,s:s,s:f}", "id", match.me, "n", save.name, "t", queue_t);
      if (ver) json_object_set_new(p, "v", json_integer(ver));
      if (match.tc[0] && strcmp(match.tc, "m90")) json_object_set_new(p, "tc", json_string(match.tc));
      chan_send(lobby, json_pack("{s:s,s:o}", "t", "track", "p", p));
      tracked = true;
    }
    while (lobby && !pairing && (m = chan_recv(lobby))) {
      if (!strcmp(str(m, "t"), "state")) on_lobby(json_object_get(m, "s"));
      json_decref(m);
    }
    if (pairing) { chan_close(lobby); lobby = NULL; }
    else if (chan_state(lobby) == CH_LOST) { lost(lobby); return EV_LOST; }
    return EV_NONE;
  }
  if (!table) return EV_NONE;
  if (!tracked && chan_state(table) == CH_JOINED) {
    track();
    tracked = true;
    if (match.st == M_JOINING) match.st = M_TABLE_WAIT;
    if (private_join) deadline = now_ms() + 6000;
  }
  while ((m = chan_recv(table))) {
    const char *t = str(m, "t");
    MatchEvent ev = EV_NONE;
    if (!strcmp(t, "state")) ev = on_table(json_object_get(m, "s"));
    else if (!strcmp(t, "b")) {
      const char *e = str(m, "e");
      json_t *p = json_object_get(m, "p");
      if (ver) { if (match.opp[0] && !strcmp(str(p, "f"), match.opp)) { ev = EV_MSG; snprintf(match.ev, sizeof match.ev, "%s", e); } }
      else if (!strcmp(e, "look")) ev = EV_LOOK;
      else if (match.opp[0] && !strcmp(str(p, "f"), match.opp)) ev = !strcmp(e, "mv") ? EV_MOVE : !strcmp(e, "resign") ? EV_RESIGN : !strcmp(e, "again") ? EV_AGAIN : EV_NONE;
      if (payload) *payload = p;
    }
    if (ev != EV_NONE) { held = m; return ev; }
    json_decref(m);
    if (!table) return EV_NONE;
  }
  if (chan_state(table) == CH_LOST) { lost(table); return EV_LOST; }
  if (deadline && (int)(now_ms() - deadline) > 0) {
    if (private_join) { char b[60]; snprintf(b, sizeof b, ver ? "Nobody is in room %s." : "Nobody is at table %s.", match.code); fail(b); return EV_LOST; }
    double t = queue_t;                       // they didn't turn up: back in the queue, keeping our place
    char tc[12], b[8];
    strcpy(tc, match.tc); strcpy(b, base);
    match_quick(b, lobby_name, tc);
    queue_t = t;
  }
  return EV_NONE;
}
