// UNO!: the website's game with its own cards, against bots or online. The rules are in unogame.c. Online, one player's
// machine runs the game and sends everybody the whole table after every move ('uno-CODE', as the website does it), and the
// others send it what they want to do; either side can be a Wii.
#include "assets.h"
#include "audio.h"
#include "input.h"
#include "net.h"
#include "pack.h"
#include "rules.h"
#include "save.h"
#include "ui.h"
#include "unogame.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GOLD 0xf3b900ffu
#define SOFT 0xffffffb0u
static const Col HEX[] = {0xe6352bff, 0xf3b900ff, 0x38a948ff, 0x1f74e0ff, 0xf0761eff, 0xe0348fff, 0x7b40efff, 0x15b2a4ff};
static const char CODES[] = "rygboput", *const CNAME[] = {"Red", "Yellow", "Green", "Blue", "Orange", "Pink", "Purple", "Teal"};
static int cidx(char c) { const char *p = c ? strchr(CODES, c) : NULL; return p ? p - CODES : -1; }
static Col chex(char c) { int i = cidx(c); return i < 0 ? 0x888888ff : HEX[i]; }

enum { MENU, SOLO, ONLINE, LOBBY, RULES, TABLE };
enum { OV_NONE, OV_COLOUR, OV_SWAP, OV_CHAL, OV_END, OV_MENU };
enum { ACT_PLAY, ACT_DRAW, ACT_UNO, ACT_CATCH, ACT_CHALLENGE, ACT_DECLINE, ACT_SWAP };
typedef struct { char from[28], card[28]; u8 t; char color; s8 target; } Act;
static Uno U;
static int scr, ov;
static struct {
  bool on, online, host, tracked, seen, dark;     // on: there's a table. seen: the room has had other people in it
  char id[12], name[24], code[8], host_id[28];
  Chan *ch;
  int mode, bots, n;                              // what's picked for the next game; the lobby's players
  struct { char id[28], name[24]; bool bot; } p[UNO_MAX];
  u32 joined, host_gone, gone[UNO_MAX], bot_at, catch_end, catch_bot, recorded;
  int catching;                                   // who forgot to say UNO, or -1
  bool armed, sort;
  char pick[28];                                  // the wild waiting for a colour
  Act q[16]; int nq;
  bool busy; Act now; u32 busy_to;                // what's moving on the table right now
} A;
static char msg[3][96]; static u32 msg_at[3];
static void toast(const char *s) { strcpy(msg[0], msg[1]); msg_at[0] = msg_at[1]; strcpy(msg[1], msg[2]); msg_at[1] = msg_at[2]; snprintf(msg[2], 96, "%s", s); msg_at[2] = now_ms(); }
static u32 big_at; static bool big_flip;
static void big(bool flip) { big_at = now_ms(); big_flip = flip; }
static int rnd(int n) { u32 v; rand_bytes(&v, 4); return v % (u32)n; }
static int me(void) { for (int i = 0; i < U.np; i++) if (!strcmp(U.p[i].id, A.id)) return i; return -1; }
static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static int num(json_t *o, const char *k, int none) { json_t *j = json_object_get(o, k); return json_is_number(j) ? (int)json_number_value(j) : none; }
static void copy_name(char *to, const char *s) { char *r = ui_readable(s); snprintf(to, 24, "%s", r && *r ? r : "Player"); free(r); }

// ---------- cards ----------
static Tex art[K_N][11][2], back[2], logo, flipword, marks;
static void art_load(void) {
  char n[16];
  memset(art, 0, sizeof art);
  for (int i = 0; i < 10; i++) { sprintf(n, "n%d", i); pack_tex(&art[K_NUM][i][0], n); sprintf(n, "d%d", i); pack_tex(&art[K_DRAW][i][0], n); }
  for (int i = 0; i < 11; i++) { sprintf(n, "w%d", i); pack_tex(&art[K_WILDDRAW][i][0], n); sprintf(n, "w%dr", i); pack_tex(&art[K_WILDDRAW][i][1], n); }
  pack_tex(&art[K_SKIP][0][0], "skip"); pack_tex(&art[K_REV][0][0], "rev"); pack_tex(&art[K_SKIPALL][0][0], "skipall"); pack_tex(&art[K_DISCARDALL][0][0], "discardall"); pack_tex(&art[K_FLIP][0][0], "flip");
  pack_tex(&art[K_WILD][0][0], "wild"); pack_tex(&art[K_WILD][0][1], "wildd"); pack_tex(&art[K_WILDCOLOR][0][0], "color"); pack_tex(&art[K_WILDCOLOR][0][1], "colord");
  pack_tex(&back[0], "back"); pack_tex(&back[1], "backd"); pack_tex(&logo, "logo"); pack_tex(&flipword, "bigflip"); pack_tex(&marks, "marks");
}
static void corners(float p[4][2], float cx, float cy, float w, float a) {
  float c = cosf(a) * w / 2, s = sinf(a) * w / 2;
  for (int i = 0; i < 4; i++) { float x = i == 1 || i == 2 ? 1 : -1, y = i > 1 ? 1.5f : -1.5f; p[i][0] = cx + x * c - y * s; p[i][1] = cy + x * s + y * c; }
}
static Col dull(Col c, float d) {                  // as the website's brightness and saturate filters, d of the way
  float r = c >> 24, g = c >> 16 & 255, b = c >> 8 & 255, l = .2126f * r + .7152f * g + .0722f * b, s = 1 - .4f * d, k = 1 - .4f * d;
  return (u32)((l + (r - l) * s) * k) << 24 | (u32)((l + (g - l) * s) * k) << 16 | (u32)((l + (b - l) * s) * k) << 8 | (c & 255);
}
static void shade(float cx, float cy, float w, float a) { float p[4][2]; corners(p, cx + 1, cy + 3, w * 1.03f, a); tex_duo(&art[K_NUM][0][0], p, 0x00000060, 0x000000ff); }
static void card_draw(const UFace *f, int side, float cx, float cy, float w, float a, float dim) {
  float p[4][2];
  shade(cx, cy, w, a);
  corners(p, cx, cy, w, a);
  Tex *t = &art[f->k][f->k == K_NUM || f->k == K_DRAW || f->k == K_WILDDRAW ? f->n % 11 : 0][f->k == K_WILDDRAW ? f->rev : uno_wild(f) ? side : 0];
  if (uno_wild(f)) tex_part(t->w ? t : &art[K_WILD][0][0], p, 0, 0, 1, 1, dull(0xffffffff, dim));
  else tex_duo(t->w ? t : &art[K_NUM][0][0], p, dull(chex(f->c), dim), dull(0xffffffff, dim));
}
static void back_draw(int side, float cx, float cy, float w, float a, float al) { float p[4][2]; shade(cx, cy, w, a); corners(p, cx, cy, w, a); tex_part(&back[side], p, 0, 0, 1, 1, alpha(0xffffffff, al)); }
static const char *card_name(const UFace *f) {
  static const char *const kn[K_N] = {"", "Skip", "Reverse", "", "Skip Everyone", "Discard All", "Wild", "", "Wild Colour Roulette", "Flip"};
  static char b[40];
  const char *c = cidx(f->c) < 0 ? "" : CNAME[cidx(f->c)];
  if (f->k == K_NUM) sprintf(b, "%s %d", c, f->n); else if (f->k == K_DRAW) sprintf(b, "%s +%d", c, f->n);
  else if (f->k == K_WILDDRAW) sprintf(b, "Wild %s+%d", f->rev ? "Reverse " : "", f->n); else sprintf(b, "%s%s%s", uno_wild(f) ? "" : c, uno_wild(f) ? "" : " ", kn[f->k]);
  return b;
}

