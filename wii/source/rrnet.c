#include "rrnet.h"
#include "net.h"
#include "rules.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define V_ 13                                     // the game's version at a table
#define WAIT 12000

RrNet rn;
typedef struct { char id[40], name[20], st[8]; bool h; double t; } Who;
static Chan *lobby, *table, *old; static u32 old_at;
static bool tracked, seated_, pairing, private_join, kept;
static char host_id[40], expect[40], want[PARTY][40]; static int wants;
static Who here[16]; static int nhere;
static char gone[PARTY][40]; static int ngone;
static char ready[16][40]; static int ready_g[16], nready;
static int opp_again, me_again;
static enum { LOBBY_, GAME_, END_ } phase;
static double join_t, queue_t; static u32 deadline, go_deadline; static bool going;
static json_t *box[64]; static int nbox;

static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static double num(json_t *o, const char *k) { json_t *v = json_object_get(o, k); return json_is_number(v) ? json_number_value(v) : 0; }
static void clean(char *out, const char *s, const char *none) {
  char *w = out;
  for (; *s && w < out + 16; s++) if (strchr(" _.'-", *s) || (*s >= '0' && *s <= '9') || ((*s | 32) >= 'a' && (*s | 32) <= 'z')) *w++ = *s;
  while (w > out && w[-1] == ' ') w--;
  *w = 0; if (!out[0]) strcpy(out, none);
}
static const char *my_name(void) { static char b[20]; clean(b, save.name, "Player"); return b; }
#define EACH(state, m) const char *k_; json_t *l_, *m; json_object_foreach(state, k_, l_) if ((m = json_array_get(l_, 0)) && json_is_string(json_object_get(m, "id")))

static void empty(void) { for (int i = 0; i < nbox; i++) json_decref(box[i]); nbox = 0; }
static void quit(void) {
  chan_close(lobby); chan_close(table); chan_close(old); lobby = table = old = NULL;
  tracked = seated_ = pairing = private_join = going = false; deadline = go_deadline = 0; host_id[0] = expect[0] = 0; wants = nhere = ngone = nready = 0; phase = LOBBY_; empty();
}
void rn_leave(void) { char me[8]; strcpy(me, rn.me); quit(); memset(&rn, 0, sizeof rn); strcpy(rn.me, me); }
static void fail(const char *s) { rn_leave(); rn_event(RN_ERROR, s); }
static void lost(Chan *c) {
  const int h = chan_http(c);
  fail(h == 403 ? "The Arcade's server isn't letting Wiis in yet. It needs its small Wii update first." : h == 429 ? "The server is busy. Wait a minute, then try again." : net_state() == NET_FAILED ? "This Wii isn't connected to the Internet. Check Wii Settings > Internet." : "Couldn't connect. Check your internet and try again.");
}
static void begin(bool bs) { rn_leave(); rand_id(rn.me, 6); rn.on = true; rn.bs = bs; rn.party = bs; opp_again = me_again = -1; }
static void track(void) {
  static const char *const P[] = {"lobby", "game", "end"};
  if (table) chan_send(table, json_pack("{s:s,s:{s:s,s:s,s:b,s:s,s:f,s:i,s:s}}", "t", "track", "p", "id", rn.me, "n", my_name(), "h", !strcmp(host_id, rn.me), "m", rn.bs ? "bs" : "rr", "t", join_t, "v", V_, "st", P[phase]));
}
static void sit(const char *key, const char *host, const char *exp) {
  char t[64];
  snprintf(host_id, sizeof host_id, "%s", host); snprintf(expect, sizeof expect, "%s", exp);
  rn.opp.id[0] = 0; rn.left = rn.joined = false; rn.g = 0; opp_again = me_again = -1; empty(); phase = LOBBY_; nhere = ngone = nready = 0; rn.seats = 0; join_t = (double)time(NULL) * 1000;
  rn.host = !strcmp(host, rn.me);
  snprintf(t, sizeof t, "rr-t-%s", key);
  table = chan_open(t, rn.me); seated_ = false;
}
void rn_quick(bool bs) {
  const double keep = kept ? queue_t : (double)time(NULL) * 1000;
  kept = false; begin(bs); queue_t = keep; rn.quick = true;
  lobby = chan_open(bs ? "rr-lobby-party" : "rr-lobby", rn.me); tracked = false;
}
static void requeue(void) { const bool bs = rn.bs; kept = true; rn_event(RN_REQUEUE, NULL); rn_quick(bs); }
void rn_create(bool bs) {
  char key[8];
  begin(bs); rand_bytes(rn.code, 5);
  for (int i = 0; i < 5; i++) rn.code[i] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"[(u8)rn.code[i] % 31];
  rn.code[5] = 0; snprintf(key, sizeof key, "c%s", rn.code); sit(key, rn.me, "");
}
void rn_join(const char *code) { char key[8]; begin(false); snprintf(rn.code, sizeof rn.code, "%.5s", code); snprintf(key, sizeof key, "c%.5s", code); private_join = true; sit(key, "", ""); }

