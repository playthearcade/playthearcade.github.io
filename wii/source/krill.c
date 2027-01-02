// Krill Dive: the website's daily rarity-trivia game. Seven prompts, 25 seconds each; the rarer the answer, the deeper the
// krill sinks. The day, the leaderboard, everyone's answers and Versus lobbies are the website's own, through the same server.
#include "assets.h"
#include "audio.h"
#include "input.h"
#include "krilldata.h"
#include "net.h"
#include "live.h"
#include "pack.h"
#include "rules.h"
#include "save.h"
#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define C_INK 0xeaf7ffffu
#define C_MUTE 0x9cc3d8ffu
#define C_PANEL 0x041628d0u
#define C_LINE 0xa0dcff38u
#define C_KRILL 0xff7a59ffu
#define C_GOLD 0xffd23fffu
#ifndef KD_FAST                              // (for tests: short rounds)
#define READ_MS 3000
#define ANSWER_MS 25000
#else
#define READ_MS 500
#define ANSWER_MS 7000
#endif
static const Col TIER[5] = {0x9aa7b2ff, 0x3fa9ffff, 0xff4d5eff, 0xb06bffff, 0xffd23fff};
static const char *const TNAME[5] = {"PLANKTON", "SHALLOWS", "REEF", "ABYSS", "TRENCH FIND"}, *const TWHAT[5] = {"Common", "Uncommon", "Rare", "Very niche", "Rarest of all"};
static const struct { int m; const char *name; } ZONE[] = {{0, "Sunlight zone"}, {200, "Twilight zone"}, {1000, "Midnight zone"}, {4000, "Abyssal zone"}, {6000, "Hadal trench"}, {7000, "Perfect dive: the trench floor"}};
enum { HOME, DIVE, RESULTS, BOARD, LOBBY, HOW, XBOARD, PARTY_LOBBY, PARTY, PARTY_END };
static int scr;
static char toast_s[90];
static u32 toast_at;
static void toast(const char *s) { snprintf(toast_s, sizeof toast_s, "%s", s); toast_at = gFrame; }
static const char *zone_at(int m) { const char *z = ""; for (unsigned i = 0; i < sizeof ZONE / sizeof *ZONE; i++) if (m >= ZONE[i].m) z = ZONE[i].name; return z; }
static char *metres(int points) { static char b[8][16]; static int k; char *s = b[k = (k + 1) & 7]; int m = points * 10; if (m >= 1000) sprintf(s, "%d,%03d m", m / 1000, m % 1000); else sprintf(s, "%d m", m); return s; }
static float frnd(void) { return rand() / (RAND_MAX + 1.0f); }
static double rnd(void) { u32 v; rand_bytes(&v, 4); return v / 4294967296.0; }

// ---------- the day, by the server's clock ----------
static int day_now(void) { return (int)(net_now() / 864e5) - 20762; }
static int secs_left(void) { double t = net_now() / 1000; return 86400 - (int)(t - 86400 * floor(t / 86400)); }
static const char *day_label(int d, bool week) {
  static char b[40];
  static const char *const mo[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}, *const wd[] = {"Fri", "Sat", "Sun", "Mon", "Tue", "Wed", "Thu"};
  char s[11];
  kd_date(d, s);
  if (week) sprintf(b, "%s %d %s", wd[(d - 1) % 7], atoi(s + 8), mo[atoi(s + 5) - 1]); else sprintf(b, "%d %s %.4s", atoi(s + 8), mo[atoi(s + 5) - 1], s);
  return b;
}
static bool christmas(void) {
#ifdef KD_XMAS
  return true;
#endif
  char s[11]; kd_date(day_now(), s);
  return !strncmp(s + 5, "12", 2);
}

// ---------- the ocean ----------
enum { FISH, TURTLE, JELLY, WHALE, LANTERN, SQUID, ANGLER, EEL, ISOPOD, GLOW, KRILL };
static const struct { const char *name; s16 x, y, w, h; u8 n, sway; float speed; } ART[] = {       // as tools/krillart.cjs drew them
  {"fish", -18, -8, 32, 16, 5, 1}, {"turtle", -24, -16, 56, 40, 5, 1}, {"jelly", -20, -16, 40, 56, 5, 1}, {"whale", -100, -24, 176, 48, 3, 1}, {"lantern", -16, -8, 28, 16, 6, 0, 3},
  {"squid", -68, -32, 104, 64, 5, 1}, {"angler", -16, -36, 56, 56, 5, 1}, {"eel", -44, -12, 96, 24, 6, 0, 2}, {"isopod", -20, -12, 40, 24, 1, 1}, {"", 0, 0, 0, 0, 1, 1}, {"krill", -30, -16, 68, 32, 8, 0, 14}};
static Tex art[11];
static struct { u8 k; float m, x, ph, s; s8 dir; } cre[84];
static int ncre;
static struct { float x, y, s, v; } snow[90];
static struct { float x, y, r, v; } bub[40];
static struct { float depth, shown, t, x, y, label; bool clear, hidden, low; } sea;
static u32 cre_seed;
static float cre_rnd(void) { cre_seed += 0x6D2B79F5; u32 a = cre_seed, t = (a ^ a >> 15) * (1 | a); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0f; }
static void sea_init(void) {
  static const struct { int a, b; u8 k, n; } kinds[] = {{20, 180, FISH, 14}, {40, 260, TURTLE, 2}, {220, 950, JELLY, 12}, {600, 1200, WHALE, 1}, {1000, 3200, LANTERN, 18}, {1500, 3500, SQUID, 2}, {3000, 5600, ANGLER, 6}, {4200, 6200, EEL, 4}, {6200, 6950, ISOPOD, 5}, {5000, 6900, GLOW, 20}};
  cre_seed = 77; ncre = 0;                     // the same creatures in the same places as on the website
  for (unsigned i = 0; i < sizeof kinds / sizeof *kinds; i++) for (int j = 0; j < kinds[i].n; j++) {
    cre[ncre].k = kinds[i].k; cre[ncre].m = kinds[i].a + cre_rnd() * (kinds[i].b - kinds[i].a);
    cre[ncre].x = cre_rnd(); cre[ncre].ph = cre_rnd() * 6.28f; cre[ncre].s = .7f + cre_rnd() * .6f; cre[ncre].dir = cre_rnd() < .5f ? -1 : 1;
    ncre++;
  }
  for (int i = 0; i < 90; i++) { snow[i].x = frnd(); snow[i].y = frnd(); snow[i].s = frnd() * 1.6f + .6f; snow[i].v = frnd() * .3f + .1f; }
  for (int i = 0; i < 11; i++) if (i != GLOW) pack_tex(&art[i], ART[i].name);
}
static Col sea_colour(float m) {
  static const struct { s16 m; u8 c[3]; } st[] = {{0, {64, 196, 255}}, {120, {22, 120, 196}}, {200, {12, 86, 150}}, {1000, {6, 38, 78}}, {2500, {3, 20, 46}}, {4000, {2, 10, 26}}, {6000, {1, 4, 12}}, {7200, {0, 1, 4}}};
  for (int i = 1; i < 8; i++) if (m <= st[i].m) {
    float k = (m - st[i - 1].m) / (st[i].m - st[i - 1].m);
    u32 c = 0;
    for (int j = 0; j < 3; j++) c = c << 8 | (u8)(st[i - 1].c[j] + (st[i].c[j] - st[i - 1].c[j]) * k + .5f);
    return c << 8 | 255;
  }
  return 0x000104ff;
}
static void krill_at(float x, float y);
// one frame of a strip, turned and mirrored
static void sprite(int k, int f, float x, float y, float sx, float sy, float turn) {
  Tex *t = &art[k];
  float co = cosf(turn), si = sinf(turn), v0 = (float)f / ART[k].n, v1 = (f + 1.0f) / ART[k].n, p[4][2];
  for (int i = 0; i < 4; i++) {
    float px = (ART[k].x + (i == 1 || i == 2 ? ART[k].w : 0)) * sx, py = (ART[k].y + (i > 1 ? ART[k].h : 0)) * sy;
    p[i][0] = x + px * co - py * si; p[i][1] = y + px * si + py * co;
  }
  tex_part(t, p, 0, v0, 1, v1, 0xffffffff);
}
static void ocean(void) {
  const float px = .436f, W = gW, H = GH, dt = 1 / 60.0f;
  sea.t += dt;
  sea.shown += (sea.depth - sea.shown) * dt * 1.8f;
  // the krill swims where no panel is, and the depth is written beside it only while there's room to read it
  sea.x += ((scr == HOME ? .26f : .5f) - sea.x) * .06f; sea.y += ((scr == HOME ? .485f : sea.low ? .72f : .6f) - sea.y) * .06f;
  sea.label += (sea.clear - sea.label) * .12f;
  float ky0 = H * sea.y, top = sea.shown - ky0 / px, t = sea.t;
  for (int i = 0; i < 6; i++) { float a = top + H / px * i / 6, b = top + H / px * (i + 1) / 6; vgrad(0, H * i / 6, W, H / 6 + .5f, sea_colour(a < 0 ? 0 : a), sea_colour(b < 0 ? 0 : b)); }
  float sy = -top * px;
  if (sy > 0) {
    rect(0, 0, W, sy, 0x9fdcffff);
    for (float x = -24 + fmodf(t * 18, 24); x < W + 24; x += 24) for (int k = 0; k < 8; k++) {
      float a = k * .3927f, b = a + .3927f;
      tri(x, sy, x - cosf(a) * 12, sy - sinf(a) * 12, x - cosf(b) * 12, sy - sinf(b) * 12, 0xffffff55);
    }
  }
  if (top < 300) {
    Col c = alpha(0xe8fbffff, .16f * (1 - top / 300) > .16f ? .16f : .16f * (1 - top / 300));
    float y0 = sy > 0 ? sy : 0;
    for (int i = 0; i < 6; i++) { float x0 = W * i / 6 + sinf(t * .3f + i) * 30; tri(x0, y0, x0 + 60, y0, x0 + 180, H, c); tri(x0, y0, x0 + 180, H, x0 + 90, H, c); }
  }
  for (int m = (int)ceilf(top / 100) * 100; m < top + H / px; m += 100) if (m >= 0) {
    bool big = m % 500 == 0;
    rect(0, (m - top) * px, big ? 40 : 26, 1, big ? 0xc8ebff99 : 0xc8ebff40);
    if (big && sea.label > .02f && (m - top) * px > 244) text(FM, 13, 46, (m - top) * px, AL, alpha(0xc8ebffff, .6f * sea.label), metres(m / 10));
  }
  for (int i = 1; i < 6; i++) {
    float y = (ZONE[i].m - top) * px;
    if (y < -20 || y > H + 20) continue;
    for (float x = 0; x < W; x += 14) rect(x, y, 6, 1, 0xa0dcff40);
    if (sea.label > .02f && y > 256) text(FM, 13, W - 30, y - 10, AR, alpha(0xc8ebffff, .55f * sea.label), ZONE[i].name);
  }
  for (int i = 0; i < ncre; i++) {
    int k = cre[i].k;
    float y = (cre[i].m - top) * px, x, span = W + 200;
    if (y < -80 || y > H + 80) continue;
    x = fmodf(fmodf(cre[i].x * W + t * 12 * cre[i].dir * (k == GLOW ? .2f : 1), span) + span, span) - 100;
    if (k == GLOW) { circle(x, y, 2.2f * cre[i].s, alpha(0x6effe6ff, .3f + .3f * sinf(t * 2 + cre[i].ph))); continue; }
    int f = ART[k].sway ? (int)((sinf(t * 1.3f + cre[i].ph) + 1) * .5f * (ART[k].n - 1) + .5f) : (int)((t * ART[k].speed + cre[i].ph) / 6.2831853f * ART[k].n) % ART[k].n;
    sprite(k, f, x, y, cre[i].s * cre[i].dir, cre[i].s, 0);
  }
  float fy = (7000 - top) * px;
  if (fy < H + 40) {
    for (float x = 0; x < W; x += 20) slab(x, x + 20, fy + 14 + sinf(x * .05f) * 8 + sinf(x * .013f) * 14, fy + 14 + sinf((x + 20) * .05f) * 8 + sinf((x + 20) * .013f) * 14, H, 0x0b0b10ff, 0x0b0b10ff);
    text(FM, 15, W / 2, fy + 46, AC, 0xffd23fbf, "TRENCH FLOOR · 7,000 m");
  }
  Col sn = alpha(0xdcf0ffff, .15f + .2f * (top > 800 ? 1 : top < 0 ? 0 : top / 800));
  float off = fmodf(sea.shown * px, H);
  for (int i = 0; i < 90; i++) {
    if ((snow[i].y += snow[i].v * dt * .05f) > 1) snow[i].y -= 1;
    float y = snow[i].y * H - off;
    rect(snow[i].x * W, y < 0 ? y + H : y, snow[i].s, snow[i].s, sn);
  }
  float kx = W * sea.x + sinf(t * .7f) * 18, ky = ky0 + sinf(t * 1.6f) * 6, sink = sea.depth - sea.shown;
  for (int i = 0; i < 40; i++) {
    if (bub[i].r <= 0) { if (sink > 1 && frnd() < .5f) { bub[i].x = kx + 10; bub[i].y = ky - 6; bub[i].r = 1.5f + frnd() * 3; bub[i].v = 30 + frnd() * 30; sink = 0; } continue; }
    bub[i].y -= (bub[i].v + (sea.depth - sea.shown) * px * 1.2f) * dt; bub[i].x += sinf(t * 4 + i) * .4f;
    if (bub[i].y < -10) { bub[i].r = 0; continue; }
    circle(bub[i].x, bub[i].y, bub[i].r, 0xdcf5ff66);
  }
  sink = sea.depth - sea.shown;
  if (top > 900) for (int i = 0; i < 4; i++) circle(kx, ky, 90 - i * 20, 0x78fff008);
  if (!sea.hidden) krill_at(kx, ky);
}
static void krill_at(float x, float y) {
  float s = gW / 420 > 2 ? 2 : gW / 420 < 1.2f ? 1.2f : gW / 420, sink = (sea.depth - sea.shown) / 400;
  sprite(KRILL, (int)(sea.t * 14 / 6.2831853f * 8) % 8, x, y, s, s, (sink > .9f ? .9f : sink < -.5f ? -.5f : sink) + sinf(sea.t) * .05f);
}