// ---------- what's drawn around them ----------
static void soft(float x, float y, float w, float h, float r, Col c) { rrect(x, y, w, h, r, c, c); }
static void panel(float x, float y, float w, float h) { rrect(x - 1, y - 1, w + 2, h + 2, 21, 0xffffff30, 0xffffff1a); rrect(x, y, w, h, 20, 0x2a0c0cf8, 0x1a0606f8); }
enum { Y_BTN, B_BTN, R_BTN, G_BTN };
static bool btn(float x, float y, float w, float h, const char *s, int st, bool on) {
  static const Col c[4][3] = {{0xf3b900ff, 0xd99400ff, 0xa06c00ff}, {0x4a93ffff, 0x1f74e0ff, 0x124fa3ff}, {0xff5a4dff, 0xe6352bff, 0x9c160fff}, {0x3d1f1fff, 0x381a1aff, 0x100303ff}};
  float g = 0, a = on ? 1 : .45f;
  bool hit = on && ui_hot(x, y, w, h, &g, NULL);
  soft(x, y + 4, w, h, 12, alpha(c[st][2], a));
  rrect(x, y + g * 2, w, h, 12, lerpc(alpha(c[st][0], a), 0xffffffff, g * .35f), lerpc(alpha(c[st][1], a), 0xffffffff, g * .22f));
  text_fit(FM, h > 36 ? 18 : 16, x + w / 2, y + h / 2 + g * 2, w - 16, AC, alpha(st ? 0xffffffff : 0x2a1800ff, a), s);
  if (hit) sfx(S_CLICK);
  return hit;
}
static void face_av(float x, float y, float r, const char *name, int kind, bool glow) {        // kind: 0 me, 1 a person, 2 a bot
  static const Col c[3][2] = {{0x6cc0ffff, 0x2f6fe0ff}, {0xff8a5cff, 0xd9452aff}, {0x9aa0adff, 0x5b616eff}};
  if (glow) { float k = .5f + .5f * sinf(gFrame * .1f); circle(x, y, r + 11, alpha(0xffd34dff, .22f + .14f * k)); circle(x, y, r + 7, alpha(0xffd34dff, .35f)); circle(x, y, r + 3, 0xffffffff); }
  else circle(x, y + 2, r + 2, 0x00000050);
  circle(x, y, r + 1.5f, lerpc(c[kind][0], 0xffffffff, .45f)); circle(x, y, r, lerpc(c[kind][0], c[kind][1], .5f));
  char b[2] = {name[0] >= 'a' && name[0] <= 'z' ? name[0] - 32 : name[0], 0};
  if ((u8)b[0] > 126 || b[0] < 33) b[0] = '?';
  text(FM, r, x, y, AC, 0xffffffff, b);
}
static void tag(float x, float y, Col bg, Col fg, float px, const char *s) { float w = text_w(FM, px, s) + 14; soft(x - w / 2, y - px * .72f, w, px * 1.44f, px * .7f, bg); text(FM, px, x, y, AC, fg, s); }
static void mark(int k, float x, float y, float s) { float p[4][2] = {{x - s / 2, y - s / 2}, {x + s / 2, y - s / 2}, {x + s / 2, y + s / 2}, {x - s / 2, y + s / 2}}; tex_part(&marks, p, k / 4.0f, 0, (k + 1) / 4.0f, 1, 0xffffffff); }
static void table_bg(void) {
  static const Col c[2][4] = {{0x7a1410ff, 0x55100dff, 0x380a09ff, 0x1d0505ff}, {0x241a52ff, 0x1a1340ff, 0x120d2eff, 0x070512ff}};
  static const float at[4] = {0, .32f, .62f, 1};
  static float dark;
  dark += ((A.on && U.side ? 1 : 0) - dark) * .07f;
  float cx = gW / 2, cy = 202, rx = gW * 1.3f * .72f, ry = GH * 1.1f * .72f, turn = gFrame / 5400.0f * 6.2831853f;
  Col k[4];
  for (int i = 0; i < 4; i++) k[i] = lerpc(c[0][i], c[1][i], dark);
  for (int s = 0; s < 32; s++) {
    float a = s * .19635f, b = a + .19635f, ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
    for (int i = 0; i < 3; i++) {
      float p = at[i], q = at[i + 1];
      const float t1[3][2] = {{cx + ca * rx * p, cy + sa * ry * p}, {cx + ca * rx * q, cy + sa * ry * q}, {cx + cb * rx * q, cy + sb * ry * q}}, t2[3][2] = {{t1[0][0], t1[0][1]}, {t1[2][0], t1[2][1]}, {cx + cb * rx * p, cy + sb * ry * p}};
      const Col c1[3] = {k[i], k[i + 1], k[i + 1]}, c2[3] = {k[i], k[i + 1], k[i]};
      tri3(t1, c1);
      if (i) tri3(t2, c2);
    }
  }
  for (int s = 0; s < 30; s++) { float a = turn + s * .20944f, b = a + .10472f; tri(cx, cy, cx + cosf(a) * 620, cy + sinf(a) * 620, cx + cosf(b) * 620, cy + sinf(b) * 620, 0xffffff06); }
}
static void arrows(float cx, float cy) {             // which way round it's going
  static float a, show = 1;
  show += (U.dir - show) * .12f;
  a += .0075f * U.dir;
  for (int h = 0; h < 2; h++) for (int i = 0; i < 14; i++) {
    float d = U.dir, t0 = a + h * 3.14159f + d * i * .1f, t1 = t0 + d * .1f, r = 128, w = i < 13 ? 7 : 0;
    Col c = alpha(0xffffffff, .30f * fabsf(show) * (.35f + i * .05f));
    if (i == 12) { tri(cx + cosf(t0) * (r - 19), cy + sinf(t0) * (r - 19), cx + cosf(t0) * (r + 19), cy + sinf(t0) * (r + 19), cx + cosf(t0 + d * .24f) * r, cy + sinf(t0 + d * .24f) * r, c); break; }
    tri(cx + cosf(t0) * (r - w), cy + sinf(t0) * (r - w), cx + cosf(t0) * (r + w), cy + sinf(t0) * (r + w), cx + cosf(t1) * (r + w), cy + sinf(t1) * (r + w), c);
    tri(cx + cosf(t0) * (r - w), cy + sinf(t0) * (r - w), cx + cosf(t1) * (r + w), cy + sinf(t1) * (r + w), cx + cosf(t1) * (r - w), cy + sinf(t1) * (r - w), c);
  }
}

// ---------- cards on the move ----------
static struct { bool on, back; int side; UFace f; float x0, y0, x1, y1, a; u32 t0; int ms; } fly[10];
static float seat_xy[UNO_MAX][2], piles[2][2], hand_y = 330;
static char hide[28], hide_top[28];                  // a card that's in the air isn't in the hand or on the pile
static void throw(bool b, const UFace *f, float x0, float y0, float x1, float y1, int wait, int ms) {
  for (int i = 0; i < 10; i++) if (!fly[i].on) { fly[i].on = true; fly[i].back = b; fly[i].side = U.side; if (f) fly[i].f = *f; fly[i].x0 = x0; fly[i].y0 = y0; fly[i].x1 = x1; fly[i].y1 = y1; fly[i].a = (rnd(24) - 12) * .01745f; fly[i].t0 = now_ms() + wait; fly[i].ms = ms; return; }
}
static void fly_card(int pi, const UFace *f) { throw(false, f, seat_xy[pi][0], seat_xy[pi][1], piles[1][0], piles[1][1], 0, 300); sfx(S_MOVE); }
static void fly_draw(int pi, int n) { for (int i = 0; i < n && i < 3; i++) throw(true, NULL, piles[0][0], piles[0][1], seat_xy[pi][0], seat_xy[pi][1], i * 90, 300); sfx(S_TICK); }

// ---------- the table over the network ----------
static const char *const KIND[K_N] = {"num", "skip", "rev", "draw", "skipall", "discardall", "wild", "wilddraw", "wildcolor", "flip"};
static const char *const EVS[] = {"", "play", "flip", "mercy", "swap", "zero", "chalWin", "chalLose"};
static json_t *face_out(const UFace *f) {
  char c[2] = {f->c, 0};
  json_t *o = json_pack("{s:s,s:s}", "c", c, "k", KIND[f->k]);
  if (f->k == K_NUM || f->k == K_DRAW || f->k == K_WILDDRAW) json_object_set_new(o, "n", json_integer(f->n));
  if (f->rev) json_object_set_new(o, "rev", json_true());
  return o;
}
static json_t *card_out(int c) { return json_pack("{s:s,s:o,s:o}", "id", U.card[c].id, "l", face_out(&U.card[c].f[0]), "d", face_out(&U.card[c].f[1])); }
static void say(const char *ev, json_t *p) { if (A.ch && chan_state(A.ch) == CH_JOINED) chan_send(A.ch, json_pack("{s:s,s:s,s:o}", "t", "b", "e", ev, "p", p)); else json_decref(p); }
static void send_state(const char *ev) {
  static const char *const ph[] = {"play", "round", "game"};
  char col[2] = {U.color, 0}, was[2] = {U.before, 0}, prev[2] = {U.chal.prev, 0};
  json_t *pl = json_array(), *dis = json_array(), *last = json_pack("{s:s}", "ev", EVS[U.ev.ev]);
  for (int i = 0; i < U.np; i++) {
    UPlayer *p = &U.p[i];
    json_t *h = json_array(), *o = json_pack("{s:s,s:s,s:b,s:i,s:b,s:b}", "id", p->id, "name", p->name, "bot", p->bot, "score", p->score, "alive", p->alive, "saidUno", p->said);
    for (int k = 0; k < p->n; k++) json_array_append_new(h, card_out(p->hand[k]));
    json_object_set_new(o, "hand", h);
    if (p->out) json_object_set_new(o, "out", json_true());
    json_array_append_new(pl, o);
  }
  for (int i = U.ndisc > 5 ? U.ndisc - 5 : 0; i < U.ndisc; i++) json_array_append_new(dis, card_out(U.disc[i]));
  if (U.ev.ev == EV_PLAY) { json_object_set_new(last, "pi", json_integer(U.ev.a)); json_object_set_new(last, "cardId", json_string(U.card[U.ev.b].id)); json_object_set_new(last, "color", json_string(col)); }
  if (U.ev.ev == EV_MERCY) json_object_set_new(last, "pi", json_integer(U.ev.a));
  if (U.ev.ev == EV_FLIP) json_object_set_new(last, "side", json_string(U.side ? "d" : "l"));
  if (U.ev.ev >= EV_SWAP) json_object_set_new(last, "by", json_integer(U.ev.a));
  if (U.ev.ev == EV_SWAP) json_object_set_new(last, "target", json_integer(U.ev.b));
  if (U.ev.ev == EV_CHALWIN) json_object_set_new(last, "loser", json_integer(U.ev.b));
  json_t *o = json_pack("{s:s,s:s,s:i,s:i,s:s,s:s,s:i,s:i,s:i,s:s,s:o,s:o,s:i,s:o,s:o,s:o,s:o,s:o,s:o,s:i}", "mode", uno_modes[U.mode].id, "side", U.side ? "d" : "l", "dir", U.dir, "turn", U.turn, "phase", ph[U.phase], "color", col,
    "pend", U.pend, "pendLast", U.last, "target", U.target, "winMode", U.mode == U_NOMERCY ? "last" : "points", "roundWinner", U.winner < 0 ? json_null() : json_integer(U.winner), "gameWinner", U.champion < 0 ? json_null() : json_integer(U.champion),
    "seq", U.seq, "last", U.ev.ev ? last : json_null(), "needSwap", U.swap < 0 ? json_false() : json_pack("{s:i}", "by", U.swap),
    "needChallenge", U.chal.victim < 0 ? json_false() : json_pack("{s:i,s:i,s:i,s:s}", "by", U.chal.by, "victim", U.chal.victim, "amount", U.chal.amount, "prevColor", prev),
    "lastColorBefore", *was ? json_string(was) : json_null(), "players", pl, "discard", dis, "drawCount", U.ndraw);
  if (!U.ev.ev) json_decref(last);
  char *s = json_dumps(o, JSON_COMPACT);
  json_decref(o);
  if (s) say(ev, json_pack("{s:s}", "state", s));
  free(s);
}
static void face_in(json_t *o, UFace *f) {
  const char *k = str(o, "k");
  memset(f, 0, sizeof *f);
  f->c = *str(o, "c") ? *str(o, "c") : 'w';
  for (int i = 0; i < K_N; i++) if (!strcmp(k, KIND[i])) f->k = i;
  f->n = num(o, "n", 0);
  f->rev = json_is_true(json_object_get(o, "rev"));
}
static int card_in(Uno *u, int *n, json_t *o) {
  if (*n >= UNO_CARDS) return UNO_CARDS - 1;
  UCard *c = &u->card[*n];
  snprintf(c->id, sizeof c->id, "%s", str(o, "id"));
  face_in(json_object_get(o, "l"), &c->f[0]); face_in(json_object_get(o, "d"), &c->f[1]);
  return (*n)++;
}
static bool read_state(Uno *u, const char *s) {
  json_t *o = json_loads(s, 0, NULL), *e, *c;
  size_t i, k;
  int nc = 0;
  memset(u, 0, sizeof *u);
  for (int m = 0; m < 3; m++) if (!strcmp(str(o, "mode"), uno_modes[m].id)) u->mode = m;
  u->side = *str(o, "side") == 'd'; u->dir = num(o, "dir", 1) < 0 ? -1 : 1; u->turn = num(o, "turn", 0); u->color = *str(o, "color");
  u->phase = !strcmp(str(o, "phase"), "round") ? U_ROUND : !strcmp(str(o, "phase"), "game") ? U_GAME : U_PLAY;
  u->pend = num(o, "pend", 0); u->last = num(o, "pendLast", 0); u->target = num(o, "target", 500); u->winner = num(o, "roundWinner", -1); u->champion = num(o, "gameWinner", -1); u->seq = num(o, "seq", 0);
  u->swap = num(json_object_get(o, "needSwap"), "by", -1);
  c = json_object_get(o, "needChallenge");
  u->chal.victim = num(c, "victim", -1); u->chal.by = num(c, "by", 0); u->chal.amount = num(c, "amount", 4);
  json_array_foreach(json_object_get(o, "discard"), i, c) if (u->ndisc < 8) u->disc[u->ndisc++] = card_in(u, &nc, c);
  json_array_foreach(json_object_get(o, "players"), i, e) if (u->np < UNO_MAX) {
    UPlayer *p = &u->p[u->np++];
    snprintf(p->id, sizeof p->id, "%s", str(e, "id")); copy_name(p->name, str(e, "name"));
    p->bot = json_is_true(json_object_get(e, "bot")); p->alive = json_is_true(json_object_get(e, "alive")); p->out = json_is_true(json_object_get(e, "out")); p->said = json_is_true(json_object_get(e, "saidUno")); p->score = num(e, "score", 0);
    json_array_foreach(json_object_get(e, "hand"), k, c) if (nc < UNO_CARDS) p->hand[p->n++] = card_in(u, &nc, c);
  }
  u->ndraw = num(o, "drawCount", 0);
  c = json_object_get(o, "last");
  for (int x = 1; x < 8; x++) if (!strcmp(str(c, "ev"), EVS[x])) u->ev.ev = x;
  u->ev.a = num(c, "pi", num(c, "by", 0)); u->ev.b = num(c, "target", num(c, "loser", 0));
#define IN(v) ((v) >= 0 && (v) < u->np)
  bool ok = o && u->np > 1 && u->ndisc && IN(u->turn) && IN(u->ev.a) && IN(u->ev.b) && IN(u->chal.by) && (u->swap < 0 || IN(u->swap)) && (u->chal.victim < 0 || IN(u->chal.victim)) && (u->winner < 0 || IN(u->winner)) && (u->champion < 0 || IN(u->champion))
    && (u->phase != U_ROUND || u->winner >= 0) && (u->phase != U_GAME || u->champion >= 0);
  json_decref(o);
  return ok;
}