void rn_send(const char *ev, json_t *p) {
  if (!p) p = json_object();
  if (!table || chan_state(table) != CH_JOINED) { json_decref(p); return; }
  json_object_set_new(p, "f", json_string(rn.me)); json_object_set_new(p, "g", json_integer(rn.g));
  chan_send(table, json_pack("{s:s,s:s,s:o,s:b}", "t", "b", "e", ev, "p", p, "s", 0));
}
static json_t *take(int i) { json_t *m = box[i]; memmove(box + i, box + i + 1, (--nbox - i) * sizeof *box); return m; }
json_t *rn_take(const char *a, const char *b) { for (int i = 0; i < nbox; i++) { const char *e = str(box[i], "ev"); if (!strcmp(e, a) || (b && !strcmp(e, b))) return take(i); } return NULL; }
json_t *rn_take_from(const char *a, const char *who) { for (int i = 0; i < nbox; i++) if (!strcmp(str(box[i], "ev"), a) && !strcmp(str(box[i], "f"), who) && (int)num(box[i], "g") == rn.g) return take(i); return NULL; }
json_t *rn_turn(int s) {
  for (int i = nbox - 1; i >= 0; i--) if (!strcmp(str(box[i], "ev"), "turn") && ((int)num(box[i], "g") < rn.g || (int)num(box[i], "s") < s)) json_decref(take(i));
  for (int i = 0; i < nbox; i++) if (!strcmp(str(box[i], "ev"), "turn") && (int)num(box[i], "g") == rn.g && (int)num(box[i], "s") == s) return take(i);
  return NULL;
}
bool rn_gone(const char *id) { for (int i = 0; i < ngone; i++) if (!strcmp(gone[i], id)) return true; return false; }
void rn_new_game(void) { rn.g++; empty(); }
static int seat_of(const char *id) { for (int i = 0; i < rn.seats; i++) if (!strcmp(rn.seat[i].id, id)) return i; return PARTY; }
static bool is_ready(const char *id) { for (int i = 0; i < nready; i++) if (!strcmp(ready[i], id)) return ready_g[i] == rn.g; return false; }
static void set_ready(const char *id, int g) { int i = 0; while (i < nready && strcmp(ready[i], id)) i++; if (i == 16) return; if (i == nready) { snprintf(ready[i], sizeof ready[i], "%s", id); nready++; } ready_g[i] = g; }