// ---------- parts of its look ----------
static void panel(float x, float y, float w, float h) { rrect(x - 1, y - 1, w + 2, h + 2, 17, C_LINE, C_LINE); rrect(x, y, w, h, 16, C_PANEL, C_PANEL); }
static void soft(float x, float y, float w, float h, float r, Col c) { rrect(x, y, w, h, r, c, c); }
static bool btn(float x, float y, float w, float h, const char *s, bool main, bool on) {
  float g = 0;
  bool c = on && ui_hot(x, y, w, h, &g, NULL);
  if (main) {
    rrect(x, y + 4, w, h, 12, alpha(0xb9452cff, on ? 1 : .5f), alpha(0xb9452cff, on ? 1 : .5f));
    rrect(x, y + g * 1.5f, w, h, 12, lerpc(alpha(0xffd9b8ff, on ? 1 : .5f), 0xfff0e2ff, g), lerpc(alpha(C_KRILL, on ? 1 : .5f), 0xff9a80ff, g));
    text_fit(FM, 18, x + w / 2, y + h / 2 + g * 1.5f, w - 14, AC, 0x071a2bff, s);
  } else {
    soft(x - 1, y - 1, w + 2, h + 2, 13, lerpc(C_LINE, 0xeaf7ffc0, g));
    soft(x, y, w, h, 12, lerpc(0x0e2c45f0, 0x1d4a6ff0, g));
    text_fit(FM, 16, x + w / 2, y + h / 2, w - 12, AC, alpha(C_INK, on ? 1 : .45f), s);
  }
  if (c) sfx(S_CLICK);
  return c;
}
static void chip(float x, float y, int tier) { float w = text_w(FM, 11, TNAME[tier]) + 14; soft(x, y - 9, w, 18, 6, TIER[tier]); text(FM, 11, x + w / 2, y, AC, 0x061423ff, TNAME[tier]); }
static void medal(float x, float y, float r, int k) {
  static const Col c[3] = {0xffd23fff, 0xc8d7e6ff, 0xd68c50ff};
  tri(x - r * .8f, y - r * 1.7f, x - r * .1f, y - r * 1.7f, x, y, 0x3fa9ffff); tri(x + r * .8f, y - r * 1.7f, x + r * .1f, y - r * 1.7f, x, y, 0xff4d5eff);
  circle(x, y, r, lerpc(c[k], 0x000000ff, .25f)); circle(x, y, r * .82f, c[k]);
  textf(FM, r * 1.25f, x, y, AC, 0x3a2b10ff, "%d", k + 1);
}
static void crown(float x, float y, float s) {
  rect(x - s, y + s * .35f, s * 2, s * .5f, C_GOLD);
  for (int i = -1; i < 2; i++) tri(x + i * s * .67f - s * .34f, y + s * .4f, x + i * s * .67f + s * .34f, y + s * .4f, x + i * s * (i ? 1 : .67f), y - s * (i ? .5f : .8f), C_GOLD);
}
static bool is_me(const char *n) { return signed_in() && !strcasecmp(n, save.name); }
static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static int num(json_t *o, const char *k) { return (int)json_number_value(json_object_get(o, k)); }

// ---------- the leaderboards ----------
static json_t *board_now, *days, *full[64], *xtop;      // today's; the list of days; each day's in full, by day & 63
static bool full_final[64];
static int board_day, full_day[64], view, online;       // online: 0 not asked yet, 1 yes, -1 couldn't reach it, -2 it isn't letting Wiis in
static u32 board_at;
static void keep(json_t **to, json_t *j) { json_decref(*to); *to = json_incref(j); }
static void got_board(int st, json_t *o, int d) {
  if (st != 200 || !o) return;
  if (d == day_now()) { keep(&board_now, o); board_day = d; } else { keep(&full[d & 63], o); full_day[d & 63] = d; }
}
static void ask_board(int d) {
  char s[11];
  kd_date(d, s);
  if (d == day_now()) board_at = now_ms();
  net_ask("POST", "/kd/lb", false, json_pack("{s:s}", "d", s), got_board, d);
}
static void got_sent(int st, json_t *o, int d) { if ((st == 200 || st == 409) && save.kd.day == d) { save.kd.sent = 1; save_write(); } ask_board(d); }
static void send_score(void) {                 // today's dive, if it hasn't gone yet
  int d = day_now();
  if (!signed_in() || save.kd.day != d || save.kd.sent) { ask_board(d); return; }
  char s[11];
  kd_date(d, s);
  net_ask("POST", "/kd/score", true, json_pack("{s:s,s:i}", "d", s, "s", (int)save.kd.score), got_sent, d);
}
static void got_days(int st, json_t *o, int first) {
  online = st == 200 ? 1 : st == 403 ? -2 : -1;
  if (st == 200 && o) keep(&days, json_object_get(o, "days"));
  if (first && st == 200) send_score();        // now the server's clock is known, so the day is right
}
static void connect_(void) { online = 0; net_ask("POST", "/kd/lb-days", false, json_object(), got_days, 1); }
static json_t *today_list(void) { return board_now && board_day == day_now() ? json_object_get(board_now, "list") : NULL; }
static int find_me(json_t *l) { for (size_t i = 0; i < json_array_size(l); i++) if (is_me(str(json_array_get(l, i), "n"))) return i; return -1; }
static bool dived_today(void) { return save.kd.day == day_now() && save.kd.day > 0; }

// ---------- a dive ----------
typedef struct { int id, a, pts; char name[72], share[56]; } Result;     // a: which answer, -1 none
static struct {
  bool on, daily, vs, xmas;
  int date, ids[KD_ROUNDS], n, i, score, phase;       // phase: 0 read, 1 answer, 2 done
  Result res[KD_ROUNDS];
  u32 t0, shown, wait, all;
  int last_sec, bubble;
  char typed[44], tries[8][44];
  int ntries, shake;
  bool picked;                                        // what's typed is marked: the next letter replaces it
} run;
static Result shown[KD_ROUNDS];                       // what the results page shows
static struct { bool daily, vs, xmas; int date, score, n, gen; } R;
static bool quit_ask;
static void vs_progress(bool done);
static void vs_check(void);
static int pads_here(void);

static void share(Result *r, int c, int n) {
  if (!n) strcpy(r->share, "Not counted (offline)");
  else if (n == 1) strcpy(r->share, "You're the first diver to answer this one");
  else if (c <= 1) sprintf(r->share, "Only you said it, out of %d divers", n);
  else sprintf(r->share, "%d%% of divers said it (%d of %d)", (int)floor(c * 100.0 / n + .5), c, n);
}
static int votes;                                     // which dive a count belongs to: dive number * 16 + prompt
static void got_vote(int st, json_t *o, int tag) {
  int c = st == 200 ? num(o, "c") : 0, n = st == 200 ? num(o, "n") : 0;
  if (run.on && tag >> 4 == votes) share(&run.res[tag & 15], c, n);
  if (R.gen == tag >> 4) share(&shown[tag & 15], c, n);
}
static void vote(const Result *r, int k) {
  net_ask("POST", "/kd/vote", false, json_pack("{s:s,s:s,s:s}", "q", kd_question(r->id), "a", r->name, "id", save.kd.id), got_vote, votes << 4 | k);
}
static void next(void);
static void start_dive(bool daily, const int *ids, bool xmas) {
  memset(&run, 0, sizeof run);
  run.on = true; run.daily = daily; run.vs = ids != NULL; run.xmas = xmas; run.date = day_now(); run.i = -1;
  if (ids) { memcpy(run.ids, ids, sizeof run.ids); run.n = KD_ROUNDS; }
  else run.n = daily ? kd_pick(run.ids, run.date) : kd_pick_random(run.ids, rnd, xmas);
  votes++;
  sea.depth = sea.shown = 0;
  scr = DIVE;
  next();
}
static void show_results(void) { scr = RESULTS; sea.depth = R.score * 10; }
static void finish(void) {
  if (run.daily && !dived_today()) {
    save.kd.streak = save.kd.last == run.date - 1 ? save.kd.streak + 1 : 1;
    save.kd.last = save.kd.day = run.date; save.kd.score = run.score; save.kd.sent = 0;
    for (int i = 0; i < KD_ROUNDS; i++) { save.kd.answer[i] = run.res[i].a; save.kd.pts[i] = run.res[i].pts; }
  }
  if (run.vs) vs_progress(true);
  if (run.xmas) { if (run.score > save.kd.xbest) save.kd.xbest = run.score; save.kd.xplayed++; }
  save.kd.played++; save.kd.total += run.score;
  if (run.score > save.kd.best) save.kd.best = run.score;
  if (!run.daily && !run.xmas && run.score > save.kd.practice) save.kd.practice = run.score;
  save_write();
  memcpy(shown, run.res, sizeof shown);
  R.daily = run.daily; R.vs = run.vs; R.xmas = run.xmas; R.date = run.date; R.score = run.score; R.n = run.n; R.gen = votes;
  run.on = false;
  if (R.daily && R.date == day_now()) send_score();
  show_results();
}
static void show_saved(void) {
  int ids[KD_ROUNDS];
  kd_pick(ids, save.kd.day);
  votes++;
  R.daily = true; R.vs = R.xmas = false; R.date = save.kd.day; R.score = save.kd.score; R.n = KD_ROUNDS; R.gen = votes;
  for (int i = 0; i < KD_ROUNDS; i++) {
    Result *r = &shown[i];
    *r = (Result){.id = ids[i], .a = save.kd.answer[i], .pts = save.kd.pts[i]};
    strcpy(r->share, "Counting divers…");
    // a diver's vote stays put when it's sent again, so this only reads the counts
    if (r->a >= 0 && kd_name(ids[i], r->a, r->name, sizeof r->name)) vote(r, i);
  }
  send_score();
  show_results();
}
static void next(void) {
  if (++run.i >= run.n) { finish(); return; }
  run.phase = 0; run.t0 = now_ms(); run.typed[0] = 0; run.ntries = 0; run.last_sec = 0; run.wait = 0; run.picked = false;
#ifdef TRACE
  SYS_Report("KRILL prompt %d of %d: %d, daily %d, score %d\n", run.i + 1, run.n, run.ids[run.i], run.daily, run.score);
#endif
}
static void submit(void) {
  while (*run.typed && run.typed[strlen(run.typed) - 1] == ' ') run.typed[strlen(run.typed) - 1] = 0;
  if (!*run.typed) return;
  Result *r = &run.res[run.i];
  int pts = 0, a = kd_match(run.ids[run.i], run.typed, r->name, sizeof r->name, &pts);
  if (a < 0) {                                        // not recognised: no penalty, keep going
    bool had = false;
    for (int i = 0; i < run.ntries; i++) had |= !strcasecmp(run.tries[i], run.typed);
    if (!had) { if (run.ntries == 8) { memmove(run.tries, run.tries + 1, sizeof run.tries - sizeof *run.tries); run.ntries--; } strcpy(run.tries[run.ntries++], run.typed); }
    run.picked = true; run.shake = 20;
    pack_sfx("wrong", 200);
    return;
  }
  r->id = run.ids[run.i]; r->a = a; r->pts = pts;
  strcpy(r->share, "Counting divers…");
  run.phase = 2; run.shown = now_ms(); run.score += pts; run.bubble = 15;
  sea.depth = run.score * 10;
  vote(r, run.i);
  char s[8] = "tier0";
  s[4] += kd_tier(pts);
  pack_sfx(s, 210);
  if (run.vs) vs_progress(false);
}
static void time_up(void) {
  run.res[run.i] = (Result){.id = run.ids[run.i], .a = -1};
  run.phase = 2; run.shown = now_ms();
  pack_sfx("timeup", 220);
  if (run.vs) vs_progress(false);
}
static void stop_dive(void) {
  if (run.daily || run.vs) {
    for (int i = run.i + (run.phase == 2); i < run.n; i++) run.res[i] = (Result){.id = run.ids[i], .a = -1};
    finish();
  } else { run.on = false; scr = HOME; }
}