// ---------- what just happened ----------
static struct { bool on; char top[28]; int n[UNO_MAX], np, turn, side; } was;
static char moves[130];
static void look_at_change(bool guest) {
  const char *top = U.card[U.disc[U.ndisc - 1]].id;
  int mine = me();
  char b[130] = "";
  if (was.on && was.np == U.np) {
    bool played = strcmp(top, was.top) != 0;
    int up = 0, down = 0, sum = 0;
    for (int i = 0; i < U.np; i++) { int d = U.p[i].n - was.n[i] + (played && i == was.turn); sum += d; up += d > 0; down += d < 0; }     // the card played is not a card passed on
    if (played) {
      const UFace *f = uno_top(&U);
      snprintf(b, sizeof b, "%s played %s", U.p[was.turn].name, card_name(f));
      if (was.turn == mine) save.uno.played++;
      if (guest && was.side == U.side) { fly_card(was.turn, f); strcpy(hide_top, top); }
    }
    if (up && down && !sum) snprintf(b + strlen(b), sizeof b - strlen(b), "%sHands were swapped", *b ? " · " : "");
    else for (int i = 0; i < U.np; i++) if (U.p[i].n > was.n[i]) {
      snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s drew %d", *b ? " · " : "", U.p[i].name, U.p[i].n - was.n[i]);
      if (guest) fly_draw(i, U.p[i].n - was.n[i]);
    }
    if (*b) strcpy(moves, b);
  }
  was.on = true; strcpy(was.top, top); was.np = U.np; was.turn = U.turn; was.side = U.side;
  for (int i = 0; i < U.np; i++) was.n[i] = U.p[i].n;
}
static void flourish(void) {
  char b[96];
  const char *a = U.p[U.ev.a].name;
  switch (U.ev.ev) {
    case EV_FLIP: big(true); sfx(S_CROWN); return;
    case EV_MERCY: snprintf(b, sizeof b, "%s hit the mercy limit: OUT!", a); break;
    case EV_SWAP: snprintf(b, sizeof b, "%s swapped hands with %s", a, U.p[U.ev.b].name); break;
    case EV_ZERO: strcpy(b, "Zero! Everyone passes their hand"); break;
    case EV_CHALWIN: strcpy(b, "Challenge won: bluff caught!"); break;
    case EV_CHALLOSE: strcpy(b, "Challenge failed: +6!"); break;
    default: return;
  }
  toast(b);
}
static u32 end_at;
static void ended(void) {
  int m = me();
  A.catching = -1; ov = OV_END; end_at = now_ms();
  if (U.winner == m && m >= 0 && U.winner >= 0) save.uno.rounds++;
  if (U.phase == U_GAME) { save.uno.games++; if (U.champion == m) save.uno.wins++; }
  sfx(U.phase == U_GAME ? U.champion == m ? S_WIN : S_LOSE : U.winner == m ? S_CLEAR : S_DROP);
  save_write();
}
static void changed(void) {                          // after every move, on the machine that runs the game
  U.seq++;
  if (A.online) send_state("state");
  int ev = U.ev.ev;
  look_at_change(false);
  if (ev != EV_PLAY) flourish();
  U.ev.ev = ev == EV_PLAY ? EV_PLAY : EV_NONE;       // said once
  A.bot_at = now_ms() + 650 + rnd(500);
  if (U.phase != U_PLAY) { ended(); return; }
  int m = me();
  if (U.turn == m && U.swap < 0 && U.chal.victim < 0 && !U.p[m].bot) sfx(S_TURN);
}

// ---------- the machine that runs the game ----------
static void queue(const Act *a) { if (A.nq < 16) A.q[A.nq++] = *a; }
static void act(int t, const char *card, char color, int target) {
  Act a = {.t = t, .color = color, .target = target};
  strcpy(a.from, A.id);
  if (card) snprintf(a.card, sizeof a.card, "%s", card);
  if (!A.online || A.host) { queue(&a); return; }
  static const char *const n[] = {"play", "draw", "uno", "catch", "challenge", "decline", "swap"};
  json_t *o = json_pack("{s:s}", "t", n[t]);
  if (t == ACT_PLAY) {
    int m = me(), at = 0;
    for (int i = 0; m >= 0 && i < U.p[m].n; i++) if (!strcmp(U.card[U.p[m].hand[i]].id, a.card)) at = i;
    json_object_set_new(o, "idx", json_integer(at)); json_object_set_new(o, "cardId", json_string(a.card));
  }
  if (color) { char c[2] = {color, 0}; json_object_set_new(o, "color", json_string(c)); }
  if (t == ACT_CATCH || t == ACT_SWAP) json_object_set_new(o, "target", json_integer(target));
  say("act", json_pack("{s:s,s:o}", "from", A.id, "action", o));
}
static int find(const char *id) { for (int i = 0; i < U.np; i++) if (!strcmp(U.p[i].id, id)) return i; return -1; }
static int in_hand(int pi, const char *id) { for (int i = 0; i < U.p[pi].n; i++) if (!strcmp(U.card[U.p[pi].hand[i]].id, id)) return i; return -1; }
static void open_catch(int pi) {
  A.catching = pi; A.catch_end = now_ms() + 2600; A.catch_bot = 0;
  for (int i = 0; i < U.np; i++) if (i != pi && U.p[i].bot && U.p[i].alive && rnd(100) < 85) A.catch_bot = now_ms() + 900 + rnd(700);
}
static void caught(int by, int who) {
  int n = uno_modes[U.mode].mercy ? 4 : 2;
  char b[96];
  A.catching = -1;
  uno_give(&U, who, n);
  fly_draw(who, n);
  snprintf(b, sizeof b, "%s caught %s! +%d", U.p[by].name, U.p[who].name, n);
  toast(b);
}
static void begin(const Act *a) {
  int pi = find(a->from);
  if (pi < 0) return;
  UPlayer *p = &U.p[pi];
  switch (a->t) {
    case ACT_UNO: if (p->n == 1) p->said = true; changed(); return;
    case ACT_CATCH: { int t = a->target; if (t >= 0 && t < U.np && A.catching == t && !U.p[t].said && U.p[t].n == 1) caught(pi, t); changed(); return; }
    case ACT_CHALLENGE: case ACT_DECLINE: if (U.chal.victim == pi) { uno_answer(&U, a->t == ACT_CHALLENGE); changed(); } return;
    case ACT_SWAP: if (U.swap == pi && a->target >= 0 && a->target < U.np && a->target != pi && U.p[a->target].alive) { uno_swap(&U, a->target); changed(); } return;
  }
  if (U.turn != pi || U.phase != U_PLAY || U.swap >= 0 || U.chal.victim >= 0) return;
  if (a->t == ACT_PLAY) {
    int at = in_hand(pi, a->card);
    if (at < 0 || !uno_can(&U, p->hand[at])) return;
    fly_card(pi, uno_face(&U, p->hand[at]));
    strcpy(hide, a->card);
  } else fly_draw(pi, U.pend ? U.pend : 1);
  A.busy = true; A.now = *a; A.busy_to = now_ms() + 300;
}
static void finish(void) {
  int pi = find(A.now.from);
  A.busy = false; hide[0] = 0;
  if (pi < 0) return;
  if (A.now.t == ACT_DRAW) { uno_pull(&U, pi); changed(); return; }
  int at = in_hand(pi, A.now.card);
  if (at < 0) return;
  char c = A.now.color;
  if (!c || !strchr(uno_colors(&U), c)) c = 0;
  bool one = U.p[pi].n == 2, said = U.p[pi].bot || (!strcmp(U.p[pi].id, A.id) && A.armed);
  uno_play(&U, pi, at, c);
  if (!strcmp(A.now.from, A.id)) A.armed = false;
  if (one && U.p[pi].alive && U.p[pi].n == 1) { U.p[pi].said = said; if (!said) open_catch(pi); }
  changed();
}
static void host_frame(void) {
  u32 t = now_ms();
  if (A.busy) { if ((s32)(t - A.busy_to) >= 0) finish(); return; }
  if (A.catching >= 0 && A.catch_bot && (s32)(t - A.catch_bot) >= 0) {
    int by = -1;
    for (int i = 0; i < U.np; i++) if (i != A.catching && U.p[i].bot && U.p[i].alive) by = i;
    A.catch_bot = 0;
    if (by >= 0 && !U.p[A.catching].said && U.p[A.catching].n == 1) { caught(by, A.catching); changed(); return; }
  }
  if (A.catching >= 0 && (s32)(t - A.catch_end) >= 0) A.catching = -1;
  if (A.nq) { Act a = A.q[0]; memmove(A.q, A.q + 1, --A.nq * sizeof a); if (U.phase == U_PLAY) begin(&a); return; }
  if (U.phase != U_PLAY || (s32)(t - A.bot_at) < 0) return;
  Act a = {0};
  if (U.swap >= 0) { if (U.p[U.swap].bot) { uno_swap(&U, uno_bot_swap(&U, U.swap)); changed(); } return; }
  if (U.chal.victim >= 0) { if (U.p[U.chal.victim].bot) { uno_answer(&U, rnd(100) < 22); changed(); } return; }
  if (!U.p[U.turn].bot) return;
  int at = uno_bot(&U, U.turn, &a.color);
  strcpy(a.from, U.p[U.turn].id);
  a.t = at < 0 ? ACT_DRAW : ACT_PLAY;
  if (at >= 0) strcpy(a.card, U.card[U.p[U.turn].hand[at]].id);
  begin(&a);
}
static void table_open(void) {
  memset(&was, 0, sizeof was); memset(fly, 0, sizeof fly);
  hide[0] = hide_top[0] = moves[0] = 0;
  A.on = true; A.busy = A.armed = false; A.nq = 0; A.catching = -1; ov = OV_NONE; scr = TABLE;
}
static void deal(bool fresh) {                       // fresh: a whole new game with the same people
  table_open();
  if (fresh) uno_new(&U, U.mode); else uno_deal(&U);
#ifdef UNO_RIG                                       // a test build: short rounds, with a Wild +4 in every bot's hand
  U.target = 40;
  for (int i = 0; i < U.np; i++) {
    UPlayer *p = &U.p[i];
    while (p->n > 2) { U.draw[U.ndraw] = U.draw[0]; U.draw[0] = p->hand[--p->n]; U.ndraw++; }
    for (int k = 0; p->bot && k < U.ndraw; k++) if (uno_face(&U, U.draw[k])->k == K_WILDDRAW) { u8 c = U.draw[k]; U.draw[k] = p->hand[0]; p->hand[0] = c; break; }
  }
#endif
  if (A.online) send_state(fresh ? "start" : "state");
  changed();
  if (fresh) big(false);
}
static const char *const BOTS[] = {"Luna", "Dusty", "Pudding", "Vex", "Angst", "Pixel", "Rook", "Momo", "Cleo", "Biscuit"};
static void me_now(void) { rand_id(A.id, 7); strcpy(A.name, signed_in() ? save.name : "You"); }
static void start_solo(void) {
  int o[10];
  me_now();
  memset(&U, 0, sizeof U);
  U.mode = A.mode; U.np = A.bots + 1;
  strcpy(U.p[0].id, A.id); strcpy(U.p[0].name, A.name);
  for (int i = 0; i < 10; i++) { int j = rnd(i + 1); o[i] = o[j]; o[j] = i; }
  for (int i = 1; i < U.np; i++) { sprintf(U.p[i].id, "bot%d", i); strcpy(U.p[i].name, BOTS[o[i - 1]]); U.p[i].bot = true; }
  A.online = false; A.host = true;
  deal(true);
}

