// Chess and Checkers, laid out and coloured like the website's: the board with a player above and below, and the dark
// side panel with the moves and buttons.
#include "board.h"
#include "account.h"
#include "assets.h"
#include "audio.h"
#include "match.h"
#include "net.h"
#include "rules.h"
#include "save.h"
#include "ui.h"
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void account_scene_from(Scene back);

// the website's colours
#define BG     0x302e2bff
#define PANEL  0x262522ff
#define PANEL2 0x1f1e1bff
#define GREY   0x3c3a37ff
#define TXT    0xf0efedff
#define MUTED  0xa8a6a2ff
#define G1     0x81b64cff
#define G1_HI  0x95c95eff
#define G2     0x45753cff
#define GOLD   0xffd166ff

enum { V_CPU, V_LOCAL, V_ONLINE };
static const char *const LEVELS[5] = {"Easy", "Casual", "Medium", "Hard", "Master"};
static const struct { const char *k, *name, *about; } TC[] = {
  {"180+2", "Blitz 3+2", "3 minutes each, +2s a move"}, {"300+0", "Blitz 5+0", "5 minutes each"}, {"600+0", "Rapid 10+0", "10 minutes each"},
  {"900+10", "Rapid 15+10", "15 minutes each, +10s a move"}, {"1800+0", "Rapid 30+0", "30 minutes each"}, {"60+0", "Bullet 1+0", "1 minute each"},
  {"m90", "1:30 a move", "Each move within 1:30"}};
#define NTC 7

static const Rules *R;
static int gi;                                 // 0 chess, 1 checkers
static Tex pcs[13], wood[2];


static BMove legal[MAXMOVES], last, pend[4];
static int nlegal, npend, sel, drag, nhist, vs, over, gameno, opp;   // opp: who a new game is against, 0 the computer, 1 someone here
static char hist[600][28], code[6], why[96], uci[600][44];
static bool playing, flip, me_white, me_again, opp_again, aborted, card, typing, searching, quit_ask;
static u8 before[64];
static int caps_w[13], caps_b[13];
static struct { int from, to; float t; int pc; } slide;
static u32 over_at;

// ---------- two players on this Wii ----------
// With two or more remotes connected each side belongs to one of them: only that one can move its pieces. The board
// turns round for each go, so whoever's playing always has their side at the bottom.
static int seat[2] = {-1, -1}, locals, nag;    // seat: whose remote plays white and black; nag: the other one tried to move
static float turning;                          // how far the board still has to turn, in radians
static int turn_in;                            // frames until it starts to
static int pads_on(int *first, int *second) {
  int n = 0;
  *first = *second = -1;
  for (int i = 0; i < 4; i++) if (pads[i].on) { if (!n) *first = i; else if (n == 1) *second = i; n++; }
  return n;
}
static void seats(int w, int b) { seat[0] = w; seat[1] = b; }
static void seat_plan(int *w, int *b) {        // who'd be who in the next game: they swap each time
  int x, y;
  if (pads_on(&x, &y) < 2) { *w = *b = -1; return; }
  *w = locals & 1 ? y : x; *b = locals & 1 ? x : y;
}
static const char *pad_name(int i) { static char s[2][20]; static int k; k ^= 1; sprintf(s[k], "%s %d", pads[i].remote ? "Remote" : "Controller", i + 1); return s[k]; }

// ---------- clocks (as the website's 1.7 chess clocks) ----------
static struct { bool on, per; s32 w, b, inc; u32 at, first; } ck;
#define FIRST_MS 30000
#define MOVE_MS 90000
#define CLAIM_MS 5000
static char game_tc[12];
static bool white(void) { return R->white_to_move(); }
static int mover(void) {                       // the only remote that may move now, or -1: any of them
  int p = vs == V_LOCAL && playing ? seat[white() ? 0 : 1] : -1;
  return p >= 0 && pads[p].on ? p : -1;
}
static bool mine(void) { return vs == V_LOCAL || white() == me_white; }
static void ck_reset(void) {
  int b = 0, i = 0;
  memset(&ck, 0, sizeof ck);
  if (vs != V_ONLINE || !R->timed) return;
  if (sscanf(game_tc, "%d+%d", &b, &i) == 2) { ck.on = true; ck.w = ck.b = b * 1000; ck.inc = i * 1000; }
  else ck.per = true;
  ck.at = now_ms(); ck.first = ck.at + FIRST_MS;
}
static s32 ck_left(bool w) {
  s32 v = w ? ck.w : ck.b;
  if (nhist >= 2 && !over && white() == w) v -= (s32)(now_ms() - ck.at);
  return v;
}
static void ck_moved(bool w) {
  s32 *c = w ? &ck.w : &ck.b;
  u32 n = now_ms();
  if (ck.on) { if (nhist >= 2) *c -= (s32)(n - ck.at); if (*c < 0) *c = 0; *c += ck.inc; }
  ck.at = n; ck.first = n + FIRST_MS;
}
static void ck_fmt(s32 ms, char *s) {
  if (ms < 0) ms = 0;
  if (ms < 20000) { sprintf(s, "%d.%d", (int)(ms / 1000), (int)(ms / 100 % 10)); return; }
  int t = (ms + 999) / 1000;
  if (t >= 3600) sprintf(s, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); else sprintf(s, "%d:%02d", t / 60, t % 60);
}

// ---------- the computer ----------
static struct { lwp_t t; volatile bool run, done, quit, ok; int level; char out[44]; } ai = {.t = LWP_THREAD_NULL};
static void *ai_main(void *p) { ai.ok = R->think(ai.level, gettime(), &ai.quit, ai.out); ai.done = true; return NULL; }
static void ai_stop(void) { if (!ai.run) return; ai.quit = true; LWP_JoinThread(ai.t, NULL); ai.run = false; }
static void ai_go(void) {
  ai_stop();
  ai.quit = ai.done = ai.ok = false; ai.run = true; ai.level = save.level[gi];
  LWP_CreateThread(&ai.t, ai_main, NULL, NULL, 384 * 1024, 40);
}