// ---------- versus lobbies ----------
// As the website's: one channel a lobby, 'kd-room-CODE', where everyone says who they are and how deep they've got, and the
// host sends 'start' with the prompts. Hosts put their open lobby on 'kd-lobbies'.
#define VS_MAX 15
typedef struct { char n[20], g[12]; double t; bool host; u8 st; int pts, i; } Diver;        // st: 0 lobby, 1 diving, 2 done
static struct { char code[6], g[12], listed[12], host_name[20]; Chan *ch, *list; bool tracked, making, host, list_ready; double t; u8 st; int pts, i, n; Diver d[24]; u32 joined; } vs;
static struct { char code[6], host[20]; int n; } rooms[12];
static int nrooms;
static void vs_list_open(void) {
  char want[12] = "";
  bool diving = false;
  for (int i = 0; i < vs.n; i++) diving |= vs.d[i].st == 1;
  if (vs.ch && vs.host && vs.n < VS_MAX && !diving) snprintf(want, sizeof want, "%s:%d", vs.code, vs.n);
  if (!vs.list || chan_state(vs.list) != CH_JOINED) { vs.listed[0] = 0; return; }
  if (!strcmp(want, vs.listed)) return;
  strcpy(vs.listed, want);
  chan_send(vs.list, *want ? json_pack("{s:s,s:{s:s,s:s,s:i}}", "t", "track", "p", "code", vs.code, "host", save.name, "n", vs.n > 1 ? vs.n : 1) : json_pack("{s:s}", "t", "untrack"));
}
static void vs_track(void) {
  static const char *const st[] = {"lobby", "diving", "done"};
  if (vs.ch && chan_state(vs.ch) == CH_JOINED)
    chan_send(vs.ch, json_pack("{s:s,s:{s:s,s:f,s:i,s:s,s:s,s:i,s:i}}", "t", "track", "p", "n", save.name, "t", vs.t, "host", vs.host ? 1 : 0, "g", vs.g, "st", st[vs.st], "pts", vs.pts, "i", vs.i));
  vs_list_open();
}
static void vs_leave(void) {
  chan_close(vs.ch);
  vs.ch = NULL; vs.host = vs.tracked = false; vs.n = 0;
  vs_list_open();
}
static void vs_join(const char *code, bool making) {
  vs_leave();
  snprintf(vs.code, sizeof vs.code, "%.4s", code);
  vs.making = vs.host = making; vs.g[0] = 0; vs.st = vs.pts = vs.i = 0; vs.t = floor(net_now()); vs.joined = 0;
  char t[24];
  sprintf(t, "kd-room-%s", vs.code);
  vs.ch = chan_open(t, save.name);
}
static void vs_progress(bool done) { vs.pts = run.score; vs.i = done ? run.n : run.i + 1; vs.st = done ? 2 : 1; vs_track(); }
static int by_time(const void *a, const void *b) { double d = ((const Diver *)a)->t - ((const Diver *)b)->t; return d < 0 ? -1 : d > 0; }
static void vs_people(json_t *state) {
  const char *k;
  json_t *l, *m;
  vs.n = 0;
  json_object_foreach(state, k, l) if ((m = json_array_get(l, 0)) && *str(m, "n") && vs.n < 24) {
    Diver *d = &vs.d[vs.n++];
    *d = (Diver){.t = json_number_value(json_object_get(m, "t")), .host = json_is_true(json_object_get(m, "host")) || num(m, "host"), .pts = num(m, "pts"), .i = num(m, "i")};
    snprintf(d->n, sizeof d->n, "%s", str(m, "n")); snprintf(d->g, sizeof d->g, "%s", str(m, "g"));
    d->st = !strcmp(str(m, "st"), "diving") ? 1 : !strcmp(str(m, "st"), "done") ? 2 : 0;
  }
  qsort(vs.d, vs.n, sizeof *vs.d, by_time);
  vs.host_name[0] = 0;
  int me = -1;
  for (int i = vs.n - 1; i >= 0; i--) { if (vs.d[i].host) strcpy(vs.host_name, vs.d[i].n); if (is_me(vs.d[i].n)) me = i; }
  if (!vs.host_name[0] && vs.n) strcpy(vs.host_name, vs.d[0].n);
  if (is_me(vs.host_name) && !vs.host) { vs.host = true; vs_track(); }          // the host left: the earliest diver takes over
  if (vs.n > VS_MAX && me >= VS_MAX) { vs_leave(); toast("That lobby is full."); return; }
  vs_list_open();
}
static int standings(Diver *out) {
  int n = 0;
  for (int i = 0; i < vs.n; i++) if (vs.g[0] && !strcmp(vs.d[i].g, vs.g) && vs.d[i].st) {
    int k = n++;
    while (k && (out[k - 1].pts < vs.d[i].pts)) { out[k] = out[k - 1]; k--; }
    out[k] = vs.d[i];
  }
  return n;
}
static void vs_update(void) {
  json_t *m;
  if (vs.list) {
    if (chan_state(vs.list) == CH_LOST) { chan_close(vs.list); vs.list = NULL; }
    else if (chan_state(vs.list) == CH_JOINED && !vs.list_ready) { vs.list_ready = true; vs_list_open(); }
    while (vs.list && (m = chan_recv(vs.list))) {
      if (!strcmp(str(m, "t"), "state")) {
        const char *k;
        json_t *l, *o;
        nrooms = 0;
        json_object_foreach(json_object_get(m, "s"), k, l) if ((o = json_array_get(l, 0)) && *str(o, "code") && nrooms < 12) {
          snprintf(rooms[nrooms].code, 6, "%.4s", str(o, "code")); snprintf(rooms[nrooms].host, 20, "%s", str(o, "host")); rooms[nrooms++].n = num(o, "n");
        }
      }
      json_decref(m);
    }
  }
  if (!vs.ch) return;
  if (chan_state(vs.ch) == CH_LOST) {
    int h = chan_http(vs.ch);
    vs_leave();
    toast(h == 403 ? "The Arcade's server isn't letting Wiis in yet." : "Couldn't reach the lobby. Check your connection.");
    return;
  }
  if (chan_state(vs.ch) == CH_JOINED && !vs.tracked) { vs.tracked = true; vs.joined = now_ms(); vs_track(); }
  while (vs.ch && (m = chan_recv(vs.ch))) {
    if (!strcmp(str(m, "t"), "state")) vs_people(json_object_get(m, "s"));
    else if (!strcmp(str(m, "t"), "b") && !strcmp(str(m, "e"), "start") && !run.on) {
      json_t *p = json_object_get(m, "p"), *l = json_object_get(p, "ids");
      int ids[KD_ROUNDS], n = json_array_size(l);
      bool ok = n == KD_ROUNDS;
      for (int i = 0; ok && i < n; i++) { ids[i] = json_integer_value(json_array_get(l, i)); ok = json_is_integer(json_array_get(l, i)) && ids[i] >= 0 && ids[i] < kd_count(); }
      if (ok) { snprintf(vs.g, sizeof vs.g, "%s", str(p, "g")); vs.st = 1; vs.pts = vs.i = 0; vs_track(); start_dive(false, ids, false); sfx(S_FOUND); }
    }
    json_decref(m);
  }
  if (vs.ch && vs.joined && !vs.making && vs.st == 0 && !vs.g[0] && now_ms() - vs.joined > 2500) {
    vs.joined = 0;
    if (vs.n < 2) { char b[60]; sprintf(b, "No lobby with the code %s.", vs.code); vs_leave(); toast(b); }
  }
}
static int vs_behind(char *who) {                      // who hasn't answered this prompt yet
  int n = 0;
  *who = 0;
  for (int i = 0; i < vs.n; i++) if (!is_me(vs.d[i].n) && !strcmp(vs.d[i].g, vs.g) && vs.d[i].st == 1 && vs.d[i].i <= run.i) { if (n < 3) sprintf(who + strlen(who), "%s%s", n ? ", " : "", vs.d[i].n); n++; }
  return vs.ch ? n : 0;
}
static void vs_check(void) {                           // nobody moves on alone: on together, 2.3 s after the last answer, and 45 s at most
  char who[80];
  u32 now = now_ms();
  if (!run.wait) { run.wait = now; run.all = 0; }
  if (vs_behind(who) && now - run.wait < 45000) { run.all = 0; return; }
  if (!run.all) run.all = now;
  if (now - run.all >= 2300 && now - run.shown >= 2300) next();
}

// what divers on this Wii are up to (see below)
typedef struct { bool in, locked, picked, over; int a[KD_ROUNDS], pts[KD_ROUNDS], score, shake, note_t, r, c; char typed[44], note[64], name[KD_ROUNDS][72]; } Mate;
static struct { Mate p[4]; int ids[KD_ROUNDS], i, n, phase, last_sec, order[4]; u32 t0, shown; bool stop; } pt;      // phase: 0 read, 1 answer, 2 the answers