// ---------- rooms ----------
static void leave(void) {
  if (A.ch) { say("bye", json_pack("{s:s}", "id", A.id)); chan_close(A.ch); }
  A.ch = NULL; A.online = A.host = A.on = false; A.n = 0; ov = OV_NONE;
  scr = MENU;
}
static void enter(const char *code, bool host) {
  me_now();
  snprintf(A.code, sizeof A.code, "%s", code);
  A.online = true; A.host = host; A.tracked = A.seen = false; A.on = false; A.n = 0; A.host_id[0] = 0; A.host_gone = 0;
  memset(A.gone, 0, sizeof A.gone);
  if (host) { A.n = 1; strcpy(A.p[0].id, A.id); strcpy(A.p[0].name, A.name); A.p[0].bot = false; }
  char t[24];
  sprintf(t, "uno-%s", A.code);
  A.ch = chan_open(t, A.id);
  scr = LOBBY;
}
static void lobby_say(void) {
  json_t *l = json_array();
  for (int i = 0; i < A.n; i++) json_array_append_new(l, json_pack("{s:s,s:s,s:b}", "id", A.p[i].id, "name", A.p[i].name, "bot", A.p[i].bot));
  say("lobby", json_pack("{s:{s:s,s:b,s:s,s:o}}", "lobby", "code", A.code, "host", 1, "mode", uno_modes[A.mode].id, "players", l));
}
static void start_online(void) {
  memset(&U, 0, sizeof U);
  U.mode = A.mode; U.np = A.n;
  for (int i = 0; i < A.n; i++) { strcpy(U.p[i].id, A.p[i].id); strcpy(U.p[i].name, A.p[i].name); U.p[i].bot = A.p[i].bot; }
  deal(true);
}
static void people(json_t *s) {                      // who's in the room now
  const char *k;
  json_t *l, *m;
  u32 t = now_ms();
  bool host_here = false, here[UNO_MAX] = {false};
  int others = 0;
  if (A.host && !A.on) {                             // the people who are here, then the bots there already were
    typeof(A.p) old;
    int n = 1, was_n = A.n;
    memcpy(old, A.p, sizeof old);
    json_object_foreach(s, k, l) if (strcmp(k, A.id) && n < uno_modes[A.mode].max) {
      m = json_array_get(l, 0);
      snprintf(A.p[n].id, sizeof A.p[n].id, "%s", *str(m, "id") ? str(m, "id") : k); copy_name(A.p[n].name, str(m, "n")); A.p[n++].bot = false;
    }
    for (int i = 1; i < was_n; i++) if (old[i].bot && n < uno_modes[A.mode].max) memcpy(&A.p[n++], &old[i], sizeof old[i]);
    if (n > was_n) sfx(S_FOUND);
    A.n = n;
    lobby_say();
  }
  json_object_foreach(s, k, l) {
    m = json_array_get(l, 0);
    if (strcmp(k, A.id)) others++;
    if (json_is_true(json_object_get(m, "host"))) { host_here = true; snprintf(A.host_id, sizeof A.host_id, "%s", k); }
    for (int i = 0; A.on && i < U.np; i++) here[i] |= !strcmp(U.p[i].id, *str(m, "id") ? str(m, "id") : k);
  }
  if (others) A.seen = true;
  A.host_gone = host_here || A.host ? 0 : A.host_gone ? A.host_gone : t;
  for (int i = 0; A.on && i < U.np; i++) A.gone[i] = here[i] || U.p[i].bot ? 0 : A.gone[i] ? A.gone[i] : t;
}
static void got_state(const char *s) {
  static Uno n;
  if (!read_state(&n, s)) return;
  bool first = !A.on;
  int seq = first ? -1 : U.seq;
  if (first) table_open();
  U = n;
  int m = me(), ev = U.ev.ev;
  look_at_change(true);
  A.catching = ev == EV_PLAY && U.p[U.ev.a].n == 1 && !U.p[U.ev.a].said ? U.ev.a : -1;
  A.catch_end = now_ms() + 2600;
  if (A.catching == m && m >= 0 && A.armed) { act(ACT_UNO, NULL, 0, 0); A.armed = false; }       // called before playing the card
  if (m >= 0 && U.p[m].n > 2) A.armed = false;
  if (seq != U.seq) flourish();
  if (U.phase != U_PLAY) { if (ov != OV_END) ended(); return; }
  if (ov == OV_END || (ov == OV_CHAL && U.chal.victim != m) || (ov == OV_SWAP && U.swap != m) || (ov == OV_COLOUR && U.turn != m)) ov = OV_NONE;
  if (m >= 0 && U.turn == m && U.swap < 0 && U.chal.victim < 0) sfx(S_TURN);
}
static void net_frame(void) {
  json_t *m;
  u32 t = now_ms();
  if (!A.ch) return;
  if (chan_state(A.ch) == CH_LOST) {
    int h = chan_http(A.ch);
    bool keep = A.on && A.host;
    chan_close(A.ch);
    A.ch = NULL;
    if (keep) {
      A.online = false;
      for (int i = 0; i < U.np; i++) if (strcmp(U.p[i].id, A.id)) U.p[i].bot = true;
      toast("The connection was lost. Bots take over.");
    } else { leave(); toast(h == 403 ? "The Arcade's server isn't letting Wiis in yet." : "Couldn't connect. Check your Internet."); }
    return;
  }
  if (chan_state(A.ch) == CH_JOINED && !A.tracked) {
    A.tracked = true; A.joined = t;
    chan_send(A.ch, json_pack("{s:s,s:{s:s,s:s,s:b,s:f}}", "t", "track", "p", "id", A.id, "n", A.name, "host", A.host, "t", floor(net_now())));
    if (!A.host) say("hello", json_pack("{s:s,s:s}", "id", A.id, "n", A.name));
  }
  while (A.ch && (m = chan_recv(A.ch))) {
    const char *ty = str(m, "t"), *e = str(m, "e");
    json_t *p = json_object_get(m, "p");
    if (!strcmp(ty, "state")) people(json_object_get(m, "s"));
    else if (strcmp(ty, "b")) ;
    else if (A.host) {
      if (!strcmp(e, "hello") && !A.on) lobby_say();
      if (!strcmp(e, "act") && A.on) {
        static const char *const n[] = {"play", "draw", "uno", "catch", "challenge", "decline", "swap"};
        json_t *o = json_object_get(p, "action");
        Act a = {.color = *str(o, "color"), .target = num(o, "target", -1)};
        int k = 0;
        while (k < 7 && strcmp(n[k], str(o, "t"))) k++;
        a.t = k;
        snprintf(a.from, sizeof a.from, "%s", str(p, "from")); snprintf(a.card, sizeof a.card, "%s", str(o, "cardId"));
        if (k < 7 && strcmp(a.from, A.id)) queue(&a);
      }
    } else if (!strcmp(e, "lobby") && !A.on) {
      json_t *l = json_object_get(p, "lobby"), *q;
      size_t i;
      A.n = 0; A.seen = true;
      for (int k = 0; k < 3; k++) if (!strcmp(str(l, "mode"), uno_modes[k].id)) A.mode = k;
      json_array_foreach(json_object_get(l, "players"), i, q) if (A.n < UNO_MAX) { snprintf(A.p[A.n].id, 28, "%s", str(q, "id")); copy_name(A.p[A.n].name, str(q, "name")); A.p[A.n++].bot = json_is_true(json_object_get(q, "bot")); }
    } else if (!strcmp(e, "start") || !strcmp(e, "state")) {
      bool first = !strcmp(e, "start");
      if (first) A.on = false;
      got_state(json_is_string(p) ? json_string_value(p) : str(p, "state"));       // the website sends the deal one way, and every move another
      if (first) big(false);
    }
    json_decref(m);
  }
  if (!A.ch || !A.tracked) return;
  if (!A.host && !A.seen && t - A.joined > 5000) { leave(); scr = ONLINE; toast("No room with that code."); return; }
  if (!A.host && A.seen && A.host_gone && t - A.host_gone > 5000) { leave(); toast("The host left the room."); return; }
  for (int i = 0; A.host && A.on && i < U.np; i++) if (A.gone[i] && t - A.gone[i] > 6000 && !U.p[i].bot) {     // the website's game would wait for ever
    char b[96];
    snprintf(b, sizeof b, "%s left. A bot takes over.", U.p[i].name);
    toast(b);
    U.p[i].bot = true; A.gone[i] = 0;
    changed();
  }
}