// ---------- playing ----------
static void finish(int r, const char *w);
static void snap(void) { for (int s = 0; s < 64; s++) before[s] = R->piece(s); }
static void refresh(void) {
  nlegal = R->moves(legal);
  sel = drag = -1; npend = 0;
  // what each side has lost
  static const int full[2][13] = {{0, 8, 2, 2, 2, 1, 1, 8, 2, 2, 2, 1, 1}, {0, 12, 0, 0, 0, 0, 0, 12, 0, 0, 0, 0, 0}};
  int n[13] = {0};
  for (int s = 0; s < 64; s++) n[R->piece(s)]++;
  if (gi) { n[1] += n[2]; n[7] += n[8]; n[2] = n[8] = 0; }
  for (int p = 1; p < 13; p++) { int l = full[gi][p] - n[p]; (p < 7 ? caps_w : caps_b)[p] = l > 0 ? l : 0; }
}
static void start_game(int mode) {
  ai_stop();
  vs = mode; over = R_NONE; nhist = 0; playing = true; card = aborted = false; last.s[0] = 0;
  me_again = opp_again = searching = quit_ask = false;
  slide.t = 1;
  R->reset();
  refresh();
  if (mode == V_ONLINE) {
    me_white = (gameno % 2 == 0) == match.host;       // the host is White first, then the colours swap
    gameno++;
    strcpy(game_tc, R->timed ? (match.host ? match.tc : match.opp_tc) : "");
    elo.line[0] = 0;
    sfx(S_FOUND);
  } else me_white = true;
  flip = !me_white;
  seats(-1, -1); turning = 0; turn_in = 0; nag = 0;
  if (mode == V_LOCAL) { int w, b; seat_plan(&w, &b); seats(w, b); locals++; }
  ck_reset();
}
static void do_move(const BMove *mv, bool send) {
  BMove m = *mv;
  bool w = white();
  if (vs == V_ONLINE) {
    ck_moved(w);
    if (send) {
      json_t *p = json_pack("{s:i,s:s}", "n", nhist, "u", m.s);
      if (ck.on) json_object_set_new(p, "c", json_integer(w ? ck.w : ck.b));
      match_send("mv", p);
    }
  }
  snap();
  slide.from = m.from; slide.to = m.to; slide.pc = before[m.from]; slide.t = 0;
  char nt[44];
  R->note(&m, nt);
  if (nhist < 600) { snprintf(hist[nhist], sizeof hist[0], "%s", nt); strcpy(uci[nhist], m.s); }
  R->play(&m);
  nhist++;
  last = m;
  refresh();
  if (vs == V_ONLINE && nhist == 2 && R->rated) {
    char g[40];
    snprintf(g, sizeof g, "%s:%d", match.key, gameno);
    elo_start(g, match.name, nhist, game_tc);
  }
  const char *y = "";
  int r = R->result(&y);
  sfx(m.cap ? S_TAKE : m.pr ? S_CROWN : S_MOVE);
  if (r) finish(r, y);
  else if (vs == V_CPU && white() != me_white) ai_go();
  else if (vs == V_LOCAL) turn_in = 22;
}
static void send_state(void) {                       // for someone watching on the website
  if (vs != V_ONLINE || !playing || !R->timed) return;
  json_t *mv = json_array(), *o = json_null();
  for (int i = 0; i < nhist && i < 600; i++) json_array_append_new(mv, json_string(uci[i]));
  if (over) o = json_pack("{s:o,s:s}", "w", over == R_DRAW ? json_null() : json_string(over == R_WHITE ? "w" : "b"), "y", why);
  json_t *p = json_pack("{s:i,s:o,s:s,s:s,s:s,s:s,s:o,s:s}", "g", gameno, "mv", mv, "w", me_white ? save.name : match.name, "b", me_white ? match.name : save.name,
                        "wi", me_white ? match.me : match.opp, "bi", me_white ? match.opp : match.me, "o", o, "tc", game_tc);
  if (ck.on) { json_object_set_new(p, "cw", json_integer(ck_left(true))); json_object_set_new(p, "cb", json_integer(ck_left(false))); }
  match_send("st", p);
}
// res: how the server hears about it, when it isn't simply a win, loss or draw
static void finish_as(int r, const char *w, const char *res) {
  if (over) return;
  ai_stop();
  if (ck.on) { s32 a = ck_left(true), b = ck_left(false); ck.w = a < 0 ? 0 : a; ck.b = b < 0 ? 0 : b; }
  over = r; over_at = gFrame; card = true; sel = drag = -1; npend = 0;
  snprintf(why, sizeof why, "%s", w);
  bool won = r == (me_white ? R_WHITE : R_BLACK);
  if (vs == V_ONLINE) {
    aborted = nhist < 2 && !res;
    if (nhist >= 2) { save.online[gi][r == R_DRAW ? 1 : won ? 0 : 2]++; save_write(); }
    if (R->rated) {
      char g[40];
      snprintf(g, sizeof g, "%s:%d", match.key, gameno);
      if (aborted) strcpy(elo.line, "Game aborted: not rated");
      else elo_report(g, match.name, res ? res : r == R_DRAW ? "d" : won ? "w" : "l", nhist, game_tc);
    }
    send_state();
  }
  sfx(vs == V_LOCAL || won ? S_WIN : r == R_DRAW ? S_FOUND : S_LOSE);
}
static void finish(int r, const char *w) { finish_as(r, w, NULL); }
static int side_win(bool w) { return w ? R_WHITE : R_BLACK; }
static void leave_table(void) {
  if (vs == V_ONLINE && playing && !over) {
    match_send("resign", json_pack("{s:i}", "q", 1));
    finish_as(side_win(!me_white), "by leaving the table", "quit");
  }
  match_leave();
  gameno = 0; searching = false;
}
static void to_menu(void) { ai_stop(); leave_table(); playing = card = quit_ask = false; over = R_NONE; nhist = 0; last.s[0] = 0; flip = false; turning = 0; turn_in = 0; me_white = true; slide.t = 1; R->reset(); refresh(); }

