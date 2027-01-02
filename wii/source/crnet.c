// Card Royale online, on the website's own channels (its 60-net.js): a queue everybody searching is in, where the first two
// pair up; then a channel for the two of them, where one Wii or browser runs the battle and sends ten snapshots a second.
#include "cr.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define VER "1.2"
static char me_[24], queue_[24], opp_id[44], code_[12], inv_to[44], inv_code[12]; static CrKind kind_; static CrProf mine, duo_bots[2];
static Chan *q, *ch, *tv, *peek, *spec; static CrNetState st; static int searching, http_; static bool tracked, hosting, matched, have_bots, ch_tracked, hi_sent, tv_tracked, spec_on;
static double consider_at, inv_at, hello_at, start_till, peer_at, snap_at, end_at[3], t0, look_at, tv_t, resend_till; static int end_w, end_cr[2]; static json_t *start_msg; static char tv_info[200];
static struct { char id[44]; double t; } L[64]; static int nL;
static CrTv list[40]; static int nlist = -1; static double spec_till;

static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static double num(json_t *o, const char *k) { json_t *v = json_object_get(o, k); return json_is_number(v) ? json_number_value(v) : 0; }
static int lim(double v, int lo, int hi) { return !(v >= lo) ? lo : v > hi ? hi : (int)v; }
static void name_(char *o, int n, const char *s) { char *r = ui_readable(s); const char *p = r ? r : ""; while (*p == ' ') p++; int k = 0, chars = 0; while (*p && k < n - 4) { const u8 c = *p; if ((c & 0xc0) != 0x80 && ++chars > 16) break; if (c < 32 || c == '<' || c == '>') { p++; continue; } o[k++] = *p++; } while (k && o[k - 1] == ' ') k--; o[k] = 0; if (!k) strcpy(o, "Player"); free(r); }