// ---------- the table ----------
static int order_of(const UFace *f) { const char *c = uno_colors(&U), *p = f->c ? strchr(c, f->c) : NULL; return (uno_wild(f) ? 9 : p ? p - c : 0) * 100 + (f->k == K_NUM ? f->n : 20 + f->n + (f->k == K_DRAW || f->k == K_WILDDRAW ? 0 : 1)); }
static void my_hand(int m, bool mine, const u8 *legal, int nl) {
  UPlayer *p = &U.p[m];
  int ord[UNO_CARDS], n = 0;
  bool can[UNO_CARDS] = {false};
  for (int i = 0; i < nl; i++) can[legal[i]] = true;
  for (int i = 0; i < p->n; i++) { int k = n++; while (k && A.sort && order_of(uno_face(&U, p->hand[ord[k - 1]])) > order_of(uno_face(&U, p->hand[i]))) { ord[k] = ord[k - 1]; k--; } ord[k] = i; }
  float avail = gW - 56, cw = avail / (n < 7 ? 7 : n > 11 ? 11 : n), step;
  cw = cw > 86 ? 86 : cw < 50 ? 50 : cw;
  if (n * 32 > avail - cw) cw = 60;
  float strip = cw * .48f < 30 ? 30 : cw * .48f;
  int per = (int)((avail - cw) / strip) + 1, rows = (n + per - 1) / per;
  if (rows > 3) rows = 3;
  if (rows < 1) rows = 1;
  per = (n + rows - 1) / rows;
  float ch = cw * 1.5f, rise = ch * .46f, top = 462 - ch - (rows - 1) * rise;
  hand_y += (top - hand_y) * .25f;
  bool start = false, ready = false;                 // D-pad: a turn starts on a card that can be played, unless the hand is on one already
  for (int r = 0; r < rows; r++) {
    int a = r * per, k = n - a < per ? n - a : per, over = -1;
    if (k <= 0) break;
    step = k > 1 ? (avail - cw) / (k - 1) : 0;
    if (step > cw + 3) step = cw + 3;
    float x0 = gW / 2 - (cw + step * (k - 1)) / 2, y = hand_y + r * rise;
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < k; j++) {
      int i = ord[a + j], c = p->hand[i];
      bool hov = false;
      float x = x0 + j * step, g = 0;
      if (!pass) {
        if (mine && can[i] && !start) { ui_first(); start = true; }
        if (ui_hot(x, y, j < k - 1 ? step : cw, r < rows - 1 ? rise : ch, &g, &hov) && !ov) {
          if (mine && can[i]) {
            if (uno_wild(uno_face(&U, c))) { ov = OV_COLOUR; strcpy(A.pick, U.card[c].id); sfx(S_CLICK); } else act(ACT_PLAY, U.card[c].id, 0, 0);
          } else sfx(S_TICK);
        }
        if (hov) { over = j; ready |= can[i]; continue; }
      } else { if (j != over) continue; ui_hot(x, y, 0, 0, NULL, NULL); g = 1; }
      if (!strcmp(U.card[c].id, hide)) continue;
      bool ok = mine && can[i];
#ifdef TRACE
      if (ok && gFrame % 6 == 0) SYS_Report("UCARD %d %d\n", (int)(x + (j < k - 1 ? step < cw ? step : cw : cw) / 2), (int)(y + (r < rows - 1 ? rise : ch) / 2));
#endif
      card_draw(uno_face(&U, c), U.side, x + cw / 2, y + ch / 2 - (g > .5f ? ok ? 16 : 8 : 0), cw, 0, ok ? 0 : g > .5f ? .4f : 1);
    }
  }
  static bool was_mine;
  if (mine && !was_mine && !ready) ui_refocus();
  was_mine = mine;
}
static void seats(int m) {
  int opp = U.np - 1 + (m < 0), slot = 0;
  float r = opp > 7 ? 19 : 23;
  for (int k = m < 0 ? 0 : 1; k < U.np; k++, slot++) {
    int i = ((m < 0 ? 0 : m) + k) % U.np;
    UPlayer *p = &U.p[i];
    float t = opp == 1 ? .5f : slot / (opp - 1.0f), a = 3.14159f * (1.12f - 1.24f * t), x = gW / 2 + gW * .42f * cosf(a), y = 200 - 150 * sinf(a);
    seat_xy[i][0] = x; seat_xy[i][1] = y;
    gfx_push(0, 0, 1, p->alive ? 1 : .4f);
    face_av(x, y, r, p->name, p->bot ? 2 : 1, i == U.turn && U.phase == U_PLAY);
    circle(x + r * .8f, y + r * .75f, 11, 0xffffffff); circle(x + r * .8f, y + r * .75f, 9, 0x111111ff);
    if (p->alive) textf(FM, 12, x + r * .8f, y + r * .75f, AC, 0xffffffff, "%d", p->n); else text(FM, 12, x + r * .8f, y + r * .75f, AC, 0xffffffff, "×");
    char nm[24];
    snprintf(nm, sizeof nm, "%s", p->name);
    float w = text_w(FM, 13, nm);
    if (w > 96) w = 96;
    soft(x - w / 2 - 8, y + r + 2, w + 16, 18, 9, 0x00000070); text_fit(FM, 13, x, y + r + 11, 96, AC, 0xffffffff, nm);
    if (U.mode != U_NOMERCY && opp <= 7) { char b[16]; sprintf(b, "%d pts", p->score); if (y < 76) tag(x - r - 12 - text_w(FM, 11, b) / 2, y, 0x00000080, GOLD, 11, b); else tag(x, y + r + 29, 0x00000080, GOLD, 11, b); }
    gfx_pop();
    if (p->out) tag(x, y - r - 5, 0x555555ff, 0xffffffff, 12, "OUT");
    else if (p->alive && p->n == 1 && p->said) tag(x, y - r - 5, 0xe6352bff, 0xffffffff, 12, "UNO");
    else if (A.catching == i && m >= 0 && U.p[m].alive) {
      float g = 0;
      if (ui_hot(x - 42, y - r - 20, 84, 30, &g, NULL) && !ov) { act(ACT_CATCH, NULL, 0, i); sfx(S_CLICK); }
      tag(x, y - r - 5, lerpc(0xffd34dff, 0xffffffff, g * .6f), 0x201500ff, 15, "CATCH!");
    }
  }
}
static float panel_w(float w) { return w > gW - 44 ? gW - 44 : w; }
static void score_table(float x, float y, float w) {
  bool two = U.np > 5;
  for (int i = 0; i < U.np; i++) {
    float cw = two ? (w - 8) / 2 : w, xx = x + (two && i % 2 ? cw + 8 : 0), yy = y + (two ? i / 2 : i) * 38;
    soft(xx, yy, cw, 33, 10, i == (U.phase == U_GAME ? U.champion : U.winner) ? 0xf3b90030 : 0xffffff12);
    face_av(xx + 20, yy + 16, 12, U.p[i].name, i == me() ? 0 : U.p[i].bot ? 2 : 1, false);
    char b[40];
    snprintf(b, sizeof b, "%s%s", U.p[i].name, U.p[i].alive ? "" : " (out)");
    text_fit(FM, 15, xx + 38, yy + 16, cw - 110, AL, 0xffffffff, b);
    textf(FM, 14, xx + cw - 12, yy + 16, AR, SOFT, "%d pts", U.p[i].score);
  }
}
static void overlay(int m) {
  rect(0, 0, gW, GH, 0x080202b0);
  float w, x, y;
  if (ov == OV_COLOUR) {
    w = 400; x = gW / 2 - w / 2; y = 90;
    panel(x, y, w, 290);
    text(FM, 13, gW / 2, y + 26, AC, GOLD, "PICK A COLOUR"); text(FM, 22, gW / 2, y + 52, AC, 0xffffffff, "Choose the next colour");
    for (int i = 0; i < 4; i++) {
      char c = uno_colors(&U)[i];
      float g = 0, bx = x + 22 + (i & 1) * 182, by = y + 78 + (i >> 1) * 88;
      bool hit = ui_hot(bx, by, 174, 78, &g, NULL);
      soft(bx - 2 - g * 2, by - 2 - g * 2, 178 + g * 4, 82 + g * 4, 17, alpha(0xffffffff, g)); soft(bx, by, 174, 78, 15, chex(c));
      text(FM, 20, bx + 87, by + 39, AC, 0xffffffff, CNAME[cidx(c)]);
      if (hit) { ov = OV_NONE; act(ACT_PLAY, A.pick, c, 0); sfx(S_CLICK); }
    }
    text(FS, 14, gW / 2, y + 270, AC, SOFT, "B: play another card");
    if (any.down & B_B) { ov = OV_NONE; sfx(S_BACK); }
  } else if (ov == OV_SWAP) {
    w = 420; x = gW / 2 - w / 2;
    int n = uno_alive(&U) - 1, k = 0;
    float h = 92 + n * 46;
    y = 240 - h / 2;
    panel(x, y, w, h);
    text(FM, 13, gW / 2, y + 24, AC, GOLD, "SEVEN"); text(FM, 22, gW / 2, y + 50, AC, 0xffffffff, "Swap hands with…");
    for (int i = 0; i < U.np; i++) if (i != m && U.p[i].alive) {
      float g = 0, yy = y + 74 + k++ * 46;
      bool hit = ui_hot(x + 20, yy, w - 40, 40, &g, NULL);
      soft(x + 20, yy, w - 40, 40, 11, lerpc(0xffffff14, 0xffffff48, g));
      face_av(x + 44, yy + 20, 14, U.p[i].name, U.p[i].bot ? 2 : 1, false); text_fit(FM, 17, x + 68, yy + 20, 210, AL, 0xffffffff, U.p[i].name);
      textf(FM, 14, x + w - 34, yy + 20, AR, SOFT, "%d cards", U.p[i].n);
      if (hit) { ov = OV_NONE; act(ACT_SWAP, NULL, 0, i); sfx(S_CLICK); }
    }
  } else if (ov == OV_CHAL) {
    char b[160];
    w = 440; x = gW / 2 - w / 2; y = 100;
    panel(x, y, w, 270);
    text(FM, 13, gW / 2, y + 26, AC, GOLD, "WILD DRAW FOUR");
    snprintf(b, sizeof b, "%s played +4", U.p[U.chal.by].name); text_fit(FM, 23, gW / 2, y + 54, w - 30, AC, 0xffffffff, b);
    sprintf(b, "Think it was a bluff? Challenge it. If they had a matching colour, they draw %d. If not, you draw %d.", U.chal.amount, U.chal.amount + 2);
    text_wrap_mid(FS, 16, gW / 2, y + 88, w - 36, 22, 4, SOFT, b);
    if (btn(x + 24, y + 162, w - 48, 40, "Challenge!", R_BTN, true)) { ov = OV_NONE; act(ACT_CHALLENGE, NULL, 0, 0); }
    sprintf(b, "Take the +%d", U.chal.amount);
    if (btn(x + 24, y + 212, w - 48, 40, b, B_BTN, true)) { ov = OV_NONE; act(ACT_DECLINE, NULL, 0, 0); }
  } else if (ov == OV_END) {
    if (now_ms() - end_at < 900) return;             // see the last card land first
    bool game = U.phase == U_GAME, wait = A.online && !A.host;
    int rows = U.np > 5 ? (U.np + 1) / 2 : U.np, win = game ? U.champion : U.winner;
    float h = 190 + rows * 38;
    char b[120];
    w = panel_w(U.np > 5 ? 560 : 440); x = gW / 2 - w / 2; y = 240 - h / 2;
    panel(x, y, w, h);
    text(FM, 13, gW / 2, y + 24, AC, GOLD, game ? "GAME OVER" : "ROUND OVER");
    snprintf(b, sizeof b, game ? "%s wins!" : "%s went out!", U.p[win].name);
    text_fit(FM, 25, gW / 2 + (game ? 18 : 0), y + 54, w - 90, AC, 0xffffffff, b);
    if (game) { float k = text_w(FM, 25, b); mark(3, gW / 2 - (k > w - 90 ? w - 90 : k) / 2 - 8, y + 53, 34); }
    score_table(x + 20, y + 80, w - 40);
    y += 86 + rows * 38;
    if (U.mode == U_NOMERCY) strcpy(b, "The last player standing wins."); else sprintf(b, "First to %d points wins.", U.target);
    text(FS, 15, gW / 2, y + 10, AC, SOFT, wait ? "Waiting for the host to deal…" : b);
    float bw = (w - 52) / 2;
    if (!wait && btn(x + 20, y + 32, bw, 42, game ? "Play again" : "Next round", Y_BTN, true)) { deal(game); return; }
    if (btn(wait ? x + 20 : x + 32 + bw, y + 32, wait ? w - 40 : bw, 42, game ? "Main menu" : "Leave", G_BTN, true)) leave();
  } else {
    w = 340; x = gW / 2 - w / 2; y = 140;
    panel(x, y, w, 190);
    text(FM, 22, gW / 2, y + 34, AC, 0xffffffff, "Menu");
    if (btn(x + 22, y + 64, w - 44, 42, "Resume", Y_BTN, true) || any.down & B_B) ov = OV_NONE;
    if (btn(x + 22, y + 120, w - 44, 42, A.online ? "Leave game" : "Quit to menu", G_BTN, true)) leave();
  }
}
static void table(void) {
  u32 t = now_ms();
  int m = me();
  if (!A.online || A.host) host_frame();
  else if (A.catching >= 0 && (s32)(t - A.catch_end) >= 0) A.catching = -1;
  if (!A.on) return;
  m = me();
  bool turn = m >= 0 && U.turn == m && U.phase == U_PLAY && U.p[m].alive, mine = turn && U.swap < 0 && U.chal.victim < 0 && !A.busy;
  u8 legal[UNO_CARDS];
  int nl = turn ? uno_legal(&U, m, legal) : 0;
  if (ov == OV_NONE && U.phase == U_PLAY && m >= 0 && !A.busy) { if (U.swap == m) ov = OV_SWAP; else if (U.chal.victim == m) ov = OV_CHAL; }
  float cx = gW / 2, cy = 210, cw = 72;
  ui_block(ov != OV_NONE);
  arrows(cx, cy);
  seats(m);
  // the two piles
  piles[0][0] = cx - 54; piles[1][0] = cx + 54; piles[0][1] = piles[1][1] = cy;
  float g = 0;
  bool draw = mine && ui_hot(piles[0][0] - cw / 2, cy - 54, cw, 108, &g, NULL) && !ov;
  if (mine) { float k = .5f + .5f * sinf(gFrame * .095f), e = 6 + k * 2; soft(piles[0][0] - cw / 2 - e, cy - 54 - e, cw + e * 2, 108 + e * 2, 15, alpha(0xffffffff, (g > .5f ? .55f : .14f) + .22f * k)); }
  int stack = (U.ndraw + 7) / 8;
  stack = stack < 1 ? 1 : stack > 4 ? 4 : stack;
  for (int i = 0; i < stack; i++) back_draw(U.side, piles[0][0] + i * 2, cy - i * 2, cw, 0, 1);
  textf(FM, 12, piles[0][0], cy + 66, AC, 0xffffffaa, "%d in pile", U.ndraw);
  for (int i = 0; i < 3; i++) soft(piles[1][0] - cw / 2 - 5 - i * 4, cy - 59 - i * 4, cw + 10 + i * 8, 118 + i * 8, 16 + i * 3, alpha(chex(U.color), .16f));
  bool flying = false;
  for (int i = 0; i < 10; i++) flying |= fly[i].on && !fly[i].back;
  if (!flying) hide_top[0] = 0;
  for (int i = U.ndisc > 4 ? U.ndisc - 4 : 0; i < U.ndisc; i++) {
    const char *id = U.card[U.disc[i]].id;
    u32 h = 5381;
    if (!strcmp(id, hide_top)) continue;
    for (const char *c = id; *c; c++) h = h * 33 + *c;
    card_draw(uno_face(&U, U.disc[i]), U.side, piles[1][0], cy, cw, ((int)(h % 30) - 15) * .01745f, 0);
  }
  // whose turn, and in which colour
  {
    char b[96], st[24] = "";
    const char *c = cidx(U.color) < 0 ? "Any colour" : CNAME[cidx(U.color)];
    if (turn) strcpy(b, U.pend > 0 ? "Stack or take the cards" : "Your turn!"); else snprintf(b, sizeof b, "%s's turn", U.p[U.turn].name);
    if (U.pend > 0) sprintf(st, "+%d stacked", U.pend);
    float w = 46 + text_w(FM, 15, c) + 18 + text_w(FM, 15, b) + (*st ? text_w(FM, 13, st) + 28 : 0), x = cx - w / 2;
    soft(x - 1, 97, w + 2, 30, 15, turn ? 0xffffffff : 0xffffff30);
    if (turn) grad4(x + 14, 98, w - 28, 28, GOLD, 0xffcf3dff, 0xffcf3dff, GOLD);
    if (turn) { soft(x, 98, 28, 28, 14, GOLD); soft(x + w - 28, 98, 28, 28, 14, 0xffcf3dff); } else soft(x, 98, w, 28, 14, 0x140505f0);
    circle(x + 19, 112, 9, 0xffffffff); circle(x + 19, 112, 7, chex(U.color));
    Col ink = turn ? 0x2a1800ff : 0xffffffff;
    x += 34;
    text(FM, 15, x, 112, AL, ink, c); x += text_w(FM, 15, c) + 6;
    text(FM, 15, x, 112, AL, alpha(ink, .6f), "·"); x += 12;
    text(FM, 15, x, 112, AL, ink, b); x += text_w(FM, 15, b) + 10;
    if (*st) { float k = text_w(FM, 13, st) + 14; soft(x, 102, k, 20, 7, 0xe6352bff); text(FM, 13, x + k / 2, 112, AC, 0xffffffff, st); }
    if (moves[0]) text_fit(FM, 12, cx, 135, 380, AC, 0xffffffb0, moves);
  }
  // my cards
  if (m >= 0) {
    my_hand(m, mine, legal, nl);
    UPlayer *p = &U.p[m];
    char b[40], k[24] = "";
    seat_xy[m][0] = cx; seat_xy[m][1] = hand_y + 60;
    sprintf(b, "%d %s", p->n, p->n == 1 ? "card" : "cards");
    if (turn) sprintf(k, " · %d playable", nl);
    float wn = text_w(FM, 14, p->name), wb = text_w(FM, 13, b) + text_w(FM, 13, k) + 22, ws = 96, w = 42 + wn + 10 + wb + 8 + ws, x = cx - w / 2, y = hand_y - 21;
    face_av(x + 14, y, 13, p->name, 0, turn); text(FM, 14, x + 36, y, AL, 0xffffffff, p->name); x += 46 + wn;
    soft(x, y - 12, wb, 24, 9, 0x00000078); text(FM, 13, x + 11, y, AL, 0xffffffff, b); text(FM, 13, x + 11 + text_w(FM, 13, b), y, AL, 0x7dff9aff, k); x += wb + 8;
    float h = 0;
    bool s = ui_hot(x, y - 12, ws, 24, &h, NULL) && !ov;
    soft(x, y - 12, ws, 24, 9, A.sort ? lerpc(GOLD, 0xffffffff, h * .4f) : lerpc(0x00000078, 0xffffff60, h)); text(FM, 13, x + ws / 2, y, AC, A.sort ? 0x2a1800ff : 0xffffffff, A.sort ? "Sorted" : "Sort cards");
    if (s || (!ov && any.down & B_MINUS)) { A.sort = !A.sort; save.uno.sort = A.sort; save_write(); sfx(S_TICK); }
    if (!p->alive) text(FM, 20, cx, hand_y + 50, AC, 0xffffffff, "You're out of this game");
    // calling UNO
    bool show = p->alive && ((p->n == 2 && turn && nl) || A.catching == m);
    float off = gW > 700 ? 205 : 172;
    if (show) {
      float u = 0, ux = cx + off, k = .5f + .5f * sinf(gFrame * .1f);
      bool hit = (ui_hot(ux - 33, 223, 66, 66, &u, NULL) || (any.down & B_1 && !(any.down & B_B)) || any.down & (B_C | B_Z)) && !ov;
      circle(ux, 256, 36 + k * 8, alpha(0xffd34dff, .45f - .3f * k)); circle(ux, 260, 33, 0x00000070); circle(ux, 256, 33, A.armed ? GOLD : lerpc(0xe6352bff, 0xff8a6dff, u)); circle(ux - 5, 250, 20, 0xffffff22);
      text(FM, 20, ux, A.armed ? 256 : 251, AC, A.armed ? 0x2a1800ff : 0xffffffff, A.armed ? "UNO!" : "UNO"); if (!A.armed) text(FM, 11, ux, 270, AC, 0xffffffd0, pads[0].stick ? "press Z" : "press 1");
      if (hit && !A.armed) { A.armed = true; if (A.catching == m) { act(ACT_UNO, NULL, 0, 0); if (A.online && !A.host) A.catching = -1; } toast("You called UNO!"); sfx(S_CROWN); }
    }
    // nothing to play: draw
    if (mine && !nl) {
      sprintf(b, U.pend > 0 ? "Take +%d" : "Draw a card", U.pend);
      float u = 0, w = text_w(FM, 16, b) + 44, x = cx - off - w / 2;
      ui_first();
      draw |= (ui_hot(x, 238, w, 36, &u, NULL) || any.down & B_B) && !ov;
      soft(x, 242, w, 36, 18, 0x00000070); soft(x, 238, w, 36, 18, lerpc(0xffffffff, 0xffe9a8ff, u)); text(FM, 16, cx - off, 256, AC, 0x1a1a1aff, b);
    }
    if (draw) act(ACT_DRAW, NULL, 0, 0);
  } else text(FM, 18, cx, 380, AC, 0xffffffff, "You'll be dealt in when the next game starts");
  // the top corners
  float mx = gW > 700 ? 44 : 26, lw = 74;
  { float p[4][2] = {{mx - 8, 12}, {mx + lw, 12}, {mx + lw, 12 + lw * .5f}, {mx - 8, 12 + lw * .5f}}; tex_part(&logo, p, .08f, .05f, .92f, .95f, 0xffffffff); }
  tag(mx + lw + 6 + text_w(FM, 12, uno_modes[U.mode].name) / 2 + 7, 31, 0x00000070, 0xffffddff, 12, uno_modes[U.mode].name);
  if (A.online) { char b[24]; sprintf(b, "ROOM %s", A.code); tag(mx + 50, 62, 0x00000070, 0xffffffff, 12, b); }
  float u = 0;
  bool menu = ui_hot(gW - mx - 38, 14, 38, 34, &u, NULL);
  soft(gW - mx - 38, 14, 38, 34, 9, lerpc(0x00000070, 0xffffff60, u));
  for (int i = 0; i < 3; i++) soft(gW - mx - 28, 23 + i * 7, 18, 2.5f, 1, 0xffffffff);
  if (!ov && (menu || any.down & (B_PLUS | B_HOME))) { ov = OV_MENU; sfx(S_CLICK); any.down = 0; }
#ifdef TRACE
  if (gFrame % 6 == 0) SYS_Report("UNOT ov %d mine %d legal %d phase %d mode %d side %d seq %d catch %d me %d cards %d\n", ov, mine, nl, U.phase, U.mode, U.side, U.seq, A.catching, m, m >= 0 ? U.p[m].n : 0);
#endif
  // what's in the air
  for (int i = 0; i < 10; i++) if (fly[i].on) {
    float k = (s32)(t - fly[i].t0) / (float)fly[i].ms;
    if (k >= 1) { fly[i].on = false; continue; }
    if (k < 0) continue;
    k = 1 - (1 - k) * (1 - k) * (1 - k);
    float x = fly[i].x0 + (fly[i].x1 - fly[i].x0) * k, y = fly[i].y0 + (fly[i].y1 - fly[i].y0) * k;
    if (fly[i].back) back_draw(fly[i].side, x, y, cw * (1 - .2f * k), fly[i].a, 1 - .6f * k * k); else card_draw(&fly[i].f, fly[i].side, x, y, cw, fly[i].a * k, 0);
  }
  ui_block(false);
  if (ov && !(ov == OV_MENU && menu)) overlay(m);
}