static void clocks(void) {
  if (vs != V_ONLINE || over || !playing || !R->timed) return;
  bool w = white(), m = w == me_white;
  s32 left = nhist < 2 && ck.on ? (s32)(ck.first - now_ms()) : ck.on ? ck_left(w) : (s32)(ck.at + MOVE_MS - now_ms());
  if (m && left <= 0) { match_send("resign", json_pack("{s:i}", "t", 1)); finish(side_win(!me_white), "on time"); }
  else if (!m && left <= -CLAIM_MS) finish(side_win(me_white), "on time");        // their screen never said so
}
static void network(void) {
  json_t *p;
  MatchEvent e;
  while ((e = match_update(&p)) != EV_NONE) {
    if (e == EV_MATCHED) { gameno = 0; start_game(V_ONLINE); send_state(); }
    else if (e == EV_LOST) {
      if (playing && vs == V_ONLINE && !over) { finish_as(R_DRAW, "the connection was lost", "left"); aborted = true; }
      return;
    } else if (vs != V_ONLINE || !playing) continue;
    else if (e == EV_LOOK) send_state();
    else if (e == EV_MOVE && !over && white() != me_white && json_integer_value(json_object_get(p, "n")) == nhist) {
      const char *u = json_string_value(json_object_get(p, "u"));
      json_t *c = json_object_get(p, "c");
      bool w = white();
      s32 est = ck.on ? ck_left(w) + ck.inc : 0;
      for (int i = 0; u && i < nlegal; i++) if (!strcmp(legal[i].s, u)) {
        double v = json_is_number(c) ? json_number_value(c) : -1;
        do_move(&legal[i], false);
        // take their clock from the move, but never more than it could be
        if (ck.on && v >= 0) *(w ? &ck.w : &ck.b) = v > est + 2000 ? est + 2000 : (s32)v;
        break;
      }
    } else if (e == EV_RESIGN && !over) {
      bool t = json_number_value(json_object_get(p, "t")) != 0, q = json_number_value(json_object_get(p, "q")) != 0;
      char b[64];
      snprintf(b, sizeof b, "%s %s", match.name, q ? "left the table" : "resigned");
      if (t) finish(side_win(me_white), "on time"); else finish_as(side_win(me_white), b, q ? "left" : NULL);
    } else if (e == EV_LEFT && !over) {
      char b[64];
      snprintf(b, sizeof b, "%s left the table", match.name);
      finish_as(side_win(me_white), b, "left");
    } else if (e == EV_AGAIN) { opp_again = true; if (me_again) { start_game(V_ONLINE); send_state(); } }
  }
}

// ---------- drawing ----------
static float bx, by, sq, px, pw;

static void dbtn_face(float x, float y, float w, float h, const char *s, int style, float g, float a) {    // 0 grey, 1 green, 2 chosen
  gfx_push(0, 0, 1, a);
  if (style == 1) rrect(x, y + 3, w, h, 7, G2, G2);
  Col c = style == 1 ? lerpc(G1, G1_HI, g) : style == 2 ? 0x5a5753ff : lerpc(GREY, 0x53504cff, g);
  rrect(x, y, w, h, 7, c, c);
  float fx = h > 32 ? 19 : 15, tw = text_w(FM, fx, s);
  if (tw > w - 8) fx *= (w - 8) / tw;
  text(FM, fx, x + w / 2, y + h / 2, AC, style == 1 ? WHITE : TXT, s);
  gfx_pop();
}
static bool dbtn(float x, float y, float w, float h, const char *s, int style, bool on) {
  float g = 0;
  bool c = on && ui_hot(x, y, w, h, &g, NULL);
  dbtn_face(x, y, w, h, s, style, g, on ? 1 : .4f);
  if (c) sfx(S_CLICK);
  return c;
}
static void label(float y, const char *s) { text(FM, 12, px + 12, y, AL, MUTED, s); }
static void sq_xy(int s, float *x, float *y) { if (flip) s = 63 - s; *x = bx + (s & 7) * sq; *y = by + (s >> 3) * sq; }