// ---------- screens ----------
static float M;                                       // the margin at the sides
static void strip(float y) {                          // how everyone in this game is doing
  Diver d[24];
  int n = standings(d);
  float w = 0, x;
  char b[24][48];
  for (int i = 0; i < n; i++) { snprintf(b[i], 48, d[i].st == 1 ? "%d. %s %s · %d/7" : "%d. %s %s", i + 1, d[i].n, metres(d[i].pts), d[i].i); w += text_w(FM, 12, b[i]) + 24; }
  x = gW / 2 - w / 2 < M ? M : gW / 2 - w / 2;
  for (int i = 0; i < n && x < gW - M - 60; i++) { float k = text_w(FM, 12, b[i]) + 18; soft(x - 1, y - 10, k + 2, 20, 10, is_me(d[i].n) ? C_KRILL : C_LINE); soft(x, y - 9, k, 18, 9, 0x04162bff); text(FM, 12, x + k / 2, y, AC, C_INK, b[i]); x += k + 6; }
}
static void key(char c) {
  int n = strlen(run.typed);
  if (run.picked) { run.picked = false; n = 0; }
  if (n < 40 && !(c == ' ' && !n)) { run.typed[n] = c; run.typed[n + 1] = 0; }
}
static void keyboard(float y) {
  static const char *const rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-.&"};
  float w = gW - 2 * M > 660 ? 660 : gW - 2 * M, kw = w / 10, kh = 38, x0 = gW / 2 - w / 2, g;
  for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) {
    char s[2] = {rows[r][c], 0};
    float x = x0 + c * kw + 2, yy = y + r * (kh + 3);
    bool hit = ui_hot(x, yy, kw - 4, kh, &g, NULL);
    soft(x, yy, kw - 4, kh, 8, lerpc(0x0b2a44e8, 0xff7a59ff, g));
    text(FM, 21, x + kw / 2 - 2, yy + kh / 2, AC, C_INK, s);
    if (hit) { key(rows[r][c]); sfx(S_TICK); }
  }
  y += 4 * (kh + 3);
  if (btn(x0 + 2, y, kw * 3 - 4, kh, "Delete", false, true) || any.down & B_B) { int n = strlen(run.typed); if (run.picked) run.typed[0] = 0; else if (n) run.typed[n - 1] = 0; run.picked = false; }
  if (btn(x0 + kw * 3 + 2, y, kw * 4 - 4, kh, "Space", false, true) || any.down & B_MINUS) key(' ');
  if (btn(x0 + kw * 7 + 2, y, kw * 3 - 4, kh - 3, "Dive", true, run.typed[0] != 0) || any.down & B_PLUS) submit();
}
static void arc(float cx, float cy, float r, float w, float k, Col c) {
  int n = (int)(40 * k + .999f);
  for (int i = 0; i < n; i++) {
    float a = i / 40.0f, b = (i + 1) / 40.0f > k ? k : (i + 1) / 40.0f;
    a *= 6.2831853f; b *= 6.2831853f;
    float x0 = sinf(a), y0 = -cosf(a), x1 = sinf(b), y1 = -cosf(b);
    tri(cx + x0 * r, cy + y0 * r, cx + x1 * r, cy + y1 * r, cx + x0 * (r - w), cy + y0 * (r - w), c);
    tri(cx + x1 * r, cy + y1 * r, cx + x1 * (r - w), cy + y1 * (r - w), cx + x0 * (r - w), cy + y0 * (r - w), c);
  }
}
static void dive(void) {
  u32 now = now_ms(), el = now - run.t0;
  if (run.phase == 0 && el >= READ_MS) {
    run.phase = 1; run.t0 = now; el = 0;
    pack_sfx("go", 200);
    for (int i = 0; i < 4; i++) if (pads[i].ptr && !pads[i].ir) input_warp(i, gW / 2 - 30, run.vs ? 360 : 350);     // nobody pointing starts from the middle
  }
  float left = run.phase == 0 ? 1 : run.phase == 1 ? 1 - (float)el / ANSWER_MS : 0;
  if (run.phase == 1) {
    int s = (int)ceilf(left * 25);
    if (left <= 0) time_up();
    else if (s <= 5 && s != run.last_sec) { run.last_sec = s; pack_sfx("tick", 200); }
  }
  if (run.phase == 2) {
    if (run.bubble && !--run.bubble) pack_sfx("bubble", 170);
    if (run.vs) vs_check(); else if (now - run.shown > 2300) next();
    if (!run.on) return;
  }
  float w = gW - 2 * M > 700 ? 700 : gW - 2 * M, x = gW / 2 - w / 2, pw = w - 52 - 116;
  if (btn(x, 20, 38, 30, "X", false, true) || any.down & B_HOME) { if (run.daily || run.vs) quit_ask = true; else { stop_dive(); return; } }
  for (int i = 0; i < run.n; i++) {
    float k = pw / run.n;
    Col c = i < run.i ? run.res[i].a >= 0 ? TIER[kd_tier(run.res[i].pts)] : 0xffffff18 : i == run.i ? 0xffffff80 : 0xffffff30;
    soft(x + 50 + i * k, 31, k - 6, 8, 4, c);
  }
  soft(x + w - 104, 20, 104, 30, 10, 0x0e2c45d0);
  text(FM, 19, x + w - 52, 35, AC, C_INK, metres((int)(sea.shown / 10 + .5f)));
  bool ready = run.phase == 0, done = run.phase == 2;
  panel(x, 58, w, 172);
  textf(FM, 13, x + 20, 76, AL, C_MUTE, "PROMPT %d OF %d", run.i + 1, run.n);
  const char *q = kd_question(run.ids[run.i]);
  float qs = text_lines(FM, 27, w - 110, q) > 2 ? 21 : 27;
  text_wrap(FM, qs, x + 20, text_lines(FM, qs, w - 110, q) > 1 ? 100 : 114, w - 110, qs + 3, 3, C_INK, q);
  arc(x + w - 46, 98, 29, 6, 1, 0xffffff20);
  bool low = run.phase == 1 && left <= .2f;
  if (left > 0) arc(x + w - 46, 98, 29, 6, left, low ? 0xff5d6cff : 0x6fe3ffff);
  textf(FM, 21, x + w - 46, 98, AC, low ? 0xff9aa4ff : C_INK, "%d", (int)ceilf(left * 25));
  if (done) {
    const Result *r = &run.res[run.i];
    int t = kd_tier(r->pts);
    float k = (now - run.shown) / 180.0f, y = 158;
    gfx_push(x + w / 2, y + 31, k < 1 ? .9f + .1f * k : 1, k < 1 ? k : 1);
    float a = -w / 2 + 14, cw = w - 28;
    if (r->a < 0) {
      soft(a, -31, cw, 62, 13, 0xffffff18);
      soft(a + 14, -14, 92, 28, 9, 0x55606bff); text(FM, 13, a + 60, 0, AC, 0xffffffff, "TIME'S UP");
      text(FM, 22, a + 122, -10, AL, C_INK, "No answer"); text(FS, 15, a + 122, 13, AL, C_MUTE, "No points for this one");
      text(FM, 26, a + cw - 16, 0, AR, C_INK, "+0");
    } else {
      soft(a, -31, cw, 62, 13, alpha(TIER[t], .22f));
      float pwid = text_w(FM, 13, TNAME[t]) + 20;
      soft(a + 14, -14, pwid, 28, 9, TIER[t]); text(FM, 13, a + 14 + pwid / 2, 0, AC, 0x061423ff, TNAME[t]);
      text_fit(FM, 22, a + pwid + 28, -11, cw - pwid - 130, AL, C_INK, r->name);
      char b[90];
      snprintf(b, sizeof b, "%s · %s", TWHAT[t], r->share);
      text_fit(FS, 15, a + pwid + 28, 13, cw - pwid - 130, AL, C_MUTE, b);
      textf(FM, 27, a + cw - 16, -8, AR, C_INK, "+%d", r->pts); textf(FS, 13, a + cw - 16, 16, AR, C_MUTE, "+%s", metres(r->pts));
    }
    gfx_pop();
    if (run.vs) {
      char who[80], b[130];
      int n = vs_behind(who);
      if (!n) strcpy(b, "Everyone has answered!"); else if (n > 3) sprintf(b, "Waiting for %d divers to answer…", n); else snprintf(b, sizeof b, "Waiting for %s to answer…", who);
      float tw = text_w(FM, 15, b) + 28;
      soft(gW / 2 - tw / 2, 240, tw, 28, 14, 0x04162be0); text(FM, 15, gW / 2, 254, AC, C_INK, b);
      strip(284);
    }
    return;
  }
  float sh = run.shake ? sinf(run.shake * 1.1f) * 7 * run.shake / 20 : 0;
  if (run.shake) run.shake--;
  soft(x + 18 + sh, 154, w - 36, 44, 13, run.phase == 1 ? 0x6fe3ffff : C_LINE); soft(x + 20 + sh, 156, w - 40, 40, 12, 0x03111fff);
  if (ready) {
    text(FM, 13, gW / 2 - 14, 176, AR, C_MUTE, "READ THE PROMPT"); textf(FM, 30, gW / 2 + 6, 176, AL, C_INK, "%d", 3 - (int)(el / 1000) < 1 ? 1 : 3 - (int)(el / 1000));
  } else {
    float tw = text_w(FM, 23, run.typed);
    if (run.picked && *run.typed) rect(x + 32 + sh, 163, tw + 4, 27, 0x3fa9ff70);
    if (*run.typed) text(FM, 23, x + 34 + sh, 176, AL, 0xffffffff, run.typed); else text(FS, 19, x + 34, 176, AL, 0x9cc3d890, "Type your answer…");
    if (gFrame / 25 & 1 && !run.picked) rect(x + 36 + tw + sh, 163, 2, 27, 0x6fe3ffff);
  }
  float tx = x + 20;
  for (int i = run.ntries - 1; i >= 0; i--) { float k = text_w(FS, 14, run.tries[i]); if (tx + k + 16 > x + w - 16) break; soft(tx, 204, k + 16, 20, 7, 0xff4d5e30); text(FS, 14, tx + 8, 214, AL, 0xffb3bbff, run.tries[i]); rect(tx + 7, 214, k + 2, 1, 0xffb3bbff); tx += k + 22; }
  if (run.vs) strip(244);
  if (run.phase == 1) keyboard(run.vs ? 260 : 250);
}