// ---------- menus ----------
static void menu(void) {
  float w = panel_w(740), x = gW / 2 - w / 2, lw = w * .54f, lx = x + lw / 2, rx = x + lw + 6, rw = w - lw - 28;
  static const UFace f[5] = {{'r', K_NUM, 7, 0}, {'y', K_SKIP, 0, 0}, {'g', K_REV, 0, 0}, {'b', K_DRAW, 2, 0}, {'w', K_WILDDRAW, 4, 0}};
  panel(x, 34, w, 412);
  for (int i = 0; i < 5; i++) { static const float a[5] = {-14, -5, 5, 14, 22}; card_draw(&f[i], 0, lx - 88 + i * 44, 98 + (i - 2) * (i - 2) * 1.6f, 58, a[i] * .01745f, 0); }
  float lg = 236;
  tex_draw(&logo, lx - lg / 2, 138, lg, lg * 160 / 360, 0xffffffff);
  text_wrap_mid(FS, 16, lx, 252, lw - 30, 20, 2, SOFT, "2–10 players · against bots or online with friends");
  static const char *const chip[] = {"Classic", "No Mercy", "Flip"};
  float tw = 0, cx;
  for (int i = 0; i < 3; i++) tw += text_w(FM, 13, chip[i]) + 50;
  cx = lx - tw / 2 + 4;
  for (int i = 0; i < 3; i++) { float k = text_w(FM, 13, chip[i]) + 42; soft(cx, 290, k, 28, 9, 0xffffff16); mark(i, cx + 17, 304, 20); text(FM, 13, cx + 31, 304, AL, 0xffffffff, chip[i]); cx += k + 8; }
  int g = save.uno.games;
  for (int i = 0; i < 4; i++) {
    static const char *const l[] = {"GAMES", "WINS", "WIN RATE", "ROUNDS WON"};
    float k = (lw - 30) / 4, xx = x + 20 + i * k;
    soft(xx, 340, k - 6, 62, 12, 0xffffff12);
    textf(FM, 22, xx + k / 2 - 3, 362, AC, GOLD, i == 2 ? "%d%%" : "%d", i == 0 ? g : i == 1 ? (int)save.uno.wins : i == 2 ? g ? (int)(save.uno.wins * 100.0f / g + .5f) : 0 : (int)save.uno.rounds);
    text_fit(FM, 11, xx + k / 2 - 3, 386, k - 12, AC, 0xffffff9c, l[i]);
  }
  textf(FS, 14, lx, 424, AC, 0xffffff8c, signed_in() ? "Signed in as %s · %d cards played" : "%.0s%d cards played", save.name, (int)save.uno.played);
  if (btn(rx, 70, rw, 56, "Play vs Bots", Y_BTN, true)) scr = SOLO;
  if (btn(rx, 144, rw, 56, "Play Online", B_BTN, true)) scr = ONLINE;
  if (btn(rx, 218, rw, 48, "How to play", G_BTN, true)) scr = RULES;
  if (btn(rx, 364, rw, 48, "Exit", G_BTN, true) || any.down & (B_B | B_HOME)) scene_go(shop_home);
}
static void mode_pick(float x, float y, float w) {
  for (int i = 0; i < 3; i++) {
    float g = 0, yy = y + i * 92;
    bool on = A.mode == i;
    if (on) ui_first();
    if (ui_hot(x, yy, w, 84, &g, NULL) && !on) { A.mode = i; if (A.bots + 1 > uno_modes[i].max) A.bots = uno_modes[i].max - 1; if (A.n > uno_modes[i].max) A.n = uno_modes[i].max; sfx(S_CLICK); if (A.online) lobby_say(); }
    soft(x, yy, w, 84, 13, on ? GOLD : lerpc(0xffffff30, 0xffffffa0, g)); soft(x + 2, yy + 2, w - 4, 80, 11, on ? 0x3c2305ff : 0x2a1111ff);
    mark(i, x + 26, yy + 24, 26); text(FM, 17, x + 46, yy + 23, AL, 0xffffffff, uno_modes[i].name);
    if (text_wrap(FS, 14, x + 14, -200, w - 28, 18, 3, 0, uno_modes[i].about) < 3) text_wrap(FS, 14, x + 14, yy + 48, w - 28, 18, 2, 0xffffffa8, uno_modes[i].about);
    else text_wrap(FS, 13, x + 14, yy + 43, w - 28, 15, 3, 0xffffffa8, uno_modes[i].about);
  }
}
static void solo(void) {
  float w = panel_w(740), x = gW / 2 - w / 2, lw = w * .54f - 20, rx = x + lw + 40, rw = w - lw - 62;
  panel(x, 34, w, 412);
  text(FM, 13, gW / 2, 54, AC, GOLD, "VS BOTS"); text(FM, 22, gW / 2, 78, AC, 0xffffffff, "Set up your game");
  text(FM, 13, x + 22, 106, AL, 0xffffff9c, "MODE"); mode_pick(x + 20, 120, lw);
  text(FM, 13, rx + 2, 106, AL, 0xffffff9c, "OPPONENTS");
  for (int i = 1; i < uno_modes[A.mode].max; i++) {
    float g = 0, bw = (rw - 16) / 3, bx = rx + (i - 1) % 3 * (bw + 8), by = 120 + (i - 1) / 3 * 48;
    bool on = A.bots == i;
    if (ui_hot(bx, by, bw, 40, &g, NULL)) { A.bots = i; sfx(S_CLICK); }
    soft(bx, by, bw, 40, 11, on ? GOLD : lerpc(0xffffff30, 0xffffffa0, g)); soft(bx + 2, by + 2, bw - 4, 36, 9, on ? 0x4a2f06ff : 0x2a1111ff);
    textf(FM, 17, bx + bw / 2, by + 20, AC, on ? GOLD : 0xffffffff, "%d", i);
  }
  if (btn(rx, 290, rw, 50, "Start game", Y_BTN, true)) { start_solo(); return; }
  if (btn(rx, 352, rw, 42, "Back", G_BTN, true) || any.down & B_B) scr = MENU;
}
static void online(void) {
  static bool typing;
  if (typing) {
    char c[204];
    int k = kb_frame(c);
    if (k) typing = false;
    if (k == 1) { if (strlen(c) == 5) enter(c, false); else toast("Codes are 5 characters."); }
    return;
  }
  bool on = signed_in();                             // as on the website: playing online takes an account
  float w = panel_w(460), x = gW / 2 - w / 2;
  panel(x, 70, w, 330);
  text(FM, 13, gW / 2, 94, AC, GOLD, "ONLINE"); text(FM, 23, gW / 2, 122, AC, 0xffffffff, "Play with friends");
  text_wrap_mid(FS, 16, gW / 2, 154, w - 50, 21, 4, SOFT, on ? "One of you creates a room and shares the 5-letter code. Up to 10 can join, on the website or on a Wii; fill the rest with bots." : "Sign in from The Arcade's Settings first. Then you can play with friends on the website and on other Wiis.");
  if (btn(x + 24, 232, w - 48, 44, "Create a room", Y_BTN, on)) { char c[6] = ""; for (int i = 0; i < 5; i++) c[i] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"[rnd(31)]; enter(c, true); return; }
  if (btn(x + 24, 288, w - 48, 44, "Join a room", B_BTN, on)) { typing = true; kb_open("Room code", "", 5, KB_CODE); }
  if (btn(x + 24, 344, w - 48, 38, "Back", G_BTN, true) || any.down & B_B) scr = MENU;
}
static void lobby(void) {
  float w = panel_w(760), x = gW / 2 - w / 2, lw = w * .5f - 26, rx = x + lw + 36, rw = w - lw - 56;
  int max = uno_modes[A.mode].max;
  panel(x, 24, w, 432);
  if (!A.tracked || !A.n) { text(FM, 20, gW / 2, 190, AC, 0xffffffff, A.host ? "Creating room…" : "Joining…"); ui_spinner(gW / 2, 240, 22, GOLD); if (btn(gW / 2 - 90, 380, 180, 42, "Cancel", G_BTN, true) || any.down & B_B) leave(); return; }
  text(FM, 20, x + 20 + lw / 2 - 48, 56, AC, 0xffffffff, "Code"); text(FM, 32, x + 20 + lw / 2 + 36, 55, AC, GOLD, A.code);
  text(FS, 15, x + 20 + lw / 2, 84, AC, SOFT, A.host ? "Share the code. Add bots to fill seats." : "Waiting for the host to start…");
  if (A.host) mode_pick(x + 20, 104, lw);
  else { soft(x + 20, 112, lw, 110, 13, 0xffffff12); mark(A.mode, x + 48, 140, 30); text(FM, 19, x + 72, 140, AL, 0xffffffff, uno_modes[A.mode].name); text_wrap(FS, 15, x + 34, 170, lw - 28, 19, 3, SOFT, uno_modes[A.mode].about); }
  textf(FM, 14, rx + 2, 46, AL, 0xffffff9c, "PLAYERS (%d/%d)", A.n, max);
  float rh = A.n > 7 ? 30 : 36;
  for (int i = 0; i < A.n; i++) {
    float y = 62 + i * rh, g = 0;
    bool mine = !strcmp(A.p[i].id, A.id);
    char b[40];
    soft(rx, y, rw, rh - 4, 10, 0xffffff12);
    face_av(rx + 18, y + rh / 2 - 2, 11, A.p[i].name, mine ? 0 : A.p[i].bot ? 2 : 1, false);
    snprintf(b, sizeof b, "%s%s", A.p[i].name, mine ? " (you)" : ""); text_fit(FM, 15, rx + 36, y + rh / 2 - 2, rw - 120, AL, 0xffffffff, b);
    if (A.host && A.p[i].bot) {
      bool hit = ui_hot(rx + rw - 34, y + 1, 30, rh - 6, &g, NULL);
      soft(rx + rw - 32, y + 3, 26, rh - 10, 7, lerpc(0xffffff24, 0xe6352bff, g)); text(FM, 15, rx + rw - 19, y + rh / 2 - 2, AC, 0xffffffff, "×");
      text(FM, 12, rx + rw - 42, y + rh / 2 - 2, AR, 0xffffff8c, "bot");
      if (hit) { memmove(&A.p[i], &A.p[i + 1], (A.n - i - 1) * sizeof A.p[0]); A.n--; lobby_say(); sfx(S_BACK); break; }
    } else text(FM, 12, rx + rw - 12, y + rh / 2 - 2, AR, 0xffffff8c, A.p[i].bot ? "bot" : !strcmp(A.p[i].id, A.host ? A.id : A.host_id) ? "host" : "player");
  }
  if (A.host) {
    if (btn(x + 20, 388, lw, 44, "+ Add bot", G_BTN, A.n < max)) {
      const char *nm = "Bot";
      for (int k = 9; k >= 0; k--) { bool used = false; for (int i = 0; i < A.n; i++) used |= !strcmp(A.p[i].name, BOTS[k]); if (!used) nm = BOTS[k]; }
      A.p[A.n].id[0] = 'b'; rand_id(A.p[A.n].id + 1, 6); strcpy(A.p[A.n].name, nm); A.p[A.n++].bot = true;
      lobby_say();
    }
    if (btn(rx, 388, rw * .62f, 44, "Start game", Y_BTN, A.n > 1)) { start_online(); return; }
  }
  if (btn(A.host ? rx + rw * .62f + 8 : rx, 388, A.host ? rw * .38f - 8 : rw, 44, A.host ? "Leave" : "Leave room", G_BTN, true) || any.down & B_B) leave();
}
static void rules_(void) {
  static const char *const r[6][2] = {{"Goal.", "Be the first to empty your hand each round, and reach the points target to win."},
    {"Your turn.", "Play a card that matches the pile by colour, number or symbol, or a Wild. No match? Draw one."}, {"Action cards.", "Skip, Reverse, +2, Wild, and Wild +4 (challenge a bluff!)."},
    {"UNO!", "Going down to one card? Press the UNO button (1, or Z on a Nunchuk) or you can be caught for +2."}, {"No Mercy.", "Stack +2/+4/+6/+10, 0s pass hands, 7s swap, draw till you can play, and 25 cards knocks you OUT."},
    {"Flip.", "A Flip card turns the whole deck over to the dark side: new colours, nastier cards."}};
  float w = panel_w(700), x = gW / 2 - w / 2, y = 112;
  panel(x, 34, w, 412);
  text(FM, 13, gW / 2, 56, AC, GOLD, "HOW TO PLAY"); text(FM, 23, gW / 2, 82, AC, 0xffffffff, "UNO! in 30 seconds");
  for (int i = 0; i < 6; i++) { text(FM, 16, x + 26, y, AL, GOLD, r[i][0]); y += 21 * text_wrap(FS, 16, x + 150, y, w - 176, 21, 3, 0xffffffd8, r[i][1]) + 8; }
  if (btn(gW / 2 - 110, 392, 220, 40, "Got it", Y_BTN, true) || any.down & B_B) scr = MENU;
}

void uno_scene(void) {
  static bool open;
  if (!pack_use(pack_uno_bin)) { rect(0, 0, gW, GH, 0x380a09ff); ui_spinner(gW / 2, GH / 2, 26, GOLD); open = false; return; }
  if (!open) {
    open = true;
    art_load();
    uno_rnd = rnd;
    memset(&A, 0, sizeof A);
    A.bots = 3; A.sort = save.uno.sort; A.catching = -1;
    scr = MENU; ov = OV_NONE; big_at = 0; msg[0][0] = msg[1][0] = msg[2][0] = 0;
  }
  net_frame();
  static int was_scr, was_ov;
  if (scr != was_scr || ov != was_ov) ui_refocus();
  was_scr = scr; was_ov = ov;
  table_bg();
  switch (scr) { case MENU: menu(); break; case SOLO: solo(); break; case ONLINE: online(); break; case LOBBY: lobby(); break; case RULES: rules_(); break; default: table(); }
  u32 t = now_ms();
  float y = 84;
  for (int i = 0; i < 3; i++) if (msg[i][0]) {
    float a = (t - msg_at[i]) / 1000.0f, k = a < .2f ? a * 5 : a > 2.2f ? 1 - (a - 2.2f) * 4 : 1, w = text_w(FM, 15, msg[i]) + 34;
    if (a > 2.45f) { msg[i][0] = 0; continue; }
    soft(gW / 2 - w / 2 - 1, y - 15, w + 2, 30, 15, alpha(0xffffff40, k)); soft(gW / 2 - w / 2, y - 14, w, 28, 14, alpha(0x120404f4, k)); text(FM, 15, gW / 2, y, AC, alpha(0xffffffff, k), msg[i]);
    y += 34;
  }
  if (big_at) {                                      // UNO! or FLIP! right across the table
    float a = (t - big_at) / 1100.0f;
    if (a >= 1) big_at = 0;
    else { float s = a < .15f ? .4f + a / .15f * .7f : 1.1f - (a < .7f ? (a - .15f) / .55f * .1f : .1f), k = a < .15f ? a / .15f : a > .7f ? (1 - a) / .3f : 1; tex_draw(big_flip ? &flipword : &logo, gW / 2 - 234 * s, 240 - 104 * s, 468 * s, 208 * s, alpha(0xffffffff, k)); }
  }
}