static void player_bar(float y, bool w) {
  bool me = vs == V_LOCAL ? w : w == me_white;
  const char *side = w ? R->white : R->black;
  char name[48], sub[24] = "";
  int st = seat[w ? 0 : 1];
  if (vs == V_LOCAL && playing) me = !over && white() == w;
  if (!playing || vs == V_LOCAL) {
    snprintf(name, sizeof name, "%s", side);
    if (!playing && opp) { int a, b; seat_plan(&a, &b); st = w ? a : b; }
    if (st >= 0 && (playing || opp)) snprintf(sub, sizeof sub, pads[st].on ? "%s" : "%s is off", pad_name(st)); else if (playing) strcpy(sub, w ? "Player 1" : "Player 2");
  }
  else if (me) { snprintf(name, sizeof name, "%s", save.name[0] ? save.name : "You"); if (vs == V_ONLINE && elo.known && R->rated) sprintf(sub, "%d", (int)(elo.r + .5)); }
  else if (vs == V_CPU) { strcpy(name, "Computer"); strcpy(sub, LEVELS[save.level[gi]]); }
  else { snprintf(name, sizeof name, "%s", match.name); if (match.opp_r >= 0) sprintf(sub, "%d", (int)(match.opp_r + .5)); }
  rrect(bx, y, 34, 34, 4, me ? 0x5d7e3aff : 0x4b4847ff, me ? 0x5d7e3aff : 0x4b4847ff);
  Tex *t = &pcs[(gi ? 2 : 6) + (w ? 0 : 6)];
  tex_draw(t, bx + 4, y + 4, 26, 26, WHITE);
  text(FM, 17, bx + 42, y + 10, AL, TXT, name);
  text(FS, 14, bx + 48 + text_w(FM, 17, name), y + 11, AL, MUTED, sub);
  // what they've taken, and how far ahead they are
  static const int val[13] = {0, 1, 3, 3, 5, 9, 0, 1, 3, 3, 5, 9, 0};
  float x = bx + 42;
  int up = 0;
  for (int p = 1; p < 6; p++) up += val[p] * (w ? caps_b[p + 6] - caps_w[p] : caps_w[p] - caps_b[p + 6]);
  for (int p = 1; p < 6; p++) { int q = w ? p + 6 : p, n = w ? caps_b[q] : caps_w[q]; for (int i = 0; i < n; i++) { tex_draw(&pcs[q], x, y + 19, 16, 16, WHITE); x += 9; } if (n) x += 3; }
  if (up > 0) textf(FM, 13, x + 8, y + 27, AL, MUTED, "+%d", up);
  if (ck.on && playing) {
    char c[16];
    s32 v = ck_left(w);
    bool run = !over && white() == w, low = v < 20000;
    ck_fmt(v, c);
    Col f = low && run ? 0xb3322bff : run ? 0xf0efedff : GREY;
    rrect(bx + 8 * sq - 78, y + 2, 78, 30, 5, f, f);
    text(FM, 20, bx + 8 * sq - 39, y + 17, AC, run && !low ? PANEL : TXT, c);
  } else if (ai.run && !me && vs == V_CPU) {
    for (int i = 0; i < 3; i++) circle(bx + 8 * sq - 26 + i * 10, y + 17, 3.2f, alpha(MUTED, .3f + .7f * ((gFrame / 12) % 3 == (u32)i)));
  }
}
static void ring(float cx, float cy, float r, float w, Col c) {
  for (int i = 0; i < 32; i++) {
    float a = i * .19635f, b = a + .19635f, ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
    tri(cx + ca * r, cy + sa * r, cx + cb * r, cy + sb * r, cx + ca * (r - w), cy + sa * (r - w), c);
    tri(cx + cb * r, cy + sb * r, cx + cb * (r - w), cy + sb * (r - w), cx + ca * (r - w), cy + sa * (r - w), c);
  }
}
// the board on its way round: the squares turn, the pieces stay upright
static void quad_turn(float cx, float cy, float x, float y, float w, float h, float k, float c, float s, Col col) {
  float p[4][2];
  for (int i = 0; i < 4; i++) { float a = (x + (i == 1 || i == 2 ? w : 0)) * k, b = (y + (i > 1 ? h : 0)) * k; p[i][0] = cx + a * c - b * s; p[i][1] = cy + a * s + b * c; }
  tri(p[0][0], p[0][1], p[1][0], p[1][1], p[2][0], p[2][1], col);
  tri(p[0][0], p[0][1], p[2][0], p[2][1], p[3][0], p[3][1], col);
}
static void draw_turning(void) {
  float t = turning / 3.14159265f, e = t * t * (3 - 2 * t) * 3.14159265f, c = cosf(e), s = sinf(e), k = 1 / (fabsf(c) + fabsf(s));
  float cx = bx + 4 * sq, cy = by + 4 * sq, h = 4 * sq;
  if (k < .8f) k = .8f;
  if (gi) { quad_turn(cx, cy, -h - 8, -h - 8, 2 * h + 16, 2 * h + 16, k, c, s, 0x8a5524ff); quad_turn(cx, cy, -h - 6.5f, -h - 6.5f, 2 * h + 13, 2 * h + 13, k, c, s, 0xd7a868ff); }
  for (int i = 0; i < 64; i++) {
    int q = flip ? 63 - i : i;
    Col f = ((i >> 3) + (i & 7)) % 2 ? R->dark : R->light;
    if (last.s[0] && (i == last.from || i == last.to)) f = lerpc(f, 0xffff33ff, .42f);
    quad_turn(cx, cy, (q & 7) * sq - h, (q >> 3) * sq - h, sq, sq, k, c, s, f);
  }
  for (int i = 0; i < 64; i++) if (R->piece(i)) {
    int q = flip ? 63 - i : i;
    float a = ((q & 7) + .5f) * sq - h, b = ((q >> 3) + .5f) * sq - h;
    tex_draw(&pcs[R->piece(i)], cx + (a * c - b * s) * k - sq / 2 * k, cy + (a * s + b * c) * k - sq / 2 * k, sq * k, sq * k, WHITE);
  }
  turning -= save.still ? 4 : 3.14159265f / 26;
  if (turning <= 0) { turning = 0; rumble(mover(), 9); }
}
static void draw_board(void) {
  float x, y;
  if (turn_in && slide.t >= 1 && --turn_in == 0 && !over) {
    bool f = !save.no_turn && !white();
    if (f != flip) { flip = f; turning = 3.14159265f; } else rumble(mover(), 9);
  }
  if (turning > 0) { draw_turning(); return; }
  if (gi) {
    ui_shadow(bx - 8, by - 8, 8 * sq + 16, 8 * sq + 16, 5);
    rrect(bx - 8, by - 8, 8 * sq + 16, 8 * sq + 16, 5, 0x8a5524ff, 0x8a5524ff);
    rrect(bx - 6.5f, by - 6.5f, 8 * sq + 13, 8 * sq + 13, 4, 0xd7a868ff, 0xd7a868ff);
  } else ui_shadow(bx, by, 8 * sq, 8 * sq, 4);
  int chk = playing ? R->check_sq() : -1;
  // the board is ready as soon as it's on screen: picking up a piece starts the game, as on the website
  bool ready = !playing && !quit_ask && (!searching || match.st == M_FAILED);
  bool can = ready || (playing && !over && !card && mine() && slide.t >= 1 && !npend && !turn_in);
  int who = mover();
  for (int s = 0; s < 64; s++) {
    sq_xy(s, &x, &y);
    if (can) ui_area(x, y, sq, sq);
    bool l = ((s >> 3) + (s & 7)) % 2 == 0;
    if (gi) tex_draw(&wood[!l], x, y, sq, sq, WHITE); else rect(x, y, sq, sq, l ? R->light : R->dark);
    if (last.s[0] && (s == last.from || s == last.to)) rect(x, y, sq, sq, 0xffff336b);
    if (s == sel) rect(x, y, sq, sq, 0xffff3380);
    if (s == chk) { rect(x, y, sq, sq, 0xe7000050); circle(x + sq / 2, y + sq / 2, sq * .42f, 0xff000090); }
    int vr = flip ? 7 - (s >> 3) : s >> 3, vf = flip ? 7 - (s & 7) : s & 7;
    Col c = l ? R->dark : R->light;
    if (!gi) {
      if (vf == 0) textf(FM, 11, x + 3, y + 8, AL, c, "%d", 8 - (s >> 3));
      if (vr == 7) textf(FM, 11, x + sq - 3, y + sq - 8, AR, c, "%c", 'a' + (s & 7));
    } else if (!l) textf(FM, 9, x + 3, y + 7, AL, alpha(c, .7f), "%d", (s >> 3) * 4 + ((s & 7) >> 1) + 1);
  }
  // checkers: ring the pieces that can take something
  if (gi && can) for (int i = 0; i < nlegal; i++) if (legal[i].cap) { sq_xy(legal[i].from, &x, &y); ring(x + sq / 2, y + sq / 2, sq * .48f, 2.5f, GOLD); }
  for (int s = 0; s < 64; s++) {
    int p = R->piece(s);
    if (!p || (slide.t < 1 && s == slide.to) || s == drag) continue;
    sq_xy(s, &x, &y);
    tex_draw(&pcs[p], x, y, sq, sq, WHITE);
  }
  if (slide.t < 1) {
    float x1, y1, t = 1 - (1 - slide.t) * (1 - slide.t);
    if (before[slide.to]) { sq_xy(slide.to, &x, &y); tex_draw(&pcs[before[slide.to]], x, y, sq, sq, alpha(WHITE, 1 - t)); }
    sq_xy(slide.from, &x, &y); sq_xy(slide.to, &x1, &y1);
    tex_draw(&pcs[slide.pc], x + (x1 - x) * t, y + (y1 - y) * t, sq, sq, WHITE);
    slide.t += .1f;
  }
  // where the chosen piece can go
  if (sel >= 0) for (int i = 0; i < nlegal; i++) if (legal[i].from == sel && (!legal[i].pr || legal[i].pr == 'q')) {
    sq_xy(legal[i].to, &x, &y);
    if (R->piece(legal[i].to)) ring(x + sq / 2, y + sq / 2, sq * .49f, 4.5f, 0x00000038); else circle(x + sq / 2, y + sq / 2, sq * .165f, 0x0000002c);
  }

  int hover = -1, pad = -1;
  if (can && who >= 0) for (int i = 0; i < 4; i++) if (i != who && pads[i].ptr && pads[i].down & B_A && pads[i].x >= bx && pads[i].x < bx + 8 * sq && pads[i].y >= by && pads[i].y < by + 8 * sq) { nag = 100; sfx(S_TICK); }
  if (can) for (int i = 0; i < 4; i++) if ((who < 0 || i == who) && pads[i].ptr && pads[i].x >= bx && pads[i].x < bx + 8 * sq && pads[i].y >= by && pads[i].y < by + 8 * sq) {
    int s = (int)((pads[i].y - by) / sq) * 8 + (int)((pads[i].x - bx) / sq);
    if (flip) s = 63 - s;
    if (hover < 0 || pads[i].down & B_A) { hover = s; pad = i; }
  }
  if (hover >= 0) {
    sq_xy(hover, &x, &y);
    Col w = 0xffffffc0;
    rect(x, y, sq, 3, w); rect(x, y + sq - 3, sq, 3, w); rect(x, y + 3, 3, sq - 6, w); rect(x + sq - 3, y + 3, 3, sq - 6, w);
  }
  static int dpad = -1, dfrom, dheld;
  static float dx0, dy0;
  int drop = -1;
  bool carried = false;
  if (can && hover >= 0 && pads[pad].down & (B_A | (pads[pad].ir ? 0 : B_2))) {
    int p = R->piece(hover);
    if (sel >= 0 && hover != sel) drop = hover;
    bool own = p && (p < 7) == white();
    if (own) {
      bool go = false;
      for (int i = 0; i < nlegal; i++) go |= legal[i].from == sel && legal[i].to == hover;
      if (!go) {
        if (ready) { if (searching) match_leave(); start_game(opp ? V_LOCAL : V_CPU); if (seat[1] == pad) seats(seat[1], seat[0]); }   // picked up white: they're white
        sel = hover; drop = -1; sfx(S_TICK);
        dpad = pad; dfrom = hover; dheld = 0; dx0 = pads[pad].x; dy0 = pads[pad].y;
      }
    }
  } else if (can && dpad >= 0 && sel == dfrom && sel >= 0) {       // holding A carries the piece
    Pad *q = &pads[dpad];
    // a hand always shakes a little when it presses A, so only a longer hold carries
    if (q->held & B_A) { if (++dheld > 12 && fabsf(q->x - dx0) + fabsf(q->y - dy0) > sq * .6f) drag = sel; if (drag >= 0) tex_draw(&pcs[R->piece(drag)], q->x - sq * .55f, q->y - sq * .55f, sq * 1.1f, sq * 1.1f, WHITE); }
    else { if (drag >= 0 && hover >= 0 && hover != drag) { drop = hover; carried = true; } drag = dpad = -1; }
  } else dpad = drag = -1;
  if (can && (who < 0 ? any.down : pads[who].down) & B_B) sel = -1;
  if (drop >= 0) {
    int best = -1;
    npend = 0;
    for (int i = 0; i < nlegal; i++) if (legal[i].from == sel && legal[i].to == drop) {
      if (legal[i].pr) { if (npend < 4) pend[npend++] = legal[i]; }
      else if (best < 0 || strlen(legal[i].s) > strlen(legal[best].s)) best = i;      // two ways to jump there: the longer
    }
    drag = -1;
    if (best >= 0) { BMove m = legal[best]; do_move(&m, true); } else if (!npend && !carried) sel = -1;     // put down in a wrong place: still picked
  }
  if (npend) {                                  // what to promote to
    sq_xy(pend[0].to, &x, &y);
    bool down = y < by + 4 * sq;
    if (!down) y -= 3 * sq;
    ui_shadow(x, y, sq, 4 * sq, 3);
    rrect(x, y, sq, 4 * sq, 3, WHITE, WHITE);
    for (int i = 0; i < npend; i++) {
      float yy = y + (down ? i : 3 - i) * sq, g;
      bool c = ui_hot(x, yy, sq, sq, &g, NULL);
      if (g > .02f) rect(x, yy, sq, sq, alpha(0xffe9a8ff, g));
      tex_draw(&pcs[(int)(strchr(" pnbrqk", pend[i].pr) - " pnbrqk") + (white() ? 0 : 6)], x, yy, sq, sq, WHITE);
      if (c && (who < 0 || pads[who].down & (B_A | B_2))) { BMove m = pend[i]; do_move(&m, true); return; }
    }
    if ((who < 0 ? any.down : pads[who].down) & B_B) { npend = 0; sel = -1; }
  }
}