static void podium(json_t *l, float x, float y, float w) {
  static const u8 at[3] = {1, 0, 2};
  static const Col c[3] = {0xffd23f38, 0xc8d7e630, 0xd68c5034};
  for (int i = 0; i < 3; i++) {
    int k = at[i];
    json_t *e = json_array_get(l, k);
    float pw = (w - 12) / 3, px = x + i * (pw + 6), up = k ? 0 : 10;
    soft(px, y - up, pw, 92 + up, 12, e ? c[k] : 0xffffff0c);
    medal(px + pw / 2, y + 26 - up, 13, k);
    text_fit(FM, 16, px + pw / 2, y + 55 - up / 2, pw - 10, AC, e ? is_me(str(e, "n")) ? 0xffb199ff : C_INK : C_MUTE, e ? str(e, "n") : "—");
    if (e) text(FM, 16, px + pw / 2, y + 76, AC, C_INK, metres(num(e, "s")));
  }
}
static float scroll;
static void rows(json_t *l, float x, float y, float w, float h) {          // everyone, first to last
  int n = json_array_size(l);
  float max = n * 31 - h;
  if (max < 0) max = 0;
  for (int i = 0; i < 4; i++) if (pads[i].ir) { if (pads[i].held & B_DOWN) scroll += 7; if (pads[i].held & B_UP) scroll -= 7; } else scroll += pads[i].ry * 8;
  if (any.repeat & B_PLUS) scroll += 155;
  if (any.repeat & B_MINUS) scroll -= 155;
  if (max > 0) { ui_up_down(x + w - 16, y + 18, true, scroll > 0, &scroll, 7); ui_up_down(x + w - 16, y + h - 18, false, scroll < max, &scroll, 7); w -= 42; }
  scroll = scroll > max ? max : scroll < 0 ? 0 : scroll;
  gfx_clip(y, y + h);
  for (int i = (int)(scroll / 31); i < n && i * 31 - scroll < h; i++) {
    json_t *e = json_array_get(l, i);
    float yy = y + i * 31 - scroll;
    bool me = is_me(str(e, "n"));
    if (me) soft(x - 1, yy - 1, w + 2, 30, 9, C_KRILL);
    soft(x, yy, w, 28, 8, me ? 0x12324dff : 0xffffff10);
    textf(FM, 15, x + 32, yy + 14, AR, C_MUTE, "%d", i + 1);
    text_fit(FM, 16, x + 44, yy + 14, w - 140, AL, C_INK, str(e, "n"));
    text(FM, 15, x + w - 10, yy + 14, AR, C_INK, metres(num(e, "s")));
  }
  gfx_clip(0, GH);
}
static const char *why_offline(void) { return online == -2 ? "The Arcade's server isn't letting Wiis in yet, so there's no leaderboard." : "Couldn't reach The Arcade. Check your Internet."; }
static void head(const char *t) { text(FL, 34, M, 40, AL, C_INK, t); }
static bool back(void) { bool b = btn(gW - M - 110, 22, 110, 36, "Back", false, true) || any.down & B_B; if (b && any.down & B_B) sfx(S_BACK); return b; }
static void clock_(float x, float y, Align a, float px) { int s = secs_left(); textf(FM, px, x, y, a, C_GOLD, "%02d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); }
static float dscroll;
static void open_board(void) {
  scr = BOARD; view = 0; scroll = dscroll = 0;
  if (online < 0) { connect_(); return; }
  send_score();
  net_ask("POST", "/kd/lb-days", false, json_object(), got_days, 0);          // the finished days, as the website does each time it's opened
}
static void board(void) {
  int today = day_now(), np = 0, past[64];
  json_t *tops[64];
  for (size_t i = 0; i < json_array_size(days) && np < 64; i++) {
    json_t *o = json_array_get(days, i);
    for (int d = today - 1; d > today - 64 && d > 0; d--) { char s[11]; kd_date(d, s); if (!strcmp(s, str(o, "d")) && num(o, "n")) { int k = np++; while (k && past[k - 1] < d) { past[k] = past[k - 1]; tops[k] = tops[k - 1]; k--; } past[k] = d; tops[k] = o; break; } }
  }
  if (view > np) view = np;
  if (!view && now_ms() - board_at > 30000 && online == 1) ask_board(today);          // the newest day keeps updating
  head("Leaderboard");
  float lw = (gW - 2 * M) * .46f, rx = M + lw + 14, rw = gW - M - rx, tx = M + text_w(FL, 34, "Leaderboard") + 16, tw = (gW - M - 120 - tx) / 2;
  if (tw > 150) tw = 150;
  if (btn(tx, 22, tw - 6, 36, "Today", !view, true)) { view = 0; scroll = 0; }
  if (btn(tx + tw, 22, tw - 6, 36, "Previous days", view > 0, np > 0) && !view) { view = 1; scroll = dscroll = 0; }
  panel(M, 78, lw, 370);
  panel(rx, 78, rw, 370);
  char b[200];
  if (view) {                                   // every earlier day, newest first; the one picked is on the right
    float h = 346, max = np * 58 - h, w = lw - 24;
    if (max < 0) max = 0;
    if (max > 0) { ui_up_down(M + lw - 28, 108, true, dscroll > 0, &dscroll, 9); ui_up_down(M + lw - 28, 418, false, dscroll < max, &dscroll, 9); w -= 42; }
    dscroll = dscroll > max ? max : dscroll < 0 ? 0 : dscroll;
    gfx_clip(90, 90 + h);
    for (int i = 0; i < np; i++) {
      float y = 90 + i * 58 - dscroll, g = 0, x = M + 12;
      if (y < 90 - 30 || y > 90 + h - 24) continue;
      bool hit = ui_hot(x, y, w, 52, &g, NULL), on = view == i + 1;
      if (on) soft(x - 1, y - 1, w + 2, 54, 11, C_KRILL);
      soft(x, y, w, 52, 10, on ? 0x12324dff : lerpc(0xffffff12, 0xffffff30, g));
      json_t *first = json_array_get(json_object_get(tops[i], "top"), 0);
      int n = num(tops[i], "n");
      text(FM, 17, x + 12, y + 17, AL, C_INK, day_label(past[i], true));
      textf(FS, 13.5f, x + w - 10, y + 17, AR, C_MUTE, "#%d · %d %s", past[i], n, n == 1 ? "diver" : "divers");
      medal(x + 20, y + 38, 7, 0);
      text_fit(FM, 14, x + 34, y + 37, w - 120, AL, C_MUTE, str(first, "n")); text(FM, 14, x + w - 10, y + 37, AR, C_INK, metres(num(first, "s")));
      if (hit) { sfx(S_CLICK); view = i + 1; scroll = 0; }
    }
    gfx_clip(0, GH);
    int d = past[view - 1], k = d & 63;
    json_t *l = full_day[k] == d ? json_object_get(full[k], "list") : NULL;
    static int asked;
    static u32 asked_at;
    // a day's board can still change for a while after midnight, then it's final
    bool final_ = net_now() > (d + 20763) * 864e5 + 25 * 60000;
    if (!l ? asked != d || now_ms() - asked_at > 8000 : (!final_ || !full_final[k]) && now_ms() - asked_at > 30000) { asked = d; asked_at = now_ms(); full_final[k] = final_; ask_board(d); }
    int me = find_me(l), n = l ? (int)json_array_size(l) : num(tops[view - 1], "n");
    text(FM, 18, rx + 16, 100, AL, C_INK, day_label(d, true));
    if (me >= 0) sprintf(b, "You were #%d of %d", me + 1, n); else sprintf(b, "Dive #%d · %d %s", d, n, n == 1 ? "diver" : "divers");
    text(FS, 14, rx + rw - 16, 100, AR, me >= 0 ? C_GOLD : C_MUTE, b);
    podium(l ? l : json_object_get(tops[view - 1], "top"), rx + 12, 128, rw - 24);
    if (l) rows(l, rx + 12, 228, rw - 24, 210); else text(FS, 16, rx + rw / 2, 320, AC, C_MUTE, "Loading every diver…");
    if (back()) { view = 0; scr = HOME; }
    return;
  }
  json_t *l = today_list();
  int n = json_array_size(l), me = find_me(l);
  text(FM, 21, M + lw / 2, 101, AC, C_INK, "Today");
  textf(FS, 14, M + lw / 2, 123, AC, C_MUTE, "Dive #%d · %s", today, day_label(today, false));
  podium(l, M + 14, 162, lw - 28);
  text(FS, 15, M + lw / 2 - 6, 286, AR, C_MUTE, "Ends in"); clock_(M + lw / 2 + 2, 286, AL, 18);
  if (!signed_in()) strcpy(b, "Sign in from The Arcade's Settings to put your daily dive on the board.");
  else if (me >= 0) snprintf(b, sizeof b, "You're #%d today with %s. %d %s so far.", me + 1, metres(num(json_array_get(l, me), "s")), n, n == 1 ? "diver" : "divers");
  else if (dived_today()) strcpy(b, "Your dive is on its way to the board.");
  else strcpy(b, "Finish today's dive to get on the board. Practice dives don't count.");
  text_wrap_mid(FS, 16, M + lw / 2, 316, lw - 30, 21, 4, C_MUTE, b);
  text_wrap_mid(FS, 14, M + lw / 2, 414, lw - 30, 18, 2, 0x9cc3d8a0, "Each day ends at midnight UTC.");
  if (n) rows(l, rx + 12, 90, rw - 24, 346);
  else text_wrap_mid(FS, 17, rx + rw / 2, 250, rw - 50, 23, 4, C_MUTE, online < 0 ? why_offline() : l ? "No divers on the board yet today. Be the first!" : "Loading the divers…");
  if (back()) { scr = HOME; }
}
static void got_xtop(int st, json_t *o, int tag) { if (st == 200) keep(&xtop, json_object_get(o, "top")); }
static void xboard(void) {
  static json_t *src, *l;
  if (src != xtop) {                               // "Best 3,400 m" a player, deepest first
    json_decref(l); l = json_array(); src = xtop;
    for (size_t i = 0; i < json_array_size(xtop); i++) {
      json_t *e = json_array_get(xtop, i);
      const char *s = str(e, "s");
      int v = 0;
      while (*s && !(*s >= '0' && *s <= '9')) s++;
      for (; (*s >= '0' && *s <= '9') || *s == ','; s++) if (*s != ',') v = v * 10 + *s - '0';
      if (!v) continue;
      size_t k = 0;
      while (k < json_array_size(l) && num(json_array_get(l, k), "s") >= v / 10) k++;
      json_array_insert_new(l, k, json_pack("{s:s,s:i}", "n", str(e, "n"), "s", v / 10));
    }
  }
  head("Christmas board");
  float w = gW - 2 * M > 560 ? 560 : gW - 2 * M, x = gW / 2 - w / 2;
  panel(x, 78, w, 370);
  podium(l, x + 14, 104, w - 28);
  rows(l, x + 14, 208, w - 28, 228);
  if (!json_array_size(l)) text(FS, 17, gW / 2, 300, AC, C_MUTE, online < 0 ? "Couldn't load the Christmas board." : "Nobody on the Christmas board yet.");
  if (back()) scr = HOME;
}
static void results(void) {
  float lw = (gW - 2 * M) * .42f, rx = M + lw + 14, rw = gW - M - rx, cx = M + lw / 2;
  char b[120];
  if (R.xmas) strcpy(b, "Christmas Challenge"); else if (R.daily) sprintf(b, "Dive #%d · today's prompts", R.date); else if (R.vs) sprintf(b, "Versus dive · lobby %s", vs.code); else strcpy(b, "Practice dive");
  panel(M, 24, lw, 388);
  text(FS, 16, cx, 48, AC, C_MUTE, b);
  text(FL, 50, cx, 88, AC, C_INK, metres(R.score));
  const char *z = zone_at(R.score * 10);
  float zw = text_w(FM, 13, z) + 24;
  if (zw > lw - 12) zw = lw - 12;
  soft(cx - zw / 2, 118, zw, 24, 12, 0xffffff18); text_fit(FM, 13, cx, 130, zw - 10, AC, C_INK, z);
  textf(FS, 15, cx, 160, AC, C_MUTE, "%d of 700 rarity points", R.score);
  float y = 186;
  if (R.vs) {
    Diver d[24];
    int n = standings(d);
    bool all = true;
    for (int i = 0; i < n; i++) all &= d[i].st == 2;
    text(FM, 15, cx, y, AC, C_INK, all ? "Final standings" : "Others are still diving");
    for (int i = 0; i < n && i < 7; i++) {
      float yy = y + 16 + i * 29;
      soft(M + 12, yy, lw - 24, 26, 8, is_me(d[i].n) ? 0xff7a5940 : 0xffffff10);
      if (all && i < 3) medal(M + 28, yy + 15, 8, i); else textf(FM, 14, M + 28, yy + 13, AC, C_MUTE, "%d", i + 1);
      text_fit(FM, 15, M + 44, yy + 13, lw - 150, AL, C_INK, d[i].n);
      if (d[i].st == 1) textf(FM, 13, M + lw - 20, yy + 13, AR, C_MUTE, "%d/7  %s", d[i].i, metres(d[i].pts)); else text(FM, 14, M + lw - 20, yy + 13, AR, C_INK, metres(d[i].pts));
    }
  } else {
    krill_at(cx - 8 + sinf(sea.t * .7f) * 12, 280 + sinf(sea.t * 1.6f) * 5);
    json_t *l = today_list();
    int me = R.daily && R.date == day_now() ? find_me(l) : -1;
    *b = 0;
    if (R.xmas) sprintf(b, "Your Christmas best: %s", metres(save.kd.xbest));
    else if (me >= 0) sprintf(b, "#%d of %d on today's leaderboard", me + 1, (int)json_array_size(l));
    else if (R.daily && !signed_in()) strcpy(b, "Sign in from The Arcade's Settings to put your dive on today's leaderboard.");
    else if (R.daily && online < 0) strcpy(b, "It'll go on the leaderboard when the Wii can reach The Arcade today.");
    if (me >= 0 && me < 3) medal(cx, y + 20, 14, me);
    text_wrap_mid(FM, 16, cx, y + (me >= 0 && me < 3 ? 52 : 12), lw - 30, 20, 3, C_GOLD, b);
    if (btn(M + 16, 316, lw - 32, 38, R.xmas ? "Christmas dive again" : "Practice dive", true, true)) { start_dive(false, NULL, R.xmas); return; }
    if (btn(M + 16, 364, lw - 32, 36, "Leaderboard", false, true)) { if (!R.xmas) open_board(); else { scr = XBOARD; scroll = 0; net_ask("GET", "/acct/top?g=krill-dive-xmas", false, NULL, got_xtop, 0); } return; }
  }
  panel(rx, 24, rw, 388);
  for (int i = 0; i < R.n; i++) {
    const Result *r = &shown[i];
    float yy = 32 + i * 53.5f, tw;
    soft(rx + 8, yy, rw - 16, 50, 10, 0xffffff0d);
    snprintf(b, sizeof b, "%d. %s", i + 1, kd_question(r->id));
    text_fit(FS, 13.5f, rx + 18, yy + 10, rw - 100, AL, C_MUTE, b);
    if (r->a >= 0) {
      int t = kd_tier(r->pts);
      float cw = text_w(FM, 11, TNAME[t]) + 14, room = rw - 96 - cw;
      tw = text_w(FM, 16, r->name);
      text_fit(FM, 16, rx + 18, yy + 26, room, AL, C_INK, r->name);
      chip(rx + 26 + (tw > room ? room : tw), yy + 26, t);
      text_fit(FS, 12.5f, rx + 18, yy + 41, rw - 100, AL, C_MUTE, r->share);
    } else text(FS, 16, rx + 18, yy + 28, AL, C_MUTE, "No answer");
    textf(FM, 20, rx + rw - 20, yy + 19, AR, C_INK, "+%d", r->pts); text(FS, 12, rx + rw - 20, yy + 37, AR, C_MUTE, metres(r->pts));
  }
  if (R.vs && btn(gW / 2 - 200, 422, 190, 36, "Back to the lobby", true, vs.ch != NULL)) { vs.st = 0; vs_track(); scr = LOBBY; }
  if (btn(R.vs ? gW / 2 + 10 : gW / 2 - 80, 422, R.vs ? 190 : 160, 36, "Home", false, true) || any.down & B_B) { scr = HOME; if (R.vs && vs.ch) { vs.st = 0; vs_track(); } }
}
#define HOW_SHORT "Seven prompts, 25 seconds each. Skip the obvious: the rarer your answer, the deeper your krill sinks. 7,000 m is a perfect dive."
static void home(void) {
  float w = (gW - 2 * M - 18) / 2, rx = M + w + 18, lx = M + w / 2;
  sea.depth = 160;
  text(FL, gW > 700 ? 82 : 66, lx, 76, AC, 0x0a3b5cff, "KRILL"); text(FL, gW > 700 ? 82 : 66, lx, 72, AC, 0xffffffff, "KRILL");
  text(FL, gW > 700 ? 82 : 66, lx, 148, AC, 0x0a3b5cff, "DIVE"); text(FL, gW > 700 ? 82 : 66, lx, 144, AC, C_KRILL, "DIVE");
  panel(M, 292, w, 62);
  const struct { const char *l; int v; } st[4] = {{"BEST M", save.kd.best * 10}, {"DIVES", save.kd.played}, {"STREAK", save.kd.streak}, {"AVG M", save.kd.played ? (save.kd.total * 20 + save.kd.played) / (save.kd.played * 2) : 0}};
  for (int i = 0; i < 4; i++) { float x = M + w * (i + .5f) / 4; if (st[i].v > 999) textf(FM, 21, x, 314, AC, C_INK, "%d,%03d", st[i].v / 1000, st[i].v % 1000); else textf(FM, 21, x, 314, AC, C_INK, "%d", st[i].v); text(FS, 12, x, 337, AC, C_MUTE, st[i].l); }
  soft(M, 366, w, 88, 14, 0x04162890);
  text_wrap_mid(FS, 15.5f, lx, 420 - 10 * text_lines(FS, 15.5f, w - 24, HOW_SHORT), w - 24, 20, 4, 0xe2f4ffff, HOW_SHORT);

  bool done = dived_today(), xm = christmas();
  json_t *l = today_list();
  int me = find_me(l);
  bool else_ = !done && me >= 0;                     // already dived today on the website or another Wii
  panel(rx, 24, w, 430);
  float x = rx + 16, bw = w - 32, y = 44;
  text(FM, 20, x, y, AL, C_INK, "Today's dive");
  static bool told;
  if (!told && live_newer("krill-dive")) { told = true; toast("The website's Krill Dive has changed. Look for an app update in Settings."); }
  textf(FS, 14, x + bw, y, AR, C_MUTE, "#%d · %s", day_now(), day_label(day_now(), false));
  y += 20;
  if (done || else_) {
    char b[160];
    int s = done ? save.kd.score : num(json_array_get(l, me), "s");
    snprintf(b, sizeof b, "You reached %s today%s. Come back tomorrow for new prompts!", metres(s), done ? "" : " on another device");
    text_wrap(FS, 14.5f, x, y + 8, bw, 18, 2, C_MUTE, b);
    y += 40;
  }
  if (btn(x, y, bw, 42, done ? "See today's dive" : else_ ? "Dived today already" : "Start today's dive", true, !else_ && (online || net_clock))) { if (done) show_saved(); else start_dive(true, NULL, false); return; }
  y += 54;
  if (btn(x, y, bw, 36, "Practice dive", false, true)) { start_dive(false, NULL, false); return; }
  y += 43;
  if (pads_here() > 1) {                             // a second remote: dive against each other right here
    if (btn(x, y, bw / 2 - 4, 36, "Versus online", false, true)) scr = LOBBY;
    if (btn(x + bw / 2 + 4, y, bw / 2 - 4, 36, "On this Wii", false, true)) { memset(&pt, 0, sizeof pt); scr = PARTY_LOBBY; return; }
  } else if (btn(x, y, bw, 36, "Versus lobby", false, true)) scr = LOBBY;
  y += 43;
  if (xm) {
    if (btn(x, y, bw - 110, 36, "Christmas Challenge", false, true)) { start_dive(false, NULL, true); return; }
    if (btn(x + bw - 104, y, 104, 36, "Board", false, true)) { scr = XBOARD; scroll = 0; net_ask("GET", "/acct/top?g=krill-dive-xmas", false, NULL, got_xtop, 0); }
    y += 43;
  }
  // today's top three: press it for everyone
  float g = 0, bh = 408 - y;
  bool open = ui_hot(x, y, bw, bh, &g, NULL);
  soft(x, y, bw, bh, 12, lerpc(0xffffff12, 0xffffff38, g));
  text(FM, 15, x + 12, y + 16, AL, C_INK, "Leaderboard"); clock_(x + bw - 10, y + 16, AR, 14);
  if (json_array_size(l)) for (int i = 0; i < 5 && 44 + i * 25 < bh - 8; i++) {
    json_t *e = json_array_get(l, i);
    if (!e) break;
    if (i < 3) medal(x + 22, y + 46 + i * 25, 8, i); else textf(FM, 14, x + 22, y + 44 + i * 25, AC, C_MUTE, "%d", i + 1);
    text_fit(FM, 15, x + 38, y + 44 + i * 25, bw - 120, AL, C_INK, str(e, "n")); text(FM, 15, x + bw - 10, y + 44 + i * 25, AR, C_INK, metres(num(e, "s")));
  } else text_wrap(FS, 14, x + 12, y + 42, bw - 24, 18, 3, C_MUTE, online < 0 ? why_offline() : l ? "Nobody on the board yet today. Be the first!" : online ? "Press to see everyone." : "Connecting…");
  if (open) { sfx(S_CLICK); open_board(); }
  if (btn(x, 414, bw / 2 - 4, 30, "How to play", false, true)) scr = HOW;
  if (btn(x + bw / 2 + 4, 414, bw / 2 - 4, 30, "Exit", false, true) || any.down & (B_B | B_HOME)) { vs_leave(); chan_close(vs.list); vs.list = NULL; scene_go(shop_home); }
}
static void how(void) {
  static const char *const li[] = {"Every diver gets the same seven prompts each day, like \"Name a songbird\".", "3 seconds to read each prompt, then 25 seconds to answer.",
    "One shot: the first answer the game recognises is locked in. Ones it doesn't know don't count against you, so keep typing.", "Rarer answers score more. Every point sinks your krill 10 m.",
    "Versus: when the host starts, everyone gets the same seven random prompts, and the deepest dive wins."};
  static const char *const pts[] = {"10", "about 30", "50 to 65", "about 80", "100"};
  head("How to play");
  float w = gW - 2 * M, lw = w * .56f, y = 100, rx = M + lw + 14;
  panel(M, 78, lw, 370);
  for (int i = 0; i < 5; i++) { circle(M + 20, y, 4, C_KRILL); y += text_wrap(FS, 17, M + 34, y, lw - 52, 22, 5, C_INK, li[i]) * 22 + 12; }
  panel(rx, 78, w - lw - 14, 370);
  for (int i = 0; i < 5; i++) { float yy = 106 + i * 50; chip(rx + 16, yy, i); text(FM, 16, rx + w - lw - 30, yy, AR, C_INK, pts[i]); text(FS, 14, rx + 18, yy + 20, AL, C_MUTE, TWHAT[i]); }
  text_wrap(FS, 13.5f, rx + 16, 366, w - lw - 44, 17, 5, C_MUTE, "B deletes, - is a space, + sends your answer. The Nunchuk or + Control Pad moves between keys.");
  if (back()) scr = HOME;
}
static void lobby(void) {
  static bool typing;
  if (typing) {
    char c[204];
    int k = kb_frame(c);
    if (k) typing = false;
    if (k == 1) { if (strlen(c) == 4) vs_join(c, false); else toast("Lobby codes are 4 letters."); }
    return;
  }
  if (!vs.list && signed_in() && online > 0) { char k[20]; strcpy(k, save.name); vs.list = chan_open("kd-lobbies", k); vs.list_ready = false; vs.listed[0] = 0; nrooms = 0; }
  head("Versus");
  float w = gW - 2 * M, lw = w * .5f, rx = M + lw + 14, rw = w - lw - 14;
  panel(M, 78, lw, 370);
  panel(rx, 78, rw, 370);
  if (!vs.ch) {
    text(FM, 20, M + 18, 102, AL, C_INK, "Dive against your friends");
    text_wrap(FS, 15.5f, M + 18, 130, lw - 36, 20, 7, C_MUTE, "Up to 15 divers, on the website or on other Wiis, get the same seven random prompts. Everyone answers each prompt before the next one starts, and the deepest dive wins. Versus dives don't go on the daily leaderboard.");
    bool on = signed_in() && online > 0;
    if (btn(M + 18, 308, lw - 36, 42, "Make a lobby", true, on)) { u8 r[4]; char c[5] = ""; rand_bytes(r, 4); for (int i = 0; i < 4; i++) c[i] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[r[i] % 32]; vs_join(c, true); }
    if (btn(M + 18, 366, lw - 36, 38, "Join with a code", false, on)) { typing = true; kb_open("Lobby code", "", 4, KB_CODE); }
    text_fit(FS, 14, M + lw / 2, 426, lw - 30, AC, C_MUTE, !signed_in() ? "Sign in from The Arcade's Settings first." : online < 0 ? "The Wii can't reach The Arcade right now." : "");
    text(FM, 18, rx + 16, 102, AL, C_INK, "Open lobbies");
    int k = 0;
    for (int i = 0; i < nrooms && k < 6; i++) {
      float y = 122 + k * 52;
      k++;
      soft(rx + 12, y, rw - 24, 46, 10, 0xffffff10);
      text_fit(FM, 16, rx + 24, y + 15, rw - 130, AL, C_INK, rooms[i].host); textf(FS, 13, rx + 24, y + 34, AL, C_MUTE, "%d %s", rooms[i].n, rooms[i].n == 1 ? "diver" : "divers");
      if (btn(rx + rw - 92, y + 7, 70, 32, "Join", false, true)) { vs_join(rooms[i].code, false); break; }
    }
    if (!k) text_wrap_mid(FS, 16, rx + rw / 2, 240, rw - 40, 22, 4, C_MUTE, vs.list && vs.list_ready ? "No open lobbies right now. Make one and share the code!" : on ? "Looking for lobbies…" : "");
  } else {
    bool diving = false, join = vs.tracked && vs.n;
    for (int i = 0; i < vs.n; i++) diving |= vs.d[i].st == 1;
    text(FS, 16, M + lw / 2, 110, AC, C_MUTE, "Lobby code");
    text(FL, 54, M + lw / 2, 156, AC, 0xffb199ff, vs.code);
    char b[140];
    if (!join) strcpy(b, "Connecting…");
    else if (vs.n < 2) strcpy(b, "Share the code. You need at least one more diver to start.");
    else if (diving) strcpy(b, "Waiting for the others to finish their dive.");
    else if (vs.host) sprintf(b, "%d divers ready. Start when everyone's in.", vs.n);
    else snprintf(b, sizeof b, "Waiting for %s to start the dive.", vs.host_name);
    text_wrap_mid(FS, 16, M + lw / 2, 210, lw - 40, 22, 3, C_INK, b);
    if (vs.host && btn(M + 18, 308, lw - 36, 42, "Start the dive", true, join && vs.n > 1 && !diving)) {
      int ids[KD_ROUNDS];
      char g[12];
      json_t *a = json_array();
      kd_pick_random(ids, rnd, false);
      rand_id(g, 8);
      for (int i = 0; i < KD_ROUNDS; i++) json_array_append_new(a, json_integer(ids[i]));
      chan_send(vs.ch, json_pack("{s:s,s:s,s:{s:s,s:o},s:b}", "t", "b", "e", "start", "p", "g", g, "ids", a, "s", 1));
    }
    if (btn(M + 18, 366, lw - 36, 38, "Leave lobby", false, true)) { vs_leave(); return; }
    for (int i = 0; i < vs.n && i < 15; i++) {
      bool two = vs.n > 8;
      float cw = two ? (rw - 30) / 2 : rw - 24, x = rx + 12 + (two ? (i & 1) * (cw + 6) : 0), y = 90 + (two ? i / 2 : i) * 43;
      if (is_me(vs.d[i].n)) soft(x - 1, y - 1, cw + 2, 40, 11, C_KRILL);
      soft(x, y, cw, 38, 10, 0x12324dff);
      if (!strcmp(vs.d[i].n, vs.host_name)) crown(x + 18, y + 18, 8); else circle(x + 18, y + 19, 5, C_KRILL);
      text_fit(FM, 16, x + 34, y + 19, cw - 120, AL, C_INK, vs.d[i].n);
      if (vs.d[i].st == 1) textf(FS, 13, x + cw - 10, y + 19, AR, C_MUTE, "Diving %d/7", vs.d[i].i); else text(FS, 13, x + cw - 10, y + 19, AR, C_MUTE, vs.d[i].st == 2 && !strcmp(vs.d[i].g, vs.g) ? metres(vs.d[i].pts) : "Ready");
    }
  }
  if (back()) scr = HOME;
}

// ---------- two to four divers on this Wii, a remote each ----------
// Only here: each remote has its own part of the screen with its own keys. Everyone gets the same seven prompts at the
// same time. An answer can only be used once in a round, so watching someone else type doesn't help.
static const Col WHO[4] = {0x34beedff, 0xff6f8aff, 0x63d471ff, 0xffc642ff};
static int pads_here(void) { int n = 0; for (int i = 0; i < 4; i++) n += pads[i].on; return n; }
static void badge(float x, float y, float r, int i) { circle(x, y, r, WHO[i]); textf(FM, r * 1.35f, x, y, AC, 0x061423ff, "%d", i + 1); }
static void party_next(void) {
  if (++pt.i >= KD_ROUNDS) {                           // deepest first
    pt.n = 0;
    for (int i = 0; i < 4; i++) if (pt.p[i].in) { int k = pt.n++; while (k && pt.p[pt.order[k - 1]].score < pt.p[i].score) { pt.order[k] = pt.order[k - 1]; k--; } pt.order[k] = i; }
    scr = PARTY_END; sea.depth = pt.p[pt.order[0]].score * 10;
    sfx(S_WIN);
    return;
  }
  pt.phase = 0; pt.t0 = now_ms(); pt.last_sec = 0;
  for (int i = 0; i < 4; i++) { Mate *m = &pt.p[i]; m->locked = m->picked = false; m->typed[0] = 0; m->note_t = 0; m->a[pt.i] = -1; m->pts[pt.i] = 0; m->r = 1; m->c = 4; }
#ifdef TRACE
  SYS_Report("KRILL party %d of 7: %d, scores %d %d %d %d\n", pt.i + 1, pt.ids[pt.i], pt.p[0].score, pt.p[1].score, pt.p[2].score, pt.p[3].score);
#endif
}
static void party_start(void) {
  for (int i = 0; i < 4; i++) { bool in = pt.p[i].in; memset(&pt.p[i], 0, sizeof pt.p[i]); pt.p[i].in = in; }
  kd_pick_random(pt.ids, rnd, false);
  pt.i = -1; pt.stop = false;
  sea.depth = sea.shown = 0;
  scr = PARTY;
  sfx(S_FOUND);
  party_next();
}
static void say(Mate *m, const char *s) { snprintf(m->note, sizeof m->note, "%s", s); m->note_t = 110; }
static void party_submit(int who) {
  Mate *m = &pt.p[who];
  int n = strlen(m->typed), pts = 0;
  while (n && m->typed[n - 1] == ' ') m->typed[--n] = 0;
  if (!n) return;
  int a = kd_match(pt.ids[pt.i], m->typed, m->name[pt.i], sizeof m->name[0], &pts);
  for (int i = 0; i < 4 && a >= 0; i++) if (i != who && pt.p[i].in && pt.p[i].locked && pt.p[i].a[pt.i] == a) { char b[40]; sprintf(b, "Player %d has that one!", i + 1); say(m, b); a = -2; }
  if (a < 0) {
    if (a == -1) say(m, "Not on the list. Try another!");
    m->picked = true; m->shake = 20;
    pack_sfx("wrong", 200); rumble(who, 10);
    return;
  }
  m->a[pt.i] = a; m->pts[pt.i] = pts; m->locked = true; m->note_t = 0;
  sfx(S_FOUND); rumble(who, 5);
}
static void party_key(Mate *m, char c) { int n = strlen(m->typed); if (m->picked) { m->picked = false; n = 0; } if (n < 32 && !(c == ' ' && !n)) { m->typed[n] = c; m->typed[n + 1] = 0; } }
static void party_keys(int who, float x, float y, float w, float h) {
  static const char *const rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-.&"};
  Mate *m = &pt.p[who];
  static Pad still;                                    // while it asks whether to stop, nobody types
  Pad *p = pt.stop ? &still : &pads[who];
  float kw = w / 10, kh = h / 5, px = kh > 30 ? 20 : 16;
  u32 d = p->repeat;
  bool over = false;
  if (p->ptr && p->x >= x && p->x < x + w && p->y >= y && p->y < y + h) { m->c = (int)((p->x - x) / kw); m->r = (int)((p->y - y) / kh); over = true; }       // pointing at a key
  else if (!p->ir && d & (B_UP | B_DOWN | B_LEFT | B_RIGHT)) {                     // or moving to it with the + Control Pad
    int step = m->r == 4 ? (m->c < 3 ? 3 - m->c : m->c < 7 ? 7 - m->c : 1) : 1, back = m->r == 4 ? (m->c < 3 ? 1 : m->c < 7 ? m->c - 1 : m->c - 4) : 1;
    if (d & B_RIGHT) m->c = m->c + step > 9 ? (m->r == 4 ? 9 : 0) : m->c + step;
    if (d & B_LEFT) m->c = m->c - back < 0 ? (m->r == 4 ? 0 : 9) : m->c - back;
    if (d & B_DOWN && m->r < 4) m->r++;
    if (d & B_UP && m->r) m->r--;
  }
  if (!p->ir) over = true;
  if (m->over != over || !over) m->over = over;
  int group = m->c < 3 ? 0 : m->c < 7 ? 1 : 2;
  for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) {
    bool on = over && m->r == r && m->c == c;
    char s[2] = {rows[r][c], 0};
    soft(x + c * kw + 1.5f, y + r * kh + 1.5f, kw - 3, kh - 3, 6, on ? WHO[who] : 0x0b2a44e8);
    text(FM, px, x + c * kw + kw / 2, y + r * kh + kh / 2, AC, on ? 0x061423ff : C_INK, s);
  }
  static const struct { const char *s; int c, n; } wide[3] = {{"Delete", 0, 3}, {"Space", 3, 4}, {"Dive", 7, 3}};
  for (int i = 0; i < 3; i++) {
    bool on = over && m->r == 4 && group == i;
    soft(x + wide[i].c * kw + 1.5f, y + 4 * kh + 1.5f, wide[i].n * kw - 3, kh - 3, 6, on ? WHO[who] : i == 2 && *m->typed ? C_KRILL : 0x0e2c45f0);
    text(FM, px - 2, x + (wide[i].c + wide[i].n / 2.0f) * kw, y + 4.5f * kh, AC, on || (i == 2 && *m->typed) ? 0x061423ff : C_INK, wide[i].s);
  }
  bool hit = over && p->down & (B_A | (p->ir ? 0 : B_2));
  if (hit && m->r < 4) { party_key(m, rows[m->r][m->c]); sfx(S_TICK); }
  if (p->down & B_B || (hit && m->r == 4 && group == 0)) { int n = strlen(m->typed); if (m->picked) m->typed[0] = 0; else if (n) m->typed[n - 1] = 0; m->picked = false; sfx(S_TICK); }
  if (p->down & B_MINUS || (hit && m->r == 4 && group == 1)) party_key(m, ' ');
  if (p->down & B_PLUS || (hit && m->r == 4 && group == 2)) party_submit(who);
}
static void party_cell(int who, float x, float y, float w, float h, bool big) {
  Mate *m = &pt.p[who];
  float hy = big ? 20 : 14, fy = big ? 38 : 27, fh = big ? 38 : 25, ky = fy + fh + (big ? 10 : 5), in = big ? 12 : 8;
  soft(x - 2, y - 2, w + 4, h + 4, 13, alpha(WHO[who], m->locked && pt.phase == 1 ? 1 : .6f));
  soft(x, y, w, h, 12, 0x061a30f4);
  badge(x + in + (big ? 11 : 9), y + hy, big ? 11 : 9, who);
  textf(FM, big ? 17 : 14, x + in + (big ? 30 : 24), y + hy, AL, pads[who].on ? C_INK : C_MUTE, pads[who].on ? "Player %d" : "Player %d is disconnected", who + 1);
  text(FM, big ? 19 : 15, x + w - in, y + hy, AR, C_INK, metres(m->score));
  float cx = x + w / 2, cy = y + (fy + h) / 2;
  if (pt.phase == 2) {                          // how they did
    int a = m->a[pt.i], pts = m->pts[pt.i], t = kd_tier(pts);
    float k = (now_ms() - pt.shown) / 220.0f, u = big ? 1.25f : .92f;
    if (k > 1) k = 1;
    gfx_push(cx, cy, u * (.85f + .15f * k), k);
    if (a < 0) { text(FM, 24, 0, -12, AC, C_INK, "No answer"); text(FS, 16, 0, 18, AC, C_MUTE, "No points for this one"); }
    else {
      float cw = text_w(FM, 13, TNAME[t]) + 20;
      soft(-cw / 2, -62, cw, 26, 9, TIER[t]); text(FM, 13, 0, -49, AC, 0x061423ff, TNAME[t]);
      text_fit(FM, 27, 0, -14, w / u - 24, AC, C_INK, m->name[pt.i]);
      textf(FM, 25, 0, 22, AC, lerpc(TIER[t], WHITE, .35f), "+%d", pts);
      textf(FS, 15, 0, 48, AC, C_MUTE, "+%s · %s", metres(pts), TWHAT[t]);
    }
    gfx_pop();
    return;
  }
  if (m->locked) {
    text(FM, big ? 26 : 20, cx, cy - 12, AC, lerpc(WHO[who], WHITE, .4f), "Locked in!");
    text_fit(FS, big ? 18 : 15, cx, cy + (big ? 20 : 14), w - 24, AC, C_MUTE, m->name[pt.i]);
    return;
  }
  float sh = m->shake ? sinf(m->shake * 1.1f) * 6 * m->shake / 20 : 0, px = big ? 20 : 16;
  if (m->shake) m->shake--;
  soft(x + in - 1.5f + sh, y + fy - 1.5f, w - 2 * in + 3, fh + 3, 9, pt.phase == 1 ? WHO[who] : C_LINE); soft(x + in + sh, y + fy, w - 2 * in, fh, 8, 0x03111fff);
  if (pt.phase == 0) { text(FM, px, cx, y + fy + fh / 2, AC, C_MUTE, "Read the prompt…"); return; }
  float tw = text_w(FM, px, m->typed);
  if (m->note_t) { m->note_t--; text_fit(FS, px - 3, x + w - in - 8 + sh, y + fy + fh / 2, w - 2 * in - 30 - (tw < 90 ? tw : 90), AR, 0xffb3bbff, m->note); }
  if (m->picked && *m->typed) rect(x + in + 8 + sh, y + fy + 4, tw + 4, fh - 8, 0x3fa9ff70);
  if (*m->typed) text_fit(FM, px, x + in + 10 + sh, y + fy + fh / 2, w - 2 * in - 20, AL, WHITE, m->typed); else if (!m->note_t) text(FS, px - 2, x + in + 10, y + fy + fh / 2, AL, 0x9cc3d890, "Type your answer…");
  if (gFrame / 25 & 1 && !m->picked) rect(x + in + 12 + tw + sh, y + fy + 5, 2, fh - 10, WHO[who]);
  party_keys(who, x + in - 2, y + ky, w - 2 * in + 4, h - ky - (big ? 8 : 4));
}
static void party(void) {
  u32 now = now_ms(), el = now - pt.t0;
  ui_nav(false);
  if (pt.stop) pt.t0 += 17, pt.shown += 17;            // the clock waits while it asks
  int n = 0, left_to_go = 0, best = 0;
  for (int i = 0; i < 4; i++) if (pt.p[i].in) { n++; left_to_go += !pt.p[i].locked && pads[i].on; if (pt.p[i].score > best) best = pt.p[i].score; }
  if (pt.phase == 0 && el >= READ_MS) { pt.phase = 1; pt.t0 = now; el = 0; pack_sfx("go", 200); }
  float left = pt.phase == 0 ? 1 : pt.phase == 1 ? 1 - (float)el / ANSWER_MS : 0;
  if (pt.phase == 1) {
    int s = (int)ceilf(left * 25);
    if (left > 0 && s <= 5 && s != pt.last_sec) { pt.last_sec = s; pack_sfx("tick", 200); }
    if (left <= 0 || !left_to_go) {                    // everyone's in, or the time's up: now they all see
      int top = 0;
      pt.phase = 2; pt.shown = now; best = 0;
      for (int i = 0; i < 4; i++) if (pt.p[i].in) { pt.p[i].score += pt.p[i].pts[pt.i]; if (pt.p[i].pts[pt.i] > top) top = pt.p[i].pts[pt.i]; if (pt.p[i].score > best) best = pt.p[i].score; }
      char s[8] = "tier0";
      s[4] += kd_tier(top);
      pack_sfx(top ? s : "timeup", 210);
    }
  }
  sea.depth = best * 10;
  if (pt.phase == 2 && now - pt.shown > 4200) { party_next(); if (scr != PARTY) return; left = 1; }
  float w = gW - 2 * M, y = 18, h = 82;
  panel(M, y, w, h);
  textf(FM, 12, M + 18, y + 16, AL, C_MUTE, "PROMPT %d OF %d", pt.i + 1, KD_ROUNDS);
  const char *q = kd_question(pt.ids[pt.i]);
  float qs = text_lines(FM, 24, w - 96, q) > 1 ? 19 : 24;
  text_wrap(FM, qs, M + 18, qs < 20 ? y + 37 : y + 48, w - 96, qs + 3, 2, C_INK, q);
  arc(M + w - 42, y + 41, 27, 6, 1, 0xffffff20);
  bool low = pt.phase == 1 && left <= .2f;
  if (left > 0) arc(M + w - 42, y + 41, 27, 6, left, low ? 0xff5d6cff : 0x6fe3ffff);
  textf(FM, 20, M + w - 42, y + 41, AC, low ? 0xff9aa4ff : C_INK, "%d", (int)ceilf(left * 25));
  float cw = (w - 12) / 2, top = 110, ch = n > 2 ? 171 : 352;
  int k = 0;
  for (int i = 0; i < 4; i++) if (pt.p[i].in) { party_cell(i, M + (k & 1) * (cw + 12), top + (k >> 1) * (ch + 10), cw, ch, n < 3); k++; }
  if (n == 3) {                                         // the spare corner: who's ahead
    float x = M + cw + 12, yy = top + ch + 10;
    soft(x, yy, cw, ch, 12, 0x061a30c0);
    text(FM, 15, x + cw / 2, yy + 20, AC, C_MUTE, "Deepest so far");
    int o[4], c = 0;
    for (int i = 0; i < 4; i++) if (pt.p[i].in) { int j = c++; while (j && pt.p[o[j - 1]].score < pt.p[i].score) { o[j] = o[j - 1]; j--; } o[j] = i; }
    for (int i = 0; i < c; i++) { float ry = yy + 54 + i * 40; badge(x + 30, ry, 12, o[i]); textf(FM, 17, x + 52, ry, AL, C_INK, "Player %d", o[i] + 1); text(FM, 18, x + cw - 18, ry, AR, C_INK, metres(pt.p[o[i]].score)); }
  }
  if (any.down & B_HOME) pt.stop = true;
}
static void party_lobby(void) {
  head("On this Wii");
  float w = gW - 2 * M, cw = (w - 36) / 4;
  panel(M, 72, w, 74);
  text_wrap_mid(FS, 15, gW / 2, 90, w - 30, 19, 3, C_INK, "Two to four divers, a Wii Remote each. Everyone gets the same seven prompts and types on their own part of the screen. Rare answers sink deeper, and nobody can use an answer someone else has taken.");
  int n = 0, tap = 0;
  for (int i = 0; i < 4; i++) {
    float x = M + i * (cw + 12), y = 158;
    Mate *m = &pt.p[i];
    if (!pads[i].on) m->in = false;
    soft(x - 2, y - 2, cw + 4, 194, 16, m->in ? WHO[i] : C_LINE); soft(x, y, cw, 190, 14, m->in ? 0x0e3350ff : 0x061a30e0);
    gfx_push(0, 0, 1, pads[i].on ? 1 : .35f);
    badge(x + cw / 2, y + 58, 30, i);
    textf(FM, 18, x + cw / 2, y + 114, AC, C_INK, "Player %d", i + 1);
    text_fit(FM, 15, x + cw / 2, y + 146, cw - 12, AC, m->in ? 0x8cf0a0ff : C_MUTE, !pads[i].on ? "No remote" : m->in ? "Ready!" : "Press A to join");
    gfx_pop();
    n += m->in;
  }
  ui_first();
  bool go = btn(gW / 2 - 130, 382, 260, 46, n < 2 ? "Waiting for two divers…" : "Start the dive", true, n > 1);
  if (back()) { scr = HOME; return; }
  if (go || (n > 1 && any.down & B_PLUS)) { party_start(); return; }
  for (int i = 0; i < 4; i++) if (pads[i].down & (B_A | B_2) && !(ui_over(gW / 2 - 130, 382, 260, 46) >> i & 1 && n > 1)) { pt.p[i].in ^= 1; tap++; }
  if (tap) sfx(S_CLICK);
}
static void fit_cut(float px, float x, float y, float w, Col c, const char *s) {       // smaller if it has to be, then cut short
  char b[76];
  snprintf(b, sizeof b, "%s", s);
  int n = strlen(b);
  while (n > 3 && text_w(FM, px, b) > w / .8f) { do b[--n] = 0; while (n > 3 && ((b[n - 1] & 0xc0) == 0x80 || b[n - 1] == ' ')); if (text_w(FM, px, b) <= w / .8f - px) { strcpy(b + n, "…"); break; } }
  text_fit(FM, px, x, y, w, AL, c, b);
}
static void party_end(void) {
  float lw = (gW - 2 * M) * (pt.n > 2 ? .36f : .42f), rx = M + lw + 14, rw = gW - M - rx;
  int win = pt.order[0];
  bool tie = pt.p[pt.order[1]].score == pt.p[win].score;
  char b[40];
  panel(M, 24, lw, 430);
  if (tie) strcpy(b, "It's a tie!"); else sprintf(b, "Player %d wins!", win + 1);
  if (!tie) badge(M + lw / 2, 62, 22, win);
  text_fit(FL, 34, M + lw / 2, tie ? 76 : 110, lw - 30, AC, C_INK, b);
  for (int i = 0; i < pt.n; i++) {
    int p = pt.order[i], place = i;
    while (place && pt.p[pt.order[place - 1]].score == pt.p[p].score) place--;
    float y = 142 + i * 46;
    soft(M + 14, y, lw - 28, 40, 10, place ? 0xffffff10 : 0xffd23f30);
    if (place < 3) medal(M + 32, y + 23, 9, place); else textf(FM, 16, M + 32, y + 20, AC, C_MUTE, "%d", place + 1);
    badge(M + 56, y + 20, 9, p);
    textf(FM, 15, M + 70, y + 20, AL, C_INK, "Player %d", p + 1); text(FM, 16, M + lw - 22, y + 20, AR, C_INK, metres(pt.p[p].score));
  }
  ui_first();
  if (btn(M + 16, 346, lw - 32, 42, "Dive again", true, true) || any.down & B_PLUS) { scr = PARTY_LOBBY; return; }
  if (btn(M + 16, 398, lw - 32, 38, "Home", false, true) || any.down & (B_B | B_HOME)) scr = HOME;
  panel(rx, 24, rw, 430);
  for (int i = 0; i < KD_ROUNDS; i++) {                // what everyone said
    float y = 32 + i * 59.5f, cw = (rw - 24) / pt.n;
    soft(rx + 8, y, rw - 16, 56, 10, 0xffffff0d);
    char q[200];
    snprintf(q, sizeof q, "%d. %s", i + 1, kd_question(pt.ids[i]));
    text_fit(FS, 13.5f, rx + 16, y + 12, rw - 32, AL, C_MUTE, q);
    for (int k = 0; k < pt.n; k++) {
      int p = 0;
      for (int j = 0, c = 0; j < 4; j++) if (pt.p[j].in && c++ == k) p = j;
      float x = rx + 12 + k * cw;
      bool no = pt.p[p].a[i] < 0;
      badge(x + 9, y + 37, 7, p);
      fit_cut(14, x + 20, y + 32, cw - 24, no ? C_MUTE : C_INK, no ? pt.n > 2 ? "—" : "No answer" : pt.p[p].name[i]);
      textf(FM, 12, x + 20, y + 47, AL, no ? C_MUTE : lerpc(TIER[kd_tier(pt.p[p].pts[i])], WHITE, .25f), "+%d", pt.p[p].pts[i]);
    }
  }
}

void krill_scene(void) {
  static bool open;
  if (!pack_use(pack_krill_bin)) { rect(0, 0, gW, GH, 0x021526ff); ui_spinner(gW / 2, GH / 2, 26, C_KRILL); open = false; return; }
  if (!open) {
    open = true;
    kd_open(pack_data("prompts", NULL));
    sea_init();
    sea.shown = sea.depth = 160; sea.x = .26f; sea.y = .485f; sea.label = 0;
    scr = HOME; run.on = quit_ask = false;
    if (!save.kd.id[0]) { rand_id(save.kd.id, 10); save_write(); }
    connect_();
  }
  M = gW > 700 ? 54 : 30;
  static int day;
  if (day != day_now()) { if (day && online == 1) { ask_board(day_now()); net_ask("POST", "/kd/lb-days", false, json_object(), got_days, 0); } day = day_now(); }     // midnight
  vs_update();
  ui_nav(true);
  sea.clear = scr == DIVE && run.phase == 2;
  sea.low = run.on && run.vs;
  sea.hidden = scr == RESULTS ? !R.vs : scr != HOME && scr != DIVE;      // it's drawn in the panel on the results
  if (scr != HOME && scr != DIVE && scr != RESULTS && scr != PARTY && scr != PARTY_END) sea.depth = 500;      // and the titles are white, so not on the sky
  ocean();
  if (run.on && scr != DIVE) scr = DIVE;
  ui_block(quit_ask || pt.stop);
  switch (scr) { case HOME: home(); break; case DIVE: dive(); break; case RESULTS: results(); break; case BOARD: board(); break; case LOBBY: lobby(); break; case HOW: how(); break; case PARTY_LOBBY: party_lobby(); break; case PARTY: party(); break; case PARTY_END: party_end(); break; default: xboard(); }
  if (quit_ask) {
    if (!run.on) quit_ask = false;
    else {
      int b = ui_dialog("Stop diving?", run.vs ? "Your depth so far counts in the lobby." : "Today's dive will count with the answers you have so far.", "Keep diving", "Stop", NULL);
      if (b == 0) quit_ask = false;
      if (b == 1) { quit_ask = false; if (!(any.down & B_B)) stop_dive(); }
    }
  }
  if (pt.stop) {
    ui_nav(true);
    int b = scr == PARTY ? ui_dialog("Stop diving?", "This dive will end for everyone.", "Keep diving", "Stop", NULL) : 0;
    if (b >= 0) { pt.stop = false; if (b == 1 && !(any.down & B_B)) scr = HOME; }
  }
  if (toast_s[0]) {
    u32 a = gFrame - toast_at;
    if (a > 150) toast_s[0] = 0;
    else { float w = text_w(FM, 16, toast_s) + 36, k = a < 10 ? a / 10.0f : a > 130 ? (150 - a) / 20.0f : 1; soft(gW / 2 - w / 2, 404, w, 40, 12, alpha(0x0b2a44ff, k)); text(FM, 16, gW / 2, 424, AC, alpha(C_INK, k), toast_s); }
  }
}