// ---------- a Buckshot table ----------
static int by_seat(const void *a, const void *b) {   // the last game's order, then the host, then whoever came first
  const Who *x = a, *y = b; const int i = seat_of(x->id) - seat_of(y->id);
  return i ? i : x->h != y->h ? y->h - x->h : x->t != y->t ? (x->t < y->t ? -1 : 1) : strcmp(x->id, y->id);
}
static void show_here(void) { rn.n_here = 0; for (int i = 0; i < nhere && i < PARTY * 2; i++) { Seat *s = &rn.here[rn.n_here++]; strcpy(s->id, here[i].id); strcpy(s->name, here[i].name); } rn.host = nhere && !strcmp(here[0].id, rn.me); }
static void start_with(int g) {
  wants = 0; deadline = 0; rn.g = g; ngone = 0; phase = GAME_; rn.in_game = true;
  for (int i = nbox - 1; i >= 0; i--) if ((int)num(box[i], "g") < g) json_decref(take(i));
  track(); rn_event(RN_START, NULL);
}
bool rn_start(void) {
  if (!rn.party || !table || !rn.host || phase == GAME_ || nhere < 2) return false;
  json_t *l = json_array();
  rn.seats = nhere < PARTY ? nhere : PARTY;
  for (int i = 0; i < rn.seats; i++) { strcpy(rn.seat[i].id, here[i].id); strcpy(rn.seat[i].name, here[i].name); json_array_append_new(l, json_pack("{s:s,s:s}", "id", here[i].id, "n", here[i].name)); }
  rn.g++; rn_send("start", json_pack("{s:o}", "p", l)); start_with(rn.g);
  return true;
}
static void host_check(void) {
  if (!rn.party || !table || !rn.joined || !rn.host) return;
  if (phase == LOBBY_ && wants) { for (int i = 0; i < wants; i++) { bool in = false; for (int k = 0; k < nhere; k++) if (!strcmp(here[k].id, want[i])) in = true; if (!in) return; } rn_start(); return; }
  if (phase == END_ && is_ready(rn.me) && nhere >= 2) { for (int i = 0; i < nhere; i++) if (strcmp(here[i].id, rn.me) && !is_ready(here[i].id) && seat_of(here[i].id) < PARTY) return; rn_start(); }
}
static void on_start(json_t *m) {
  json_t *l = json_object_get(m, "p"), *x; size_t i; Seat s[PARTY]; int n = 0; bool in = false; const int g = num(m, "g");
  if (phase == GAME_ && g <= rn.g) return;
  json_array_foreach(l, i, x) if (n < PARTY && json_is_string(json_object_get(x, "id"))) { snprintf(s[n].id, sizeof s[n].id, "%s", str(x, "id")); if (!strcmp(s[n].id, rn.me)) { in = true; strcpy(s[n].name, my_name()); } else clean(s[n].name, str(x, "n"), "Stranger"); n++; }
  if (!in) { if (phase == LOBBY_) { if (rn.quick) requeue(); else fail("That table is full (6 players)."); } return; }
  memcpy(rn.seat, s, sizeof s); rn.seats = n; start_with(g);
}
static void on_party(json_t *state) {
  nhere = 0;
  { Who *w = &here[nhere++]; strcpy(w->id, rn.me); strcpy(w->name, my_name()); w->h = !strcmp(host_id, rn.me); w->t = join_t; w->st[0] = 0; }
  EACH(state, m) if (strcmp(str(m, "id"), rn.me) && num(m, "v") == V_ && nhere < 16) { Who *w = &here[nhere++]; snprintf(w->id, sizeof w->id, "%s", str(m, "id")); clean(w->name, str(m, "n"), "Stranger"); w->h = json_is_true(json_object_get(m, "h")); w->t = num(m, "t"); snprintf(w->st, sizeof w->st, "%s", str(m, "st")); }
  qsort(here, nhere, sizeof *here, by_seat); show_here();
  if (phase != LOBBY_) {
    for (int i = 0; i < rn.seats; i++) { const char *id = rn.seat[i].id; if (!strcmp(id, rn.me) || rn_gone(id)) continue; bool in = false; for (int k = 0; k < nhere; k++) if (!strcmp(here[k].id, id)) in = true; if (!in) { strcpy(gone[ngone++], id); rn_event(RN_GONE, rn.seat[i].name); } }
  } else if (!rn.joined) {
    if (strcmp(host_id, rn.me)) {
      if (nhere < 2) return;
      if (!strcmp(here[0].st, "game")) { fail("That table is in the middle of a game. Try again when it's over."); return; }
      if (nhere > PARTY) { fail("That table is full (6 players)."); return; }
    }
    rn.joined = true; if (!rn.quick) deadline = 0;
  }
  rn_event(RN_LOBBY, NULL); host_check();
}
void rn_end(void) { phase = END_; rn.in_game = false; track(); host_check(); }
void rn_again(void) {
  if (rn.party) { set_ready(rn.me, rn.g); rn_send("again", NULL); rn_event(RN_AGAIN, NULL); host_check(); }
  else { me_again = rn.g; rn_send("again", NULL); rn_event(RN_AGAIN, NULL); }
}
bool rn_both_again(void) { return me_again == rn.g && opp_again == rn.g; }
bool rn_alone(void) { return !rn.on || (rn.party ? nhere < 2 : rn.left); }
void rn_ready(int *r, int *t) { *r = 0; *t = nhere; for (int i = 0; i < nhere; i++) *r += is_ready(here[i].id) || (strcmp(here[i].id, rn.me) && seat_of(here[i].id) == PARTY); }

