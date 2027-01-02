#include <gccore.h>
#include "crclan.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAGIC 0x434c4e31u
Clan clan; bool crClanOn; const s8 clanBadge[CLAN_BADGES] = {EM_SHIELD, EM_DRAGON, EI_LION, EI_EAGLE, EI_WOLF, EI_BOLT, EI_FIRE, EI_ICE, EM_STAR, EM_CROWN, EI_CLOVER, EI_CLAN};
static Chan *c_; static bool tracked; static char me_[24], names[CLAN_MEMS][20]; static int nnames; static double retry, hist_at, req_out; static double hist_from; static u32 heard[64]; static int nheard; static s32 told_tr = -1, told_wp, told_d;

static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static double num(json_t *o, const char *k) { json_t *v = json_object_get(o, k); return json_is_number(v) ? json_number_value(v) : 0; }
static int lim(double v, int lo, int hi) { return !(v >= lo) ? lo : v > hi ? hi : (int)v; }
static const char *me(void) { static char b[20]; snprintf(b, sizeof b, "%.16s", save.name[0] ? save.name : "Player"); return b; }
u32 clan_now(void) { return (u32)(net_now() / 1000); }
static void tidy(char *o, int max, const char *s, int chars) {               // no line breaks or doubled spaces, cut between characters
  int n = 0, k = 0; bool sp = true; for (; *s && n < max - 4; s++) { u8 c = *s; if (c < 32) c = ' '; if (c == ' ' && sp) continue; if ((c & 0xc0) != 0x80 && ++k > chars) break; sp = c == ' '; o[n++] = c; } while (n && o[n - 1] == ' ') n--; o[n] = 0;
}
static bool new_id(const char *s) { u32 h = 2166136261u; for (; *s; s++) h = (h ^ (u8)*s) * 16777619u; for (int i = 0; i < 64; i++) if (heard[i] == h) return false; heard[nheard++ & 63] = h; return true; }
static void keep(void) { file_write("royclan", &clan, sizeof clan); }
void clan_load(void) {
  crClanOn = file_read("royclan", &clan, sizeof clan) == sizeof clan && clan.magic == MAGIC && strlen(clan.tag) == 6 && (u32)clan.badge < CLAN_BADGES && (u32)clan.nseen <= CLAN_MEMS && (u32)clan.nchat <= CLAN_CHAT && (u32)clan.nreqs <= CLAN_REQS && clan.mine.c < CR_CARDS;
  for (int i = 0; crClanOn && i < clan.nreqs; i++) if (clan.reqs[i].c >= CR_CARDS) clan.nreqs = 0; if (!crClanOn) memset(&clan, 0, sizeof clan);
}
static void line(const char *n, const char *t, double at, const char *id) {
  if (clan.nchat == CLAN_CHAT) memmove(clan.chat, clan.chat + 1, --clan.nchat * sizeof *clan.chat); int i = clan.nchat++; while (i > 0 && clan.chat[i - 1].at > at) { clan.chat[i] = clan.chat[i - 1]; i--; }
  snprintf(clan.chat[i].n, 20, "%s", n); snprintf(clan.chat[i].t, 200, "%s", t); snprintf(clan.chat[i].id, 36, "%s", id); clan.chat[i].at = at;
}
static void begin(const char *tag, const char *name, int badge) { memset(&clan, 0, sizeof clan); clan.magic = MAGIC; strcpy(clan.tag, tag); snprintf(clan.name, sizeof clan.name, "%s", name); clan.badge = badge; crClanOn = true;
#ifdef TRACE
  SYS_Report("CODE %s\n", tag);
#endif
}
void clan_make(const char *name, int badge) {
  static const char A[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; char t[8], n[24], b[120]; u8 r[6]; rand_bytes(r, 6); for (int i = 0; i < 6; i++) t[i] = A[r[i] % 31]; t[6] = 0; tidy(n, sizeof n, name, 20); begin(t, n, badge);
  snprintf(b, sizeof b, "You made %s. Share the tag #%s so friends can join!", clan.name, t); line("", b, net_now(), "s0"); keep();
}
void clan_join(const char *tag) { char n[24], b[80]; snprintf(n, sizeof n, "Clan #%.6s", tag); char t[8]; snprintf(t, sizeof t, "%.6s", tag); begin(t, n, 0); snprintf(b, sizeof b, "You joined clan #%s. Say hi!", t); line("", b, net_now(), "s0"); keep(); }
void clan_quit(void) { clan_shut(); memset(&clan, 0, sizeof clan); crClanOn = false; keep(); }
void clan_open(void) { if (c_ || !crClanOn) return; char t[24]; if (!me_[0]) rand_id(me_, 10); snprintf(t, sizeof t, "cr-clan-%s", clan.tag); c_ = chan_open(t, me_); tracked = false; nnames = 0; told_tr = -1; hist_at = req_out = 0; }
void clan_shut(void) { if (!c_) return; chan_close(c_); c_ = NULL; nnames = 0; keep(); }
int clan_state(void) { return !c_ || chan_state(c_) == CH_LOST ? -2 : !tracked ? -1 : nnames; }
bool clan_on(const char *n) { for (int i = 0; i < nnames; i++) if (!strcmp(names[i], n)) return true; return false; }
static bool send_(const char *ev, json_t *p) { if (!c_ || chan_state(c_) != CH_JOINED) { json_decref(p); return false; } chan_send(c_, json_pack("{s:s,s:s,s:o,s:b}", "t", "b", "e", ev, "p", p, "s", 0)); return true; }
static void day_str(char *b, u32 d) { sprintf(b, "%04u-%02u-%02u", (unsigned)(d / 10000), (unsigned)(d / 100 % 100), (unsigned)(d % 100)); }
static u32 day_num(const char *s) { int y, m, d; return sscanf(s, "%d-%d-%d", &y, &m, &d) == 3 ? y * 10000 + m * 100 + d : 0; }
static void track(void) { char w[16]; war_sync(); day_str(w, S.war.id); told_tr = S.tr; told_wp = S.war.pts; told_d = S.don; chan_send(c_, json_pack("{s:s,s:{s:s,s:i,s:i,s:s,s:i,s:f,s:s}}", "t", "track", "p", "n", me(), "tr", S.tr, "wp", S.war.pts, "wid", w, "d", S.don, "t", net_now(), "v", "1.2")); }
static json_t *req_json(void) { return json_pack("{s:s,s:s,s:s,s:i,s:i,s:f}", "id", clan.mine.id, "n", me(), "c", cr_def(clan.mine.c)->id, "need", clan.mine.need, "got", clan.mine.got, "at", clan.mine.at * 1000.0); }
bool clan_asking(void) { return clan.mine.on && clan_now() - clan.mine.at < 8 * 3600; }
bool clan_say(const char *t) {
  char b[200], id[40]; tidy(b, sizeof b, t, 120); if (!b[0]) return false; const double at = net_now(); rand_id(id, 16); if (!send_("msg", json_pack("{s:s,s:s,s:f,s:s}", "n", me(), "t", b, "at", at, "id", id))) return false; new_id(id); line(me(), b, at, id); keep(); return true;
}
void clan_ask(int c) {
  ClanReq *r = &clan.mine; char b[80]; memset(r, 0, sizeof *r); rand_id(r->id, 14); snprintf(r->n, 20, "%s", me()); r->c = c; r->need = cr_def(c)->rar ? 2 : 10; r->at = clan.req_at = clan_now(); r->on = 1; send_("req", req_json()); snprintf(b, sizeof b, "You asked for %s.", cr_def(c)->name); line("", b, net_now(), r->id); keep();
}
int clan_give(int i, int *gold) {
  ClanReq *r = &clan.reqs[i]; CardS *h = &S.card[r->c]; const bool com = cr_def(r->c)->rar == 0; int k = com ? 2 : 1; if (k > h->n) k = h->n; if (k > r->need - r->got) k = r->need - r->got; if (!h->lv || k < 1) return 0; char id[24]; rand_id(id, 16);
  if (!send_("don", json_pack("{s:s,s:s,s:s,s:i,s:s}", "to", r->id, "n", me(), "c", cr_def(r->c)->id, "k", k, "did", id))) return 0;
  new_id(id); h->n -= k; r->got += k; *gold = (com ? 5 : 50) * k; S.gold += *gold; S.don += k; meta_keep(); keep(); return k;
}
int clan_total(void) { const u32 id = war_id(); int t = S.war.id == id ? S.war.pts : 0; for (int i = 0; i < clan.nseen; i++) if (strcmp(clan.seen[i].n, me()) && clan.seen[i].wid == id) t += clan.seen[i].wp; return t; }
static void presence(json_t *s) {
  const char *k; json_t *v, *p; nnames = 0; const u32 now = clan_now();
  json_object_foreach(s, k, v) if ((p = json_array_get(v, 0)) && *str(p, "n") && nnames < CLAN_MEMS) {
    char n[20]; tidy(n, sizeof n, str(p, "n"), 16); if (!n[0]) continue; if (!clan_on(n)) strcpy(names[nnames++], n); int i = 0; while (i < clan.nseen && strcmp(clan.seen[i].n, n)) i++;
    if (i == clan.nseen) { if (i == CLAN_MEMS) { i = 0; for (int j = 1; j < CLAN_MEMS; j++) if (clan.seen[j].at < clan.seen[i].at) i = j; } else clan.nseen++; strcpy(clan.seen[i].n, n); }
    clan.seen[i].tr = lim(num(p, "tr"), 0, 99999); clan.seen[i].wp = lim(num(p, "wp"), 0, 99999); clan.seen[i].d = lim(num(p, "d"), 0, 999999); clan.seen[i].at = now; clan.seen[i].wid = day_num(str(p, "wid"));
  }
}
static void heard_(const char *e, json_t *d) {
  char n[20]; tidy(n, sizeof n, str(d, "n"), 16); const double now = net_now();
  if (!strcmp(e, "msg")) { char t[200]; tidy(t, sizeof t, str(d, "t"), 120); if (!t[0] || !n[0] || !new_id(str(d, "id"))) return; const double at = num(d, "at"); line(n, t, at > 0 && at < now ? at : now, str(d, "id")); snd_gate("emote", 400); }
  else if (!strcmp(e, "hi")) { hist_at = secs() + .3 + (rand() & 255) / 400.; hist_from = num(d, "last"); if (clan_asking()) req_out = secs() + .5; }
  else if (!strcmp(e, "hist")) { json_t *L = json_object_get(d, "lines"), *l; size_t i; json_array_foreach(L, i, l) { if (i >= 25) break; const char *id = str(l, "id"); char t[200], m[20]; bool have = !*id; for (int j = 0; j < clan.nchat && !have; j++) have = !strcmp(clan.chat[j].id, id); if (have || !new_id(id)) continue; tidy(t, sizeof t, str(l, "t"), 120); tidy(m, sizeof m, str(l, "n"), 16); const double at = num(l, "at"); if (t[0] && m[0]) line(m, t, at < now ? at : now, id); } }
  else if (!strcmp(e, "req")) {
    const int c = cr_card(str(d, "c")); if (c < 0 || c >= CR_CARDS || cr_def(c)->rar > 1 || !n[0] || !strcmp(n, me())) return; const u32 t = clan_now(); int k = 0;
    for (int i = 0; i < clan.nreqs; i++) if (strcmp(clan.reqs[i].n, n) && t - clan.reqs[i].at < 8 * 3600) clan.reqs[k++] = clan.reqs[i]; clan.nreqs = k; if (k == CLAN_REQS) memmove(clan.reqs, clan.reqs + 1, --clan.nreqs * sizeof *clan.reqs);
    ClanReq *r = &clan.reqs[clan.nreqs++]; memset(r, 0, sizeof *r); snprintf(r->id, sizeof r->id, "%.20s", str(d, "id")); strcpy(r->n, n); r->c = c; r->need = cr_def(c)->rar ? 2 : 10; r->got = lim(num(d, "got"), 0, r->need); const double at = num(d, "at") / 1000; r->at = at > 0 && at < t ? (u32)at : t; r->on = 1;
  } else if (!strcmp(e, "don")) {
    const int k = lim(num(d, "k"), 1, 2); const char *to = str(d, "to"); if (!new_id(str(d, "did"))) return;
    if (clan.mine.on && !strcmp(to, clan.mine.id) && clan.mine.got < clan.mine.need) {
      const int t = k < clan.mine.need - clan.mine.got ? k : clan.mine.need - clan.mine.got; CardS *h = &S.card[clan.mine.c]; clan.mine.got += t; if (!h->lv) { h->lv = 1; h->n = t - 1; h->seen = 0; } else h->n += t; char b[120]; snprintf(b, sizeof b, "%s gave you %d %s", n, t, cr_def(clan.mine.c)->name); line("", b, now, "d"); meta_keep(); snd("card");
    }
    for (int i = 0; i < clan.nreqs; i++) if (!strcmp(clan.reqs[i].id, to)) clan.reqs[i].got = lim(clan.reqs[i].got + k, 0, clan.reqs[i].need);
  }
}
void clan_frame(void) {
  if (!crClanOn) return; if (!c_) { if (secs() > retry) { retry = secs() + 8; clan_open(); } return; }
  if (chan_state(c_) == CH_LOST) { chan_close(c_); c_ = NULL; retry = secs() + 8; nnames = 0; return; } if (chan_state(c_) != CH_JOINED) return;
  if (!tracked) { tracked = true; track(); double last = 0; for (int i = 0; i < clan.nchat; i++) if (clan.chat[i].n[0]) last = clan.chat[i].at; send_("hi", json_pack("{s:s,s:f}", "n", me(), "last", last)); if (clan_asking()) send_("req", req_json()); }
  else if (told_tr != S.tr || told_wp != S.war.pts || told_d != S.don) track();
  for (json_t *m; (m = chan_recv(c_)); json_decref(m)) { if (!strcmp(str(m, "t"), "state")) presence(json_object_get(m, "s")); else if (!strcmp(str(m, "t"), "b")) heard_(str(m, "e"), json_object_get(m, "p")); }
  if (hist_at && secs() > hist_at) { hist_at = 0; json_t *L = json_array(); int from = clan.nchat; for (int n = 0; from > 0 && n < 25; from--) n += clan.chat[from - 1].n[0] && clan.chat[from - 1].at > hist_from; for (int i = from; i < clan.nchat; i++) if (clan.chat[i].n[0] && clan.chat[i].at > hist_from) json_array_append_new(L, json_pack("{s:s,s:s,s:f,s:s}", "n", clan.chat[i].n, "t", clan.chat[i].t, "at", clan.chat[i].at, "id", clan.chat[i].id)); if (json_array_size(L)) send_("hist", json_pack("{s:o}", "lines", L)); else json_decref(L); }
  if (req_out && secs() > req_out) { req_out = 0; if (clan_asking()) send_("req", req_json()); }
}