static void result_card(void) {
  float cx = bx + 4 * sq, cy = by + 4 * sq, t = (gFrame - over_at) / 9.0f - 2;
  if (t < 0) return;
  if (t > 1) t = 1;
  bool won = over == (me_white ? R_WHITE : R_BLACK), rated = vs == V_ONLINE && R->rated;
  rect(bx, by, 8 * sq, 8 * sq, alpha(0x000000ff, .4f * t));
  gfx_push(cx, cy, .9f + .1f * t, t);
  rrect(-138, -94, 276, 188, 10, PANEL, PANEL);
  const char *ti = aborted ? "Game over" : over == R_DRAW ? "Draw" : vs == V_LOCAL ? (over == R_WHITE ? R->white : R->black) : won ? "You won!" : "You lost";
  textf(FM, 27, 0, -66, AC, TXT, vs == V_LOCAL && over != R_DRAW ? "%s wins!" : "%s", ti);
  char b[120];
  bool plain = !strncmp(why, "by ", 3) || !strncmp(why, "on ", 3) || !strncmp(why, "with ", 5);
  int ws = seat[over == R_WHITE ? 0 : 1];
  if (vs == V_LOCAL && over != R_DRAW && plain && ws >= 0) snprintf(b, sizeof b, "%s won %s", pad_name(ws), why);
  else snprintf(b, sizeof b, "%s%s", !plain ? "" : over == R_DRAW ? "Drawn " : vs == V_LOCAL ? "Won " : won ? "You won " : vs == V_CPU ? "The computer won " : "They won ", why);
  text_fit(FS, 17, 0, -32, 250, AC, MUTED, b);
  if (rated) text_fit(FM, 15, 0, -6, 250, AC, elo.down ? 0xe08a80ff : elo.busy ? MUTED : G1_HI, elo.line);
  if (opp_again && !me_again) { char r[48]; snprintf(r, sizeof r, "%s wants a rematch", match.name); text_fit(FS, 14, 0, 12, 250, AC, TXT, r); }
  gfx_pop();
  if (t < 1) return;
  bool live = vs == V_ONLINE && match.st == M_PLAYING && !match.left;
  const char *go = vs != V_ONLINE ? "New game" : live ? (me_again ? "Waiting…" : opp_again ? "Accept rematch" : "Rematch") : "Find a new game";
  if (dbtn(cx - 122, cy + 22, 244, 34, go, 1, !me_again)) {
    if (vs != V_ONLINE) start_game(vs);
    else if (live) { me_again = true; match_send("again", json_object()); if (opp_again) { start_game(V_ONLINE); send_state(); } }
    else { char tc[12]; strcpy(tc, match.tc); to_menu(); searching = true; match_quick(R->base, R->lobby, tc); }
    return;
  }
  if (dbtn(cx - 122, cy + 62, 118, 26, "See board", 0, true)) card = false;
  if (dbtn(cx + 4, cy + 62, 118, 26, "Menu", 0, true)) to_menu();
}