static void on_table(json_t *state) {
  json_t *pick = NULL, *h = NULL; int others = 0; bool here_ = false, bs = false;
  { EACH(state, m) { if (!strcmp(str(m, "id"), rn.me)) continue; if (json_is_true(json_object_get(m, "h")) && !h) h = m; if (!strcmp(str(m, "m"), "bs") && num(m, "v") == V_) bs = true; } }
  if (!rn.party && !rn.opp.id[0] && !host_id[0] && (h ? !strcmp(str(h, "m"), "bs") : bs)) {      // a code for a Buckshot table
    if (h && num(h, "v") != V_) { fail("That table is on another version of the game."); return; }
    rn.party = rn.bs = true; track();
  }
  if (rn.party) { on_party(state); return; }
  { EACH(state, m) {
    const char *id = str(m, "id"); if (!strcmp(id, rn.me)) continue;
    others++;
    if (rn.opp.id[0]) { if (!strcmp(id, rn.opp.id)) here_ = true; }
    else if (expect[0]) { if (!strcmp(id, expect)) pick = m; }
    else if (rn.host) { if (!pick) pick = m; }
  } }
  if (rn.opp.id[0]) { if (!here_ && !rn.left) { rn.left = true; rn_event(RN_LEFT, NULL); } return; }
  if (!host_id[0]) { if (others > 1) { fail("That table is full."); return; } pick = h; }
  if (!pick) return;
  if (!host_id[0]) snprintf(host_id, sizeof host_id, "%s", str(pick, "id"));
  if (!rn.host) rn.bs = !strcmp(str(pick, "m"), "bs");
  snprintf(rn.opp.id, sizeof rn.opp.id, "%s", str(pick, "id")); clean(rn.opp.name, str(pick, "n"), "Stranger");
  deadline = 0; rn_event(RN_MATCHED, NULL);
}
static void on_msg(const char *ev, json_t *p) {
  const char *f = str(p, "f");
  if (rn.party) {
    if (!*f || !strcmp(f, rn.me)) return;
    if (!strcmp(ev, "again")) { set_ready(f, num(p, "g")); rn_event(RN_AGAIN, NULL); host_check(); return; }
    if (!strcmp(ev, "start")) { on_start(p); return; }
  } else {
    if (!rn.opp.id[0] || strcmp(f, rn.opp.id)) return;
    if (!strcmp(ev, "again")) { opp_again = num(p, "g"); rn_event(RN_AGAIN, NULL); return; }
  }
  if ((int)num(p, "g") < rn.g || nbox == 64) return;
  json_t *m = json_copy(p); json_object_set_new(m, "ev", json_string(ev)); box[nbox++] = m;
}