json_t *prof_json(const CrProf *p) {
  json_t *deck = json_array(), *lv = json_object(); for (int i = 0; i < 8; i++) { const char *id = cr_def(p->deck[i])->id; json_array_append_new(deck, json_string(id)); json_object_set_new(lv, id, json_integer(p->lv[p->deck[i]])); }
  return json_pack("{s:s,s:s,s:i,s:i,s:o,s:o,s:{s:s,s:i,s:i,s:i,s:i,s:i,s:i,s:s},s:s}", "id", p->id, "name", p->name, "tr", p->tr, "kl", p->kl, "deck", deck, "lv", lv, "st", "tag", p->tag, "best", p->best, "wins", p->wins, "losses", p->losses, "draws", p->draws, "three", p->three, "found", p->found, "fav", cr_def(p->fav < CR_CARDS ? p->fav : 0)->id, "sk", crSkinId[p->skin]);
}
bool prof_read(json_t *j, CrProf *p) {              // never trust what the other player sends
  memset(p, 0, sizeof *p); if (!json_is_object(j)) return false;
  json_t *d = json_object_get(j, "deck"), *lv = json_object_get(j, "lv"), *s = json_object_get(j, "st"); int n = 0; memset(p->lv, 1, sizeof p->lv);
  for (size_t i = 0; i < json_array_size(d) && n < 8; i++) { const char *c = json_string_value(json_array_get(d, i)); const int k = c ? cr_card(c) : -1; if (k < 0 || k >= CR_CARDS) continue; for (int m = 0; m < n; m++) if (p->deck[m] == k) return false; p->deck[n++] = k; p->lv[k] = lim(num(lv, c), 1, CR_MAXLV); }
  if (n != 8) return false;
  snprintf(p->id, sizeof p->id, "%.15s", str(j, "id")); name_(p->name, sizeof p->name, str(j, "name")); p->tr = lim(num(j, "tr"), 0, 99999); p->kl = lim(num(j, "kl"), 1, CR_MAXKL);
  const char *t = str(s, "tag"); if (*t == '#' && strlen(t) < 12 && strspn(t + 1, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == strlen(t + 1)) strcpy(p->tag, t);
  p->best = lim(num(s, "best"), 0, 99999); p->wins = lim(num(s, "wins"), 0, 9999999); p->losses = lim(num(s, "losses"), 0, 9999999); p->draws = lim(num(s, "draws"), 0, 9999999); p->three = lim(num(s, "three"), 0, 9999999); p->found = lim(num(s, "found"), 0, CR_CARDS);
  const int f = cr_card(str(s, "fav")); p->fav = f >= 0 && f < CR_CARDS ? f : p->deck[0]; for (int i = 0; i < SKINS; i++) if (!strcmp(str(j, "sk"), crSkinId[i])) p->skin = i;
  return true;
}

// ---- what happened in a battle, as the website words it
static const char *const EV[] = {"play", "boom", "land", "spell", "bolt", "wake", "proj", "hit", "beam", "elx", "heal", "jump", "charge", "tdown", "die", "end", "x2", "x3", "ot", "tb"};
static double r2(double v) { return round(v * 100) / 100; }
static const char *idof(int c) { return c < CR_CARDS || (c >= CR_TOKEN0 && c < CR_TOKEN0 + CR_TOKENS) ? cr_def(c)->id : "knight"; }
json_t *cr_ev_json(const CrEv *e) {
  const char *n = EV[e->e];
  switch (e->e) {
    case CE_PLAY: return json_pack("{s:s,s:i,s:s,s:f,s:f,s:i,s:i}", "e", n, "s", e->s, "c", idof(e->c), "x", r2(e->x), "y", r2(e->y), "k", e->tick, "q", e->q);
    case CE_BOOM: return json_pack("{s:s,s:f,s:f,s:f,s:s}", "e", n, "x", r2(e->x), "y", r2(e->y), "r", r2(e->r), "k", e->k ? e->k : "");
    case CE_LAND: return json_pack("{s:s,s:i,s:f,s:f,s:f}", "e", n, "id", e->id, "x", r2(e->x), "y", r2(e->y), "r", r2(e->r));
    case CE_SPELL: return json_pack("{s:s,s:i,s:s,s:f,s:f,s:f,s:f,s:f,s:i}", "e", n, "s", e->s, "c", idof(e->c), "x", r2(e->x), "y", r2(e->y), "d", r2(e->d), "sx", r2(e->tx), "sy", r2(e->ty), "id", e->id);
    case CE_BOLT: return json_pack("{s:s,s:f,s:f,s:i}", "e", n, "x", r2(e->x), "y", r2(e->y), "id", e->id);
    case CE_PROJ: return json_pack("{s:s,s:s,s:f,s:f,s:i,s:f,s:f,s:f,s:f,s:i}", "e", n, "k", e->k ? e->k : "", "x", r2(e->x), "y", r2(e->y), "tg", e->tg, "tx", r2(e->tx), "ty", r2(e->ty), "spd", r2(e->r), "lob", r2(e->d), "from", e->id);
    case CE_BEAM: return json_pack("{s:s,s:i,s:i,s:i}", "e", n, "a", e->id, "tg", e->tg, "lvl", e->lvl);
    case CE_ELX: return e->n ? json_pack("{s:s,s:i,s:f,s:f,s:i}", "e", n, "s", e->s, "x", r2(e->x), "y", r2(e->y), "n", (int)e->n) : json_pack("{s:s,s:i,s:i,s:f,s:f}", "e", n, "id", e->id, "s", e->s, "x", r2(e->x), "y", r2(e->y));
    case CE_HEAL: return json_pack("{s:s,s:f,s:f,s:f}", "e", n, "x", r2(e->x), "y", r2(e->y), "r", r2(e->r));
    case CE_WAKE: case CE_JUMP: case CE_CHARGE: return json_pack("{s:s,s:i}", "e", n, "id", e->id);
    case CE_TDOWN: { json_t *o = json_pack("{s:s,s:i,s:i,s:f,s:f}", "e", n, "id", e->id, "s", e->s, "x", r2(e->x), "y", r2(e->y)); if (e->king) json_object_set_new(o, "king", json_integer(1)); return o; }
    case CE_DIE: return json_pack("{s:s,s:i,s:s,s:f,s:f,s:i,s:i}", "e", n, "id", e->id, "c", idof(e->c), "x", r2(e->x), "y", r2(e->y), "s", e->s, "air", e->air);
    case CE_END: return json_pack("{s:s,s:i}", "e", n, "w", e->w);
    case CE_X2: case CE_X3: case CE_OT: case CE_TB: return json_pack("{s:s}", "e", n);
    default: return NULL;
  }
}
static const char *keep(const char *s) { static char *k[96]; static int n; for (int i = 0; i < n; i++) if (!strcmp(k[i], s)) return k[i]; if (n == 96 || strlen(s) > 20) return ""; return k[n++] = strdup(s); }
bool cr_ev_read(json_t *j, CrEv *e) {
  const char *n = str(j, "e"); int k = 0; while (k < 20 && strcmp(EV[k], n)) k++; if (k == 20) return false;
  memset(e, 0, sizeof *e); e->e = k; e->s = num(j, "s") != 0; if (k == CE_PLAY) e->tick = num(j, "k"); e->x = num(j, "x"); e->y = num(j, "y"); e->r = fmin(12, num(j, "r")); e->id = num(j, k == CE_BEAM || k == CE_HIT ? "a" : k == CE_PROJ ? "from" : "id"); e->tg = num(j, "tg"); e->n = num(j, "n"); e->lvl = lim(num(j, "lvl"), 0, 2); e->air = num(j, "air") != 0; e->king = num(j, "king") != 0; e->q = num(j, "q") != 0; e->w = num(j, "w");
  if (!(fabsf(e->x) < 60) || !(fabsf(e->y) < 60)) return false;
  if (k == CE_PLAY || k == CE_SPELL || k == CE_DIE) { const int c = cr_card(str(j, "c")); if (c < 0) return false; e->c = c; }
  if (k == CE_PROJ) { e->tx = num(j, "tx"); e->ty = num(j, "ty"); e->r = lim(num(j, "spd"), 1, 60); e->d = num(j, "lob"); } else if (k == CE_SPELL) { e->tx = num(j, "sx"); e->ty = num(j, "sy"); e->d = num(j, "d"); }
  if (k == CE_PROJ || k == CE_BOOM || k == CE_HIT) e->k = keep(str(j, "k"));
  return true;
}

// ---- the queue
static void send_to(Chan *c, const char *ev, json_t *p) { if (c && chan_state(c) == CH_JOINED) chan_send(c, json_pack("{s:s,s:s,s:o,s:b}", "t", "b", "e", ev, "p", p ? p : json_object(), "s", 0)); else json_decref(p); }
static void drop(void) { chan_close(q); q = NULL; if (ch) send_to(ch, "bye", NULL); chan_close(ch); ch = NULL; chan_close(tv); tv = NULL; json_decref(start_msg); start_msg = NULL; matched = hosting = tracked = ch_tracked = hi_sent = tv_tracked = false; inv_to[0] = 0; nL = 0; memset(end_at, 0, sizeof end_at); }
void cr_net_cancel(void) { drop(); st = CN_OFF; }
void cr_net_leave(void) { drop(); chan_close(spec); spec = NULL; spec_on = false; st = CN_OFF; }
static void begin(void) { drop(); st = CN_CONNECTING; t0 = (double)time(NULL) * 1000; searching = 0; http_ = 0; q = chan_open(queue_, me_); }
void cr_net_search(const char *queue, CrKind k, const CrProf *bots) {
  if (!me_[0]) rand_id(me_, 10); snprintf(queue_, sizeof queue_, "%s", queue); kind_ = k; meta_profile(&mine); strcpy(mine.id, me_); have_bots = bots != NULL; if (bots) memcpy(duo_bots, bots, sizeof duo_bots); begin();
}
CrNetState cr_net_state(int *n, const char **why) {
  if (n) *n = searching;
  if (why) *why = http_ == 403 ? "The Arcade’s server isn’t letting Wiis in yet. It needs its small Wii update first." : http_ == 429 ? "The server is busy. Try again in a minute." : net_state() == NET_FAILED ? "This Wii isn’t connected to the Internet." : "Can’t reach the server right now.";
  return st;
}
static void enter(const char *opp, const char *code, bool host) {
  char t[32]; snprintf(opp_id, sizeof opp_id, "%s", opp); snprintf(code_, sizeof code_, "%.10s", code); hosting = host; matched = true; st = CN_FOUND; chan_close(q); q = NULL; snprintf(t, sizeof t, "cr-m-%s", code_); ch = chan_open(t, me_); ch_tracked = false; start_till = secs() + 9; peer_at = secs(); hello_at = 0;
}
static void consider(void) {
  const double now = secs(); searching = nL; if (st == CN_CONNECTING) st = CN_SEARCHING; if (inv_to[0] && now - inv_at > 4.5) inv_to[0] = 0; if (inv_to[0]) return;
  int i = 0; while (i < nL && strcmp(L[i].id, me_)) i++; if (i == nL) return; const int j = i ^ 1; if (j >= nL || strcmp(me_, L[j].id) >= 0) return;
  static const char A[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; rand_bytes(inv_code, 6); for (int k = 0; k < 6; k++) inv_code[k] = A[(u8)inv_code[k] % 31]; inv_code[6] = 0; strcpy(inv_to, L[j].id); inv_at = now;
  send_to(q, "inv", json_pack("{s:s,s:s,s:s}", "to", inv_to, "from", me_, "code", inv_code));
}
static int order(const void *a, const void *b) { const double d = *(const double *)((const char *)a + offsetof(__typeof__(*L), t)) - *(const double *)((const char *)b + offsetof(__typeof__(*L), t)); return d < 0 ? -1 : d > 0 ? 1 : strcmp(a, b); }
static void queue_frame(void) {
  const ChanState s = chan_state(q); if (s == CH_LOST) { http_ = chan_http(q); st = CN_ERROR; chan_close(q); q = NULL; return; }
  if (s != CH_JOINED) return;
  if (!tracked) { tracked = true; t0 = net_clock ? net_now() : t0; chan_send(q, json_pack("{s:s,s:{s:s,s:s,s:i,s:s,s:f}}", "t", "track", "p", "id", me_, "n", mine.name, "tr", mine.tr, "v", VER, "t", floor(t0))); }
  for (json_t *m; q && (m = chan_recv(q)); json_decref(m)) {
    if (!strcmp(str(m, "t"), "state")) { const char *k; json_t *v, *p; nL = 0; json_object_foreach(json_object_get(m, "s"), k, v) if ((p = json_array_get(v, 0)) && !strcmp(str(p, "v"), VER) && !json_is_true(json_object_get(p, "busy")) && nL < 64 && strlen(k) < 44) { strcpy(L[nL].id, k); L[nL++].t = num(p, "t"); } qsort(L, nL, sizeof *L, order); consider(); }
    else if (!strcmp(str(m, "t"), "b")) {
      json_t *d = json_object_get(m, "p"); const char *e = str(m, "e"), *from = str(d, "from"), *code = str(d, "code"); if (strcmp(str(d, "to"), me_) || strlen(from) > 43 || !*code) continue;
      if (!strcmp(e, "inv")) { if (inv_to[0] && strcmp(inv_to, from) && strcmp(me_, from) < 0) continue; send_to(q, "acc", json_pack("{s:s,s:s,s:s}", "to", from, "from", me_, "code", code)); enter(from, code, false); }
      else if (!strcmp(e, "acc") && inv_to[0] && !strcmp(inv_code, code) && !strcmp(inv_to, from)) enter(from, code, true);
    }
  }
  if (q && secs() > consider_at) { consider_at = secs() + 1.5; consider(); }
}

// ---- the two of them
static const char *const KIND[] = {"ranked", "friendly", "duo"};
static void begin_battle(const CrProf *opp, u32 seed) {
  CrStart o; memset(&o, 0, sizeof o); o.mode = hosting ? FM_HOST : FM_GUEST; o.kind = kind_; o.seed = seed; o.me = mine; const int a = mine.tr < opp->tr ? mine.tr : opp->tr, b = mine.tr > opp->tr ? mine.tr : opp->tr; o.arena = cr_arena(kind_ == K_FRIENDLY ? b : a);
  if (kind_ == K_DUO) { o.duo = true; o.mate = *opp; o.opp = duo_bots[0]; o.opp2 = duo_bots[1]; o.opp.bot = o.opp2.bot = true; o.vsbots = hosting; o.slow = .2; o.seat = hosting ? 0 : 1; } else { o.opp = *opp; o.side = hosting ? 0 : 1; }
  if (hosting && kind_ == K_RANKED) { tv = chan_open("cr-tv", me_); tv_tracked = false; tv_t = net_clock ? net_now() : (double)time(NULL) * 1000; json_t *j = json_pack("{s:s,s:f,s:s,s:s,s:s,s:i,s:i,s:i}", "code", code_, "t", floor(tv_t), "v", VER, "a", mine.name, "b", opp->name, "at", mine.tr, "bt", opp->tr, "ar", o.arena); char *s = json_dumps(j, JSON_COMPACT); snprintf(tv_info, sizeof tv_info, "%s", s ? s : ""); free(s); json_decref(j); }
  peer_at = secs(); snap_at = 0; fight_start(&o); st = CN_OFF;
}
static void match_frame(bool intro) {
  const double now = secs(); const ChanState s = chan_state(ch); if (!ch) return;
  if (s == CH_LOST) { if (!fight_on()) begin(); else if (now - peer_at > 9) fight_left(); return; }
  if (s != CH_JOINED) { if (!fight_on() && now > start_till) begin(); return; }
  if (!ch_tracked) { ch_tracked = true; peer_at = now; chan_send(ch, json_pack("{s:s,s:{s:s,s:f}}", "t", "track", "p", "id", me_, "t", net_clock ? floor(net_now()) : (double)time(NULL) * 1000)); }
  static bool there; if (!fight_on() && !hi_sent) there = false;
  for (json_t *m; ch && (m = chan_recv(ch)); json_decref(m)) {
    if (!strcmp(str(m, "t"), "state")) { there = json_object_get(json_object_get(m, "s"), opp_id) != NULL; if (there) peer_at = now; continue; }
    if (strcmp(str(m, "t"), "b")) continue;
    json_t *d = json_object_get(m, "p"); const char *e = str(m, "e");
    if (!strcmp(e, "hello") && hosting) {
      if (fight_on()) { if (start_msg && now < resend_till) send_to(ch, "start", json_incref(start_msg)); continue; }
      CrProf o; if (!prof_read(d, &o)) continue; u32 seed; rand_bytes(&seed, 4); seed &= 0x7fffffff;
      start_msg = json_pack("{s:I,s:o,s:o,s:s}", "seed", (json_int_t)seed, "host", prof_json(&mine), "guest", prof_json(&o), "kind", KIND[kind_]); if (kind_ == K_DUO) json_object_set_new(start_msg, "bots", json_pack("[o,o]", prof_json(&duo_bots[0]), prof_json(&duo_bots[1])));
      resend_till = now + 9; send_to(ch, "start", json_incref(start_msg)); begin_battle(&o, seed); continue;
    }
    if (!strcmp(e, "start") && !hosting && !fight_on()) {
      CrProf o; const char *k = str(d, "kind"); if (!*k || (strcmp(k, "friendly") && strcmp(k, "duo"))) k = "ranked"; if (strcmp(k, KIND[kind_]) || !prof_read(json_object_get(d, "host"), &o)) continue;
      if (kind_ == K_DUO) for (int i = 0; i < 2; i++) { CrProf b; if (prof_read(json_array_get(json_object_get(d, "bots"), i), &b)) duo_bots[i] = b; }
      begin_battle(&o, (u32)(json_int_t)num(d, "seed")); continue;
    }
    if (!fight_on()) continue;
    peer_at = now;
    if (!strcmp(e, "s") && !hosting) fight_snap(d);
    else if (!strcmp(e, "play") && hosting) fight_their_card(cr_card(str(d, "c")), num(d, "x"), num(d, "y"), num(d, "q"));
    else if (!strcmp(e, "nack") && !hosting) fight_nack();
    else if (!strcmp(e, "emo")) fight_bubble(1, emote_ix(str(d, "k")), NULL);
    else if (!strcmp(e, "chat")) fight_bubble(1, -1, str(d, "t"));
    else if (!strcmp(e, "end") && !hosting) { json_t *c = json_object_get(d, "cr"); const int cr[2] = {lim(json_number_value(json_array_get(c, 0)), 0, 3), lim(json_number_value(json_array_get(c, 1)), 0, 3)}; fight_finish(num(d, "w"), cr, false); }
    else if (!strcmp(e, "bye")) fight_left();
  }
  if (!ch) return;
  if (!fight_on()) { if (!hosting && now > hello_at) { hello_at = now + 1.2; hi_sent = true; send_to(ch, "hello", prof_json(&mine)); } if (now > start_till) begin(); return; }
  if (there) peer_at = now; else if (now - peer_at > 9) fight_left();
  for (int i = 0; i < 3; i++) if (end_at[i] && now >= end_at[i]) { end_at[i] = 0; send_to(ch, "end", json_pack("{s:i,s:[i,i]}", "w", end_w, "cr", end_cr[0], end_cr[1])); }
  if (hosting && now - snap_at >= .095) { snap_at = now; send_to(ch, "s", fight_snapshot(intro)); }
}
void cr_net_end(int w, const int *cr) {
  if (!ch || !hosting) return; send_to(ch, "s", fight_snapshot(false)); const double n = secs(); end_w = w; end_cr[0] = cr[0]; end_cr[1] = cr[1]; for (int i = 0; i < 3; i++) end_at[i] = n + i * .4; snap_at = n + 1e6; chan_close(tv); tv = NULL;
}
void cr_net_play(int c, double x, double y, int n, int seat) { send_to(ch, "play", json_pack("{s:s,s:f,s:f,s:i,s:i}", "c", cr_def(c)->id, "x", r2(x), "y", r2(y), "q", n, "seat", seat)); }
void cr_net_nack(int n) { send_to(ch, "nack", json_pack("{s:i}", "q", n)); }
void cr_net_say(int k, const char *t) { if (k >= 0) send_to(ch, "emo", json_pack("{s:s}", "k", crEmotes[k].k)); else send_to(ch, "chat", json_pack("{s:s}", "t", t)); }

// ---- TV Royale
void cr_tv_look(void) { char k[16] = "tvl-"; rand_id(k + 4, 7); chan_close(peek); nlist = -1; look_at = 0; peek = chan_open("cr-tv", k); }
int cr_tv_list(const CrTv **l) { *l = list; return nlist; }
static int by_trophies(const void *a, const void *b) { const CrTv *p = a, *q_ = b; const int x = p->at > p->bt ? p->at : p->bt, y = q_->at > q_->bt ? q_->at : q_->bt; return y - x; }
static void tv_frame(void) {
  if (peek) {
    if (chan_state(peek) == CH_LOST) { nlist = -2; chan_close(peek); peek = NULL; return; }
    if (chan_state(peek) == CH_JOINED && !look_at) look_at = secs() + .9;
    static json_t *last; for (json_t *m; (m = chan_recv(peek)); ) { if (!strcmp(str(m, "t"), "state")) { json_decref(last); last = m; } else json_decref(m); }
    if (look_at && secs() > look_at) {
      nlist = 0; const char *k; json_t *v, *p; const double now = net_clock ? net_now() : (double)time(NULL) * 1000;
      json_object_foreach(json_object_get(last, "s"), k, v) if ((p = json_array_get(v, 0)) && *str(p, "code") && !strcmp(str(p, "v"), VER) && now - num(p, "t") < 360000 && nlist < 40) { CrTv *o = &list[nlist++]; int n = 0; for (const char *c = str(p, "code"); *c && n < 8; c++) if ((*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9')) o->code[n++] = *c; o->code[n] = 0; name_(o->a, sizeof o->a, str(p, "a")); name_(o->b, sizeof o->b, str(p, "b")); o->at = lim(num(p, "at"), 0, 99999); o->bt = lim(num(p, "bt"), 0, 99999); o->ar = lim(num(p, "ar"), 0, CR_ARENAS - 1); o->t = num(p, "t"); }
      qsort(list, nlist, sizeof *list, by_trophies); if (nlist > 12) nlist = 12; json_decref(last); last = NULL; chan_close(peek); peek = NULL;
    }
  }
  if (tv) { if (chan_state(tv) == CH_JOINED && !tv_tracked) { tv_tracked = true; json_t *p = json_loads(tv_info, 0, NULL); if (p) chan_send(tv, json_pack("{s:s,s:o}", "t", "track", "p", p)); } for (json_t *m; (m = chan_recv(tv)); ) json_decref(m); }
  if (spec) {
    bool over = chan_state(spec) == CH_LOST;
    for (json_t *m; spec && (m = chan_recv(spec)); json_decref(m)) { json_t *d = json_object_get(m, "p"); const char *e = str(m, "e"); if (strcmp(str(m, "t"), "b")) continue; if (!strcmp(e, "s")) { spec_on = true; fight_snap(d); } else if (!strcmp(e, "end")) { json_t *c = json_object_get(d, "cr"); const int cr[2] = {lim(json_number_value(json_array_get(c, 0)), 0, 3), lim(json_number_value(json_array_get(c, 1)), 0, 3)}; fight_finish(num(d, "w"), cr, false); } }
    if ((!spec_on && secs() > spec_till) || over) { chan_close(spec); spec = NULL; if (!spec_on && fight_on()) { fight_leave(); cr_after(NULL, NULL, NULL); } }
  }
}
void cr_tv_watch(const CrTv *m) {
  CrStart o; char t[32], k[20] = "spec-"; memset(&o, 0, sizeof o); o.mode = FM_GUEST; o.kind = K_TV; o.watch = true; strcpy(o.me.name, m->a); strcpy(o.opp.name, m->b); o.me.tr = m->at; o.opp.tr = m->bt; o.me.kl = o.opp.kl = 1; o.arena = m->ar;
  rand_id(k + 5, 10); snprintf(t, sizeof t, "cr-m-%s", m->code); chan_close(spec); spec = chan_open(t, k); spec_on = false; spec_till = secs() + 8; fight_start(&o);
}
void cr_net_frame(bool intro) { if (q) queue_frame(); if (ch) match_frame(intro); tv_frame(); }