static void panel_play(void) {
  float y = 66;
  // the moves, newest in view
  int rows = (nhist + 1) / 2, show = 9, first = rows > show ? rows - show : 0;
  for (int r = first; r < rows; r++) {
    float yy = y + (r - first) * 24;
    if (r & 1) rect(px, yy, pw, 24, 0xffffff08);
    textf(FS, 15, px + 12, yy + 12, AL, MUTED, "%d.", r + 1);
    for (int k = 0; k < 2; k++) {
      int i = r * 2 + k;
      if (i >= nhist || i >= 600) break;
      float x = px + 46 + k * (pw - 52) / 2, w = text_w(FM, 16, hist[i]);
      if (i == nhist - 1) rrect(x - 5, yy + 2, w + 10, 20, 3, 0x4b4847ff, 0x4b4847ff);
      text(FM, 16, x, yy + 12, AL, TXT, hist[i]);
    }
  }
  if (!nhist) { text(FS, 15, px + pw / 2, 100, AC, MUTED, vs == V_ONLINE ? "Good luck, have fun!" : "Moves show up here"); }
  rect(px, 292, pw, 1, 0xffffff14);
  char s[96];
  bool low = false;
  if (over) snprintf(s, sizeof s, "Game over");
  else if (vs == V_LOCAL) {
    const char *c = white() ? R->white : R->black;
    if (mover() < 0) snprintf(s, sizeof s, "%s to move", c);
    else if (nag > 0) { nag--; low = true; snprintf(s, sizeof s, "It's %s's go!", pad_name(mover())); }
    else snprintf(s, sizeof s, "%s: %s's go", c, pad_name(mover()));
  }
  else if (vs == V_ONLINE && R->timed && (ck.per || nhist < 2)) {
    s32 l = ck.per ? (s32)(ck.at + MOVE_MS - now_ms()) : (s32)(ck.first - now_ms());
    int t = l > 0 ? (l + 999) / 1000 : 0;
    low = t <= 15;
    snprintf(s, sizeof s, "%s · %d:%02d", mine() ? (nhist < 2 && ck.on ? "Your first move" : "Your move") : "Their move", t / 60, t % 60);
  } else snprintf(s, sizeof s, "%s%s", mine() ? "Your move" : vs == V_CPU ? "Thinking…" : "Their move", R->check_sq() >= 0 && mine() ? ": check!" : "");
  text(FM, 17, px + 12, 312, AL, low && mine() ? 0xf08a80ff : mine() && !over ? TXT : MUTED, s);
  rect(px, 332, pw, 1, 0xffffff14);
  float w = (pw - 30) / 2;
  if (vs == V_LOCAL) { if (dbtn(px + 10, 342, w, 32, "Board turns", save.no_turn ? 0 : 2, true)) { save.no_turn ^= 1; save_write(); if (!over) turn_in = 1; sel = -1; } }
  else if (dbtn(px + 10, 342, w, 32, "Flip board", 0, true)) { flip = !flip; sel = -1; }
  if (over) { if (dbtn(px + 20 + w, 342, w, 32, "Result", 0, !card)) card = true; }
  else if (dbtn(px + 20 + w, 342, w, 32, "Resign", 0, nhist > 0 && !card)) quit_ask = true;
  if (dbtn(px + 10, 382, pw - 20, 32, vs == V_ONLINE && !over ? "Leave the table" : "Menu", 0, true)) { if (over || (vs != V_ONLINE && !nhist)) to_menu(); else quit_ask = true; }
}
static void need_account(void) { account_scene_from(gi ? checkers_scene : chess_scene); }
static void panel_menu(void) {
  static bool picked;                            // they chose, so a second remote doesn't
  int p1, p2, here = pads_on(&p1, &p2);
  if (!picked) opp = here > 1;
  float x = px + 10, w = pw - 20, y = 72;
  label(y, "OPPONENT"); y += 10;
  if (dbtn(x, y, w / 2 - 2, 28, "Computer", opp == 0 ? 2 : 0, true)) { opp = 0; picked = true; }
  if (dbtn(x + w / 2 + 2, y, w / 2 - 2, 28, "2 players", opp == 1 ? 2 : 0, true)) { opp = 1; picked = true; }
  y += 36;
  if (!opp) {
    float a = (w - 8) / 3, b = (w - 4) / 2;
    for (int i = 0; i < 5; i++) {
      float xx = i < 3 ? x + i * (a + 4) : x + (i - 3) * (b + 4);
      if (dbtn(xx, y + (i / 3) * 29, i < 3 ? a : b, 25, LEVELS[i], save.level[gi] == i ? 2 : 0, true)) { save.level[gi] = i; save_write(); }
    }
  } else if (here > 1) {
    char b[120];
    seat_plan(&p1, &p2);
    snprintf(b, sizeof b, "%s is %s, %s is %s.%s", pad_name(p1), R->white, pad_name(p2), R->black, save.no_turn ? "" : " The board turns for each go.");
    text_wrap(FS, 15, x + 2, y + 9, w, 19, 3, MUTED, b);
  } else text_wrap(FS, 15, x + 2, y + 9, w, 19, 3, MUTED, "Share this Wii Remote, or turn on another to have one each.");
  y += 64;
  if (dbtn(x, y, w, 36, "New game", 1, true)) start_game(opp ? V_LOCAL : V_CPU);
  text(FS, 15, x + w / 2, y + 48, AC, MUTED, "or just move a piece");
  y += 70;
  rect(px, y, pw, 1, 0xffffff14); y += 15;
  label(y, "PLAY ONLINE");
  if (R->rated && elo.known) textf(FM, 15, px + pw - 12, y, AR, GOLD, "Elo %d%s", (int)(elo.r + .5), elo.rd > 110 ? "?" : "");
  else if (!R->rated && signed_in()) textf(FS, 14, px + pw - 12, y, AR, MUTED, "Won %d  Lost %d", (int)save.online[gi][0], (int)save.online[gi][2]);
  y += 12;
  if (!signed_in()) {
    text_wrap(FS, 15, x + 2, y + 10, w, 20, 3, MUTED, "Play people on the website and on other Wiis. You need your Arcade account.");
    y += 72;
    if (dbtn(x, y, w, 34, "Sign in", 1, true)) need_account();
    return;
  }
  if (R->timed) {
    save.tc = (save.tc % NTC + NTC) % NTC;
    float g;
    bool c = ui_hot(x, y, w, 32, &g, NULL);
    Col f = lerpc(PANEL2, GREY, g);
    rrect(x, y, w, 32, 7, f, f);
    text(FM, 16, x + 10, y + 16, AL, TXT, TC[save.tc].name);
    text(FM, 14, x + w - 8, y + 16, AR, MUTED, "Change");
    if (c) { save.tc = (save.tc + 1) % NTC; save_write(); sfx(S_CLICK); }
    y += 38;
  }
  const char *tc = R->timed ? TC[save.tc].k : "";
  if (dbtn(x, y, w, 34, "Quick match", 1, true)) { searching = true; match_quick(R->base, R->lobby, tc); }
  y += 43;
  if (dbtn(x, y, w / 2 - 3, 28, "Make table", 0, true)) { searching = true; match_create(R->base, tc); }
  if (dbtn(x + w / 2 + 3, y, w / 2 - 3, 28, "Join table", 0, true)) { typing = true; kb_open("Table code", "", 5, KB_CODE); }
}
static void panel_search(void) {
  float cx = px + pw / 2, x = px + 12;
  if (match.st == M_FAILED) {
    text(FM, 19, cx, 110, AC, TXT, "No luck");
    text_wrap(FS, 16, x, 145, pw - 24, 21, 7, MUTED, match.error);
    if (dbtn(px + 10, 372, pw - 20, 36, "OK", 1, true) || any.down & B_B) { match_leave(); searching = false; }
    return;
  }
  ui_spinner(cx, 130, 24, G1);
  const char *t = match.code[0] && match.host ? "Waiting for a friend" : match.st == M_JOINING ? "Connecting…" : match.st == M_SEATING || match.waiting > 1 ? "Found someone!" : match.st == M_TABLE_WAIT ? "Joining…" : "Looking for someone…";
  text(FM, 17, cx, 186, AC, TXT, t);
  if (match.code[0] && match.host) {
    text(FS, 15, cx, 222, AC, MUTED, "Your table code");
    rrect(px + 20, 236, pw - 40, 46, 8, PANEL2, PANEL2);
    text(FM, 30, cx, 259, AC, GOLD, match.code);
    text_wrap(FS, 15, x, 304, pw - 24, 20, 3, MUTED, "They can type it on the website or on another Wii.");
  } else if (match.st == M_QUEUE && match.waiting == 1) text_wrap(FS, 15, x, 222, pw - 24, 20, 5, MUTED, "You're the only one waiting right now. Website players can join you too.");
  if (dbtn(px + 10, 372, pw - 20, 36, "Cancel", 0, true) || any.down & B_B) { match_leave(); searching = false; }
}