// ---------- quick match ----------
typedef struct { const char *id; double t; } Wait;
static int by_age(const void *a, const void *b) { const Wait *x = a, *y = b; return x->t != y->t ? (x->t < y->t ? -1 : 1) : strcmp(x->id, y->id); }
static char group[PARTY][40]; static int ngroup;
static void go(void) {                            // the one who has waited longest sends everyone to a table
  json_t *l = json_array();
  for (int i = 0; i < ngroup; i++) { json_array_append_new(l, json_string(group[i])); strcpy(want[i], group[i]); }
  chan_send(lobby, json_pack("{s:s,s:s,s:{s:s,s:o},s:b}", "t", "b", "e", "go", "p", "f", rn.me, "ids", l, "s", 0));
  old = lobby; old_at = now_ms() + 600; lobby = NULL; rn.go_at = 0; going = false;
  const int n = ngroup; char key[12]; snprintf(key, sizeof key, "q%s", rn.me); sit(key, rn.me, ""); wants = n; deadline = now_ms() + 6000;
}
static void on_lobby(json_t *state) {
  Wait q[200]; int n = 0, me = -1;
  EACH(state, m) if (n < 200 && (!rn.bs || num(m, "v") == V_)) q[n++] = (Wait){str(m, "id"), num(m, "t")};
  qsort(q, n, sizeof *q, by_age);
  for (int i = 0; i < n; i++) if (!strcmp(q[i].id, rn.me)) me = i;
  if (me < 0) return;
  if (!rn.bs) {
    rn.waiting = n; rn_event(RN_QUEUE, NULL);
    const int o = me % 2 == 0 ? me + 1 : me - 1; if (o >= n || pairing) return;
    char key[24], other[40]; snprintf(other, sizeof other, "%s", q[o].id); const char *h = me % 2 == 0 ? rn.me : other, *g = me % 2 == 0 ? other : rn.me;
    snprintf(key, sizeof key, "q%.11s%.11s", h, g); pairing = true; sit(key, h, other); deadline = now_ms() + 8000;
    return;
  }
  const int s = me / PARTY * PARTY; ngroup = 0; while (ngroup < PARTY && s + ngroup < n) { snprintf(group[ngroup], sizeof *group, "%s", q[s + ngroup].id); ngroup++; }
  rn.waiting = ngroup; rn_event(RN_QUEUE, NULL);
  if (strcmp(group[0], rn.me)) { going = false; return; }
  if (ngroup >= PARTY) { go(); return; }
  if (ngroup < 2) { going = false; rn.go_at = 0; return; }
  if (!going) { going = true; go_deadline = now_ms() + WAIT; rn.go_at = now_ms() + WAIT; }
  chan_send(lobby, json_pack("{s:s,s:s,s:{s:i},s:b}", "t", "b", "e", "cd", "p", "ms", (int)(go_deadline - now_ms()), "s", 0));
}
void rn_update(void) {
  json_t *m;
  if (old && (int)(now_ms() - old_at) > 0) { chan_close(old); old = NULL; }
  if (lobby) {
    if (!tracked && chan_state(lobby) == CH_JOINED) {
      json_t *p = json_pack("{s:s,s:s,s:f}", "id", rn.me, "n", my_name(), "t", queue_t); if (rn.bs) json_object_set_new(p, "v", json_integer(V_));
      chan_send(lobby, json_pack("{s:s,s:o}", "t", "track", "p", p)); tracked = true;
    }
    Chan *c = lobby;
    while (lobby == c && !pairing && (m = chan_recv(c))) {
      const char *t = str(m, "t"), *e = str(m, "e"); json_t *p = json_object_get(m, "p");
      if (!strcmp(t, "state")) on_lobby(json_object_get(m, "s"));
      else if (!strcmp(t, "b") && !strcmp(e, "cd")) { const double ms = num(p, "ms"); if (ms > 0) rn.go_at = now_ms() + (ms < WAIT ? ms : WAIT); rn_event(RN_QUEUE, NULL); }
      else if (!strcmp(t, "b") && !strcmp(e, "go")) {
        json_t *l = json_object_get(p, "ids"), *x; size_t i; bool in = false; json_array_foreach(l, i, x) if (json_is_string(x) && !strcmp(json_string_value(x), rn.me)) in = true;
        if (in) { char key[44], h[40]; snprintf(h, sizeof h, "%s", str(p, "f")); snprintf(key, sizeof key, "q%s", h); chan_close(lobby); lobby = NULL; rn.go_at = 0; sit(key, h, ""); deadline = now_ms() + 14000; }
      }
      json_decref(m);
    }
    if (pairing && lobby) { chan_close(lobby); lobby = NULL; }
    if (lobby && chan_state(lobby) == CH_LOST) { lost(lobby); return; }
    if (lobby && going && (int)(now_ms() - go_deadline) > 0) go();
    return;
  }
  if (!table) return;
  if (!seated_ && chan_state(table) == CH_JOINED) { seated_ = true; track(); if (private_join) deadline = now_ms() + 6000; rn_event(RN_LOBBY, NULL); }
  Chan *c = table;
  while (table == c && (m = chan_recv(c))) {
    const char *t = str(m, "t");
    if (!strcmp(t, "state")) on_table(json_object_get(m, "s")); else if (!strcmp(t, "b")) on_msg(str(m, "e"), json_object_get(m, "p"));
    json_decref(m);
  }
  if (!table) return;
  if (chan_state(table) == CH_LOST) { lost(table); return; }
  if (deadline && (int)(now_ms() - deadline) > 0) {
    deadline = 0;
    if (private_join && !rn.joined && !rn.opp.id[0]) { char b[60]; snprintf(b, sizeof b, "Nobody is at table %s.", rn.code); fail(b); }
    else if (rn.party && phase == LOBBY_ && rn.quick) { if (wants && nhere >= 2) { wants = 0; rn_start(); } else requeue(); }
    else if (!rn.party && !rn.opp.id[0] && rn.quick) requeue();
  }
}