static void board_scene(const Rules *r, int which) {
  static int cur = -1;
  static const void *const art[2][13] = {
    {0, pc_chess_wp_bin, pc_chess_wn_bin, pc_chess_wb_bin, pc_chess_wr_bin, pc_chess_wq_bin, pc_chess_wk_bin, pc_chess_bp_bin, pc_chess_bn_bin, pc_chess_bb_bin, pc_chess_br_bin, pc_chess_bq_bin, pc_chess_bk_bin},
    {0, pc_checkers_wp_bin, pc_checkers_wk_bin, 0, 0, 0, 0, pc_checkers_bp_bin, pc_checkers_bk_bin}};
  if (cur != which) {
    cur = which; R = r; gi = which;
    for (int i = 1; i < 13; i++) if (art[which][i]) tex_load(&pcs[i], unz(art[which][i]), 80, 80, T_RGBA8);
    tex_load(&wood[0], unz(wood_light_bin), 64, 64, T_RGB565); tex_load(&wood[1], unz(wood_dark_bin), 64, 64, T_RGB565);
    playing = typing = searching = false; vs = V_CPU; me_white = true;
    to_menu();
  }
  if (signed_in() && R->rated && !elo.known && !elo.busy && gFrame % 600 == 1) elo_fetch();
  match_rating(R->rated && elo.known ? elo.r : -1, elo.rd);
  if (typing) {
    char c[204];
    int k = kb_frame(c);
    if (k) typing = false;
    if (k == 1 && strlen(c) == 5) { snprintf(code, sizeof code, "%.5s", c); searching = true; match_join(R->base, R->timed ? TC[save.tc].k : "", code); }
    return;
  }
  network();
  clocks();
  if (ai.run && ai.done) {
    LWP_JoinThread(ai.t, NULL);
    ai.run = false;
    for (int i = 0; ai.ok && !over && i < nlegal; i++) if (!strcmp(legal[i].s, ai.out)) { BMove m = legal[i]; do_move(&m, false); break; }
  }
  sq = which ? 44 : 46; by = which ? 66 : 58;
  bx = (gW > 700 ? 62 : 24) + (which ? 8 : 0);
  px = (gW > 700 ? 62 : 24) + 368 + (gW > 700 ? 22 : 12);
  pw = gW - px - (gW > 700 ? 50 : 20);
  rect(0, 0, gW, GH, BG);
  ui_block(quit_ask || card);
  player_bar(which ? 20 : by - 38, flip);
  player_bar(by + 8 * sq + (which ? 11 : 4), !flip);
  draw_board();
  ui_block(quit_ask);
  rrect(px, 20, pw, 444, 8, PANEL, PANEL);
  tex_draw(&pcs[gi ? 2 : 2], px + 10, 27, 26, 26, WHITE);
  text(FM, 20, px + 44, 41, AL, TXT, playing && vs == V_ONLINE ? "Online" : R->title);
  rect(px, 60, pw, 1, 0xffffff14);
  if (searching && !playing) panel_search(); else if (playing) panel_play(); else panel_menu();
  if (dbtn(px + 10, 424, pw - 20, 30, "Exit to The Arcade", 0, !searching) || any.down & B_HOME) {
    if (playing && !over && nhist) quit_ask = true; else { to_menu(); cur = -1; scene_go(shop_home); }
  }
  if (card && !quit_ask && over) result_card();
  if (quit_ask) {
    bool on = vs == V_ONLINE;
    int b = ui_dialog(on ? "Give up this game?" : "Stop playing?", on ? "Leaving or resigning loses the game." : "This game will end.", "Keep playing", on ? "Resign" : "End game", on ? "Leave" : NULL);
    if (b == 0 || over || (b == 2 && any.down & B_B)) quit_ask = false;
    else if (b == 1) {
      quit_ask = false;
      if (on) { match_send("resign", json_object()); finish(side_win(!me_white), "by resignation"); }
      else if (vs == V_CPU) finish(side_win(!me_white), "by resignation");
      else to_menu();
    } else if (b == 2) to_menu();
  }
}
void chess_scene(void) { board_scene(&chess_rules, 0); }
void checkers_scene(void) { board_scene(&checkers_rules, 1); }
