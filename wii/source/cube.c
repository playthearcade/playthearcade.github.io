// Cube Tower Defense, as on the website, on a TV: point to place the squad along the road. Every Wii Remote that's on can build
// at once. Co-op and Versus are the website's own, so a Wii and a browser meet in them. The rules are in cubegame.c, the 3D in cube3d.c.
#include "assets.h"
#include "audio.h"
#include "board.h"
#include "cube3d.h"
#include "match.h"
#include "net.h"
#include "pack.h"
#include "save.h"
#include "shop.h"
#include "tune.h"
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INK_   0xf4f1e8ffu
#define MUTED  0xb6bec7ffu
#define LINE_  0xffffff24u
#define GOLD   0xf5b82effu
#define GOLDHI 0xffd166ffu
#define DANGER 0xef4444ffu
#define GREEN  0x4ade80ffu
#define PILL   0x0a0e14b8u
#define NONE_  -1
#define LATE   gW > 700
enum { MAIN, PROFILE, SETTINGS, RESET, HOWTO, ONLINE, PLAY, PAUSE, OVER };

// ---------- what's kept ----------
#define KEEP_MAGIC 0x43544431u    // CTD1
static struct { u32 magic; s32 xp, best, kills, waves, towers, games, coins, secs, wins; u8 face, vol, quiet, autow, low, pad[3]; } P;
static void keep(void) { P.xp = CG.stats.xp; P.best = CG.stats.best; P.kills = CG.stats.kills; P.waves = CG.stats.waves; P.towers = CG.stats.towers; file_write("cube", &P, sizeof P); }

// ---------- state ----------
static int scr, was, from, sel, top, speed, hold[4];
static bool open_, typing, left_;
static double now, tip_t, ban_t, over_t;                          // seconds
static float side_x, bar_y;                                       // where the shop starts: to the right of the field, or below it
static char tip[150], ban[2][80], eyebrow[32], headline[40], story[180], stat_n[4][24], stat_v[4][16];
static int stats_n;
static C3Hand hand[4];
static struct { float x, y, t; int n; } pops[16];
static int npops;
static Tex t_av, t_coin, t_disc, t_title, t_big, t_small;
static double dice(void) { u32 r[2]; rand_bytes(r, 8); return (r[0] >> 5) * 67108864.0 / 9007199254740992.0 + (r[1] >> 6) / 9007199254740992.0; }
static void play_(const char *n) { pack_sfx(n, P.vol * 255 / 60 > 255 ? 255 : P.vol * 255 / 60); }
static void sound(const char *n) {
  static struct { const char *n; double at; } last[24];
  const bool ui = !strcmp(n, "click") || !strcmp(n, "deny") || !strcmp(n, "level");
  if (!CG.play && !ui && strcmp(n, "lose")) return;
  if (strcmp(n, "boom")) for (int i = 0; i < 24; i++) { if (last[i].n && strcmp(last[i].n, n)) continue; if (last[i].n && now - last[i].at < .045 && now >= last[i].at) return; last[i].n = n; last[i].at = now; break; }
  static char b[8]; if (!strcmp(n, "pop")) { snprintf(b, sizeof b, "pop%d", rand() % 3); n = b; }
  play_(n);
}
static void say(const char *t, double secs) { snprintf(tip, sizeof tip, "%s", t); tip_t = secs; }
static void banner(const char *a, const char *b) { snprintf(ban[0], sizeof ban[0], "%s", a); snprintf(ban[1], sizeof ban[1], "%s", b); ban_t = 2.2; }
static void pop(int n, double x, double y, double z) { if (npops == 16) { memmove(pops, pops + 1, sizeof pops - sizeof *pops); npops--; } c3_point(x, y, z, &pops[npops].x, &pops[npops].y); pops[npops].n = n; pops[npops].t = 0; npops++; }

// ---------- pieces ----------
static void soft(float x, float y, float w, float h, float r, Col c) { rrect(x, y, w, h, r, c, c); }
static void box_(float x, float y, float w, float h, float r, Col line, Col fill) { soft(x, y, w, h, r, line); soft(x + 1, y + 1, w - 2, h - 2, r - 1, fill); }
// a see-through box with a thin line round it, without the line showing through
static void frame(float x, float y, float w, float h, float r, Col line, Col fill) {
  soft(x, y, w, h, r, fill);
  rect(x + r, y, w - 2 * r, 1, line); rect(x + r, y + h - 1, w - 2 * r, 1, line); rect(x, y + r, 1, h - 2 * r, line); rect(x + w - 1, y + r, 1, h - 2 * r, line);
  float p[7][2];
  for (int c = 0; c < 4; c++) { const float cx = c & 1 ? x + w - r : x + r, cy = c & 2 ? y + h - r : y + r, a0 = c == 0 ? 3.14159f : c == 1 ? 4.71239f : c == 3 ? 0 : 1.5708f; for (int i = 0; i < 7; i++) { const float a = a0 + i * .261799f; p[i][0] = cx + cosf(a) * (r - .5f); p[i][1] = cy + sinf(a) * (r - .5f); } gfx_once(true); stroke(p, 7, 1, line, NULL); gfx_once(false); }
}
static void spaced(Font f, float px, float em, float x, float y, Align a, Col c, const char *s) {
  float w = text_w(f, px, s); for (const char *q = s; *q; q++) if ((*q & 0xc0) != 0x80) w += em * px;
  w -= em * px; x -= a == AC ? w / 2 : a == AR ? w : 0;
  while (*s) { char b[5] = {0}; int n = 1; b[0] = *s; while ((s[n] & 0xc0) == 0x80 && n < 4) { b[n] = s[n]; n++; } text(f, px, x, y, AL, c, b); x += text_w(f, px, b) + em * px; s += n; }
}
static void caps(char *o, int n, const char *s) { snprintf(o, n, "%s", s); for (; *o; o++) if (*o >= 'a' && *o <= 'z') *o -= 32; }
static void coin(float x, float y, float d) { tex_draw(&t_coin, x - d / 2, y - d / 2, d, d, 0xffffffff); }
typedef enum { PRIMARY, PLAIN, BAD } Look;
static bool button(float x, float y, float w, float h, const char *t, Look l, bool on) {
  float g = 0;
  const bool hit = on && ui_hot(x, y, w, h, &g, NULL);
  gfx_push(0, 0, 1, on ? 1 : .45f);
  if (l == PLAIN) { soft(x, y, w, h, 11, lerpc(0x46505cff, 0x8a96a3ff, g)); soft(x + 1, y + 1, w - 2, h - 2, 10, lerpc(0x242c36ff, 0x3d4855ff, g)); } else soft(x, y, w, h, 11, l == BAD ? lerpc(DANGER, 0xff6b6bff, g) : lerpc(GOLD, 0xffd873ff, g));
  text_fit(FY, h > 34 ? 17 : 15.5f, x + w / 2, y + h / 2, w - 14, AC, l == PRIMARY ? 0x111111ff : l == BAD ? 0xffffffff : INK_, t);
  gfx_pop();
  if (hit) play_("click");
  return hit;
}
static bool link_(float x, float y, const char *t, Align a) {
  float g = 0; const float w = text_w(FY, 15.5f, t), x0 = a == AC ? x - w / 2 : x;
  const bool hit = ui_hot(x0 - 6, y - 14, w + 12, 28, &g, NULL);
  text(FY, 15.5f, x0, y, AL, lerpc(GOLDHI, 0xffffffff, g), t); rect(x0, y + 9, w, 1, lerpc(GOLDHI, 0xffffffff, g));
  if (hit) play_("click");
  return hit;
}
static bool tick(float x, float y, bool on) {                     // a checkbox, 24 across
  float g = 0; const bool hit = ui_hot(x - 5, y - 5, 34, 34, &g, NULL);
  box_(x, y, 24, 24, 5, on ? GOLD : lerpc(0x7d8792ff, 0xffffffff, g), on ? lerpc(GOLD, 0xffd873ff, g) : 0x1b222bff);
  if (on) { const float p[3][2] = {{x + 6, y + 12.5f}, {x + 10.5f, y + 17}, {x + 18.5f, y + 7.5f}}; stroke(p, 3, 3, 0x111111ff, NULL); }
  if (hit) play_("click");
  return hit;
}
static int seg2(float x, float y, const char *a, const char *b, int on) {
  int hit = -1;
  for (int i = 0; i < 2; i++) { float g = 0; const float bx = x + i * 72; if (ui_hot(bx, y, 68, 32, &g, NULL)) { hit = i; play_("click"); } box_(bx, y, 68, 32, 8, i == on ? GOLD : lerpc(0x46505cff, 0xffffffff, g), i == on ? GOLD : lerpc(0x1b222bff, 0x3d4855ff, g)); text(FY, 15.5f, bx + 34, y + 16, AC, i == on ? 0x111111ff : INK_, i ? b : a); }
  return hit;
}
static void face(int i, float x, float y, float s, float r) { const float u = i % 8 / 8.0f, v = i / 8 / 6.0f; float p[4][2] = {{x, y}, {x + s, y}, {x + s, y + s}, {x, y + s}}; soft(x, y, s, s, r, 0xffffff12); tex_part(&t_av, p, u, v, u + .125f, v + 1 / 6.0f, 0xffffffff); }
static void bar(float x, float y, float w, float h, float f, Col a, Col b) { soft(x, y, w, h, h / 2, 0x00000090); if (f * w >= h) { const float q = (f > 1 ? 1 : f) * w; soft(x, y, h, h, h / 2, a); soft(x + q - h, y, h, h, h / 2, b); grad4(x + h / 2, y, q - h, h, a, b, b, a); } }
static void stat(float x, float y, float w, float h, const char *n, const char *v) { char b[32]; caps(b, sizeof b, n); frame(x, y, w, h, 9, LINE_, 0xffffff0d); text_fit(FY, 12.5f, x + 10, y + h * .3f, w - 16, AL, MUTED, b); text_fit(FX, 19, x + 10, y + h * .69f, w - 16, AL, INK_, v); }
static void hop_cubes(float x, float y, float s) {
  static const Col c[3] = {0xdc2626ff, 0x22c55eff, 0x7c3aedff};
  for (int i = 0; i < 3; i++) { const float t = fmod(now - i * .2 + 9, 1.6) / 1.6f, h = t < .3f ? sinf(t / .3f * 1.5708f) : t < .5f ? cosf((t - .3f) / .2f * 1.5708f) : 0; const float bx = x + i * (s + 8), by = y - h * 9; soft(bx, by, s, s, 5, lerpc(c[i], 0x000000ff, .25f)); soft(bx, by, s, s - 5, 5, c[i]); }
}
static bool back_(void) { return (any.down & (B_B | B_HOME)) != 0; }

// ---------- playing with someone ----------
static struct { int w, hp, c, k, iw, ne, nt; float at; struct { u8 kind; float d; } e[80]; struct { u8 kind, lvl; float x, z; } t[CU_UNITS]; } O;      // the rival, in Versus
static int mode = CUM_COOP, their_coins;
static double go_t, snap_t, st_t, map_t, first_t;
static u32 sig;
static bool net, began;
#define COOP (net && began && CG.mode == CUM_COOP)
#define VS   (net && began && CG.mode == CUM_VS)
static char side(void) { return CG.guest ? 'g' : 'h'; }
static double num(json_t *o, const char *k) { return json_number_value(json_object_get(o, k)); }
static double r10(double v) { return floor(v * 10 + .5) / 10; }
static void leave(void) { match_leave(); match_kind(NULL, 0); net = began = false; CG.guest = false; go_t = 0; }
static void tell_unit(const CuUnit *u) { match_send("u", json_pack("{s:i,s:s,s:f,s:f,s:s}", "i", u->id, "k", cu_kinds[u->kind].key, "x", u->x, "z", u->z, "o", u->o == 'g' ? "g" : "h")); }
static void snap(bool at_once) {                                  // the host's cubes, for the other screen
  if (!COOP || CG.guest || (!at_once && now < snap_t)) return;
  snap_t = now + (CG.inWave || CG.cubes ? .5 : 2);
  json_t *e = json_array();
  for (int i = 0; i < CG.cubes; i++) { const CuCube *c = &CG.cube[i]; if (c->hp > 0) json_array_append_new(e, json_pack("[i,i,f,f,f]", c->id, c->kind, r10(c->d), r10(c->hp), r10(c->max))); }
  match_send("s", json_pack("{s:i,s:i,s:i,s:i,s:i,s:i,s:i,s:o}", "w", CG.wave, "iw", CG.inWave, "hp", (int)ceil(CG.hp), "gc", CG.gc, "hc", CG.coins, "q", CG.nq, "k", CG.kills, "e", e));
}
static void send_state(void) {                                    // ours, for the small map on the rival's screen
  if (now < st_t) return;
  st_t = now + 1;
  json_t *e = json_array(), *p;
  for (int i = 0; i < CG.cubes && json_array_size(e) < 80; i++) if (CG.cube[i].hp > 0) json_array_append_new(e, json_pack("[i,f]", CG.cube[i].kind, r10(CG.cube[i].d)));
  p = json_pack("{s:i,s:i,s:i,s:i,s:i,s:o}", "w", CG.wave, "hp", (int)ceil(CG.hp), "c", CG.coins, "k", CG.kills, "iw", CG.inWave, "e", e);
  u32 h = CG.units * 31 + 7;
  for (int i = 0; i < CG.units; i++) h = (h * 31 + CG.unit[i].id) * 31 + CG.unit[i].lvl;
  if (h != sig || now > map_t) {
    json_t *t = json_array();
    for (int i = 0; i < CG.units; i++) json_array_append_new(t, json_pack("[s,f,f,i]", cu_kinds[CG.unit[i].kind].key, r10(CG.unit[i].x), r10(CG.unit[i].z), CG.unit[i].lvl));
    json_object_set_new(p, "t", t); sig = h; map_t = now + 10;
  }
  match_send("st", p);
}

// ---------- the game's own flow ----------
static void stage(void) {                                         // where the field goes
  const bool full = scr != PLAY && scr != PAUSE && scr != OVER;
  side_x = full || !(LATE) ? gW : gW - 226; bar_y = full || LATE ? GH : GH - 136;
  c3_stage(0, 0, side_x, bar_y);
}
static void begin(int m) {
  CG.mode = m; CG.autoWave = P.autow;
  cu_reset(); c3_clear(); CG.play = true;
  sel = 0; top = 0; speed = 1; npops = 0; tip[0] = 0; over_t = 0;
  for (int i = 0; i < 4; i++) hold[i] = NONE_;
  scr = PLAY; stage();
  banner("Hold the road", "Pick a tower in the shop");
}
static void tally(void) { P.games++; P.coins += CG.runCoins; P.secs += CG.runTime; if (CG.wave > CG.stats.best) CG.stats.best = CG.wave; keep(); }
static void to_menu(void) {
  if (scr == PAUSE || scr == PLAY) tally();
  leave(); CG.mode = CUM_SOLO; cu_reset(); c3_clear(); cu_demo_squad(); scr = MAIN; sel = 0; npops = 0; tip[0] = 0; ban_t = 0; stage();
}
static void row(int i, const char *n, int v) { snprintf(stat_n[i], sizeof stat_n[i], "%s", n); snprintf(stat_v[i], sizeof stat_v[i], "%d", v); stats_n = i + 1; }
static void rows(void) { row(0, "Wave reached", CG.wave); row(1, "Cubes destroyed", CG.kills); row(2, "Coins earned", CG.runCoins); row(3, "Best wave", CG.stats.best); }
static void lost(int wave, bool best) {
  tally(); rows();
  strcpy(eyebrow, "GAME OVER"); strcpy(headline, "The base has fallen");
  snprintf(story, sizeof story, "%sThe cubes broke through on wave %d.", best ? "New best! " : "", wave);
  if (VS) { match_send("lost", json_pack("{s:i}", "w", wave)); strcpy(eyebrow, "VERSUS · YOU LOST"); snprintf(headline, sizeof headline, "%s wins", match.name); snprintf(story, sizeof story, "Your base fell on wave %d. %s was on wave %d with %d base health left.", wave, match.name, O.w, O.hp); }
  else if (COOP) { if (!CG.guest) match_send("over", json_pack("{s:i,s:i}", "w", wave, "k", CG.kills)); strcpy(eyebrow, "CO-OP · GAME OVER"); strcpy(headline, "Your base has fallen"); snprintf(story, sizeof story, "You and %s held out until wave %d.", match.name, wave); }
  for (int i = 0; i < 4; i++) hold[i] = NONE_;
  began = false; over_t = .9; tip[0] = 0;
}
static void win(const char *why) {
  if (!CG.play) return;
  CG.play = CG.inWave = false; play_("cleared"); P.wins++; tally();
  strcpy(eyebrow, "VERSUS · VICTORY"); strcpy(headline, "You win!"); snprintf(story, sizeof story, "%s", why);
  rows(); row(2, "Base health", (int)ceil(CG.hp)); row(3, "Versus wins", P.wins); stats_n = 4;
  for (int i = 0; i < 4; i++) hold[i] = NONE_;
  began = false; over_t = .6; tip[0] = 0;
}
static void event(int w, int n, int f, double x, double z) {
  char a[40], b[60];
  switch (w) {
    case CUE_WAVE: snprintf(a, sizeof a, "Wave %d", n); snprintf(b, sizeof b, "%d cubes incoming", f); banner(a, b); break;
    case CUE_CLEARED: snprintf(a, sizeof a, "Wave %d cleared", CG.wave); if (f) snprintf(b, sizeof b, "+%d coins · farms +%d", n, f); else snprintf(b, sizeof b, "+%d coins", n); banner(a, b); if (COOP) { CG.gc += n; snap(true); } keep(); break;
    case CUE_KING: banner("The King Cube is here!", "It summons red cubes. Take it down!"); break;
    case CUE_LEVEL: snprintf(b, sizeof b, "You reached level %d", n); banner("Level up!", b); play_("level"); break;
    case CUE_COINS: pop(n, x, f ? 2.5 : 4, z); break;
    case CUE_OVER: lost(n, f); break;
  }
}
static void fx(int w, const double *a, const double *b, double s, unsigned c) { c3_fx(w, a, b, s, c); if (w == CUX_HURT && CG.play) for (int i = 0; i < 4; i++) if (pads[i].on) rumble(i, 6); }

static void go(int m, int seed) {
  CG.seed = seed; began = true; begin(m);
  snap_t = st_t = map_t = 0; sig = 0; their_coins = 100;
  memset(&O, 0, sizeof O); O.hp = O.c = 100; O.at = now;
  char a[48];
  if (m == CUM_VS) { first_t = 15; snprintf(a, sizeof a, "Versus vs %s", match.name); banner(a, "Wave 1 starts in 15 seconds. Build fast!"); }
  else { snprintf(a, sizeof a, "Co-op with %s", match.name); banner(a, "Place your squad. Either of you can start a wave."); }
  play_("wave");
}
static void sold(CuUnit *u) { if (sel == u->id) sel = 0; cu_remove(u); }
static int kind_of(const char *k) { for (int i = 0; k && i < CU_KINDS; i++) if (!strcmp(cu_kinds[i].key, k)) return i; return -1; }
static void snapped(json_t *p) {                                  // the host's cubes, on our screen
  if (!CG.play) return;
  const int w = num(p, "w"), hp = num(p, "hp"); const bool iw = num(p, "iw") != 0;
  char a[32];
  if (w > CG.wave) { snprintf(a, sizeof a, "Wave %d", w); banner(a, "Here they come!"); sound("wave"); }
  else if (CG.inWave && !iw && w == CG.wave) { snprintf(a, sizeof a, "Wave %d cleared", w); banner(a, "Nice teamwork!"); sound("cleared"); CG.stats.waves++; const int l = cu_level(CG.stats.xp); CG.stats.xp += 20 + w * 5; if (cu_level(CG.stats.xp) > l) event(CUE_LEVEL, l + 1, 0, 0, 0); if (w > CG.stats.best) CG.stats.best = w; keep(); }
  CG.wave = w; CG.inWave = iw;
  if (hp < CG.hp) { const double z[3] = {0}; fx(CUX_HURT, z, z, 0, 0); sound("hurt"); }
  CG.hp = hp > 0 ? hp : 0; CG.coins = num(p, "gc"); their_coins = num(p, "hc"); CG.kills = num(p, "k"); CG.nq = num(p, "q"); if (CG.nq > CU_QUEUE || CG.nq < 0) CG.nq = 0;
  json_t *e = json_object_get(p, "e"), *r; size_t i;
  static bool seen[CU_CUBES]; memset(seen, 0, sizeof seen);
  json_array_foreach(e, i, r) {
    const int id = json_number_value(json_array_get(r, 0)), k = json_number_value(json_array_get(r, 1)); const double d = json_number_value(json_array_get(r, 2));
    if (k < 0 || k > 3 || i >= CU_CUBES) continue;
    int at = -1; for (int j = 0; j < CG.cubes; j++) if (CG.cube[j].id == id) at = j;
    if (at < 0) { if (CG.cubes == CU_CUBES) continue; CuCube *c = cu_spawn(k, 1); c->id = id; c->d = d; at = c - CG.cube; } else { CuCube *c = &CG.cube[at]; const double err = d - c->d; c->d += fabs(err) > 3 ? err : err * .6; }
    CG.cube[at].hp = json_number_value(json_array_get(r, 3)); CG.cube[at].max = json_number_value(json_array_get(r, 4)); seen[at] = true;
  }
  for (int j = CG.cubes - 1; j >= 0; j--) if (!seen[j]) { CuCube *c = &CG.cube[j]; const double q[3] = {c->x, 14, c->z}; c3_fx(CUX_BURST, q, q, c->s, cu_cubes[c->kind].color); sound("pop"); cu_drop(c); }
}
static void said(const char *ev, json_t *p) {
  const double x = num(p, "x"), z = num(p, "z");
  const int i = num(p, "i"), k = kind_of(json_string_value(json_object_get(p, "k")));
  const char *bs = json_string_value(json_object_get(p, "b")), b = bs && *bs == 'B' ? 'B' : 'A';
  const double at[3] = {x, 0, z};
  if (!strcmp(ev, "go")) { if (!match.host && !began) { const char *m = json_string_value(json_object_get(p, "m")); CG.guest = !(m && !strcmp(m, "vs")); go(CG.guest ? CUM_COOP : CUM_VS, (int)num(p, "seed")); } return; }
  if (!began) return;
  if (CG.mode == CUM_VS) {
    if (!strcmp(ev, "st")) {
      json_t *e = json_object_get(p, "e"), *t = json_object_get(p, "t"), *r; size_t n;
      O.w = num(p, "w"); O.hp = ceil(num(p, "hp")); O.c = num(p, "c"); O.k = num(p, "k"); O.iw = num(p, "iw"); O.at = now; O.ne = 0;
      json_array_foreach(e, n, r) { const int q = json_number_value(json_array_get(r, 0)); if (O.ne < 80 && q >= 0 && q < 4) { O.e[O.ne].kind = q; O.e[O.ne++].d = json_number_value(json_array_get(r, 1)); } }
      if (json_is_array(t)) { O.nt = 0; json_array_foreach(t, n, r) { const int q = kind_of(json_string_value(json_array_get(r, 0))); if (q >= 0 && O.nt < CU_UNITS) { O.t[O.nt].kind = q; O.t[O.nt].x = json_number_value(json_array_get(r, 1)); O.t[O.nt].z = json_number_value(json_array_get(r, 2)); O.t[O.nt++].lvl = json_number_value(json_array_get(r, 3)); } } }
    } else if (!strcmp(ev, "lost")) { char s[140]; snprintf(s, sizeof s, "%s’s base fell on wave %d. Yours is still standing!", match.name, (int)num(p, "w")); win(s); }
    return;
  }
  CuUnit *u = i ? cu_unit(i) : NULL;
  if (!CG.guest) {                                                // what the guest asks for
    if (!strcmp(ev, "pl")) {
      if (k >= 0 && isfinite(x) && isfinite(z) && CG.units < CU_UNITS && CG.gc >= cu_kinds[k].price && cu_can_place(k, x, z) && !(k == CU_FARM && cu_farms('g') >= CU_FARMS)) { CG.gc -= cu_kinds[k].price; CuUnit *n = cu_make(k, x, z); n->o = 'g'; c3_fx(CUX_PUFF, at, at, 0, 0); sound("place"); tell_unit(n); }
      snap(true);
    } else if (!strcmp(ev, "sl")) { if (u && u->o == 'g') { CG.gc += cu_refund(u); sold(u); match_send("sd", json_pack("{s:i}", "i", i)); } snap(true); }
    else if (!strcmp(ev, "up")) {
      if (u && cu_upgradable(u, b) && CG.gc >= cu_kinds[u->kind].cost[u->lvl]) { const double q[3] = {u->x, 0, u->z}; CG.gc -= cu_kinds[u->kind].cost[u->lvl]; cu_apply_upgrade(u, b); c3_fx(CUX_PUFF, q, q, 0, 0); match_send("ua", json_pack("{s:i,s:s}", "i", i, "b", b == 'B' ? "B" : "A")); }
      snap(true);
    } else if (!strcmp(ev, "wv")) cu_start_wave();
    return;
  }
  if (!strcmp(ev, "s")) snapped(p);
  else if (!strcmp(ev, "u")) { if (u || k < 0 || CG.units >= CU_UNITS) return; const char *o = json_string_value(json_object_get(p, "o")); CuUnit *n = cu_make(k, x, z); n->id = i; n->skin = i * 7 % 4; n->o = o && *o == 'g' ? 'g' : 'h'; c3_fx(CUX_PUFF, at, at, 0, 0); if (n->o == 'g') CG.stats.towers++; else sound("place"); }
  else if (!strcmp(ev, "ua")) { if (u && u->lvl < 3) { const double q[3] = {u->x, 0, u->z}; cu_apply_upgrade(u, b); c3_fx(CUX_PUFF, q, q, 0, 0); sound("place"); } }
  else if (!strcmp(ev, "sd")) { if (u) { if (u->o == 'g') sound("sell"); sold(u); } }
  else if (!strcmp(ev, "over")) { if (CG.play) { CG.wave = num(p, "w"); CG.kills = num(p, "k"); CG.hp = 0; CG.play = CG.inWave = false; play_("lose"); lost(CG.wave, CG.wave > CG.stats.best); } }
}
static void gone(void) {                                          // the other one has left
  char s[160];
  if (!began) { snprintf(s, sizeof s, "%s left.", match.name); leave(); snprintf(match.error, sizeof match.error, "%s", s); match.st = M_FAILED; return; }
  if (CG.mode == CUM_VS) { snprintf(s, sizeof s, "%s left the match, so you win.", match.name); win(s); return; }
  if (CG.guest) {
    CG.play = CG.inWave = false; tally(); stats_n = 0;
    strcpy(eyebrow, "CO-OP"); snprintf(headline, sizeof headline, "%s left", match.name); snprintf(story, sizeof story, "The game was running on %s’s screen, so it has ended. You reached wave %d.", match.name, CG.wave);
    began = false; over_t = .01; return;
  }
  for (int i = 0; i < CG.units; i++) CG.unit[i].o = 0;            // the host carries on alone
  CG.coins += CG.gc; CG.gc = 0; CG.mode = CUM_SOLO; snprintf(s, sizeof s, "%s left", match.name); banner(s, "Their units are yours now. Keep going!");
  leave();
}
static void net_frame(float dt) {
  if (!net) return;
  json_t *p; MatchEvent e;
  while (net && (e = match_update(&p)) != EV_NONE) {
    if (e == EV_MATCHED) { CG.guest = false; if (match.host) go_t = .9; play_("click"); }
    else if (e == EV_MSG) said(match.ev, p);
    else if (e == EV_LEFT) gone();
    else if (e == EV_LOST) { if (began) { char w[120]; snprintf(w, sizeof w, "%s", match.error); match.left = true; if (CG.mode == CUM_VS) { CG.play = CG.inWave = false; tally(); rows(); strcpy(eyebrow, "VERSUS"); strcpy(headline, "Connection lost"); snprintf(story, sizeof story, "%s", w); began = false; over_t = .01; leave(); } else gone(); } else net = false; break; }
  }
  if (!net) return;
  if (go_t > 0 && (go_t -= dt) <= 0) { const int seed = dice() * 1e9; match_send("go", json_pack("{s:s,s:i}", "m", mode == CUM_VS ? "vs" : "coop", "seed", seed)); CG.guest = false; go(mode, seed); }
  if (COOP) snap(false);
  if (VS && CG.play) {
    if (first_t > 0) {
      const int a = ceil(first_t); first_t -= dt;
      if (first_t <= 0) cu_start_wave(); else if (ceil(first_t) != a && first_t < 5.05 && CG.wave == 0) { char b[32]; snprintf(b, sizeof b, "Wave 1 in %d", (int)ceil(first_t)); banner(b, ""); }
    }
    send_state();
  }
}

// ---------- what the hands do ----------
static bool mine(const CuUnit *u) { return !COOP || u->o == side(); }
static void pick(int p, int k) {
  char b[150];
  if (hold[p] == k) { hold[p] = NONE_; return; }
  if (k == CU_FARM && cu_farms(COOP ? side() : 0) >= CU_FARMS) { play_("deny"); say("You already have 3 farms. Sell one to build another.", 1.8); return; }
  if (CG.coins < cu_kinds[k].price) { play_("deny"); snprintf(b, sizeof b, "Not enough coins for the %s yet.", cu_kinds[k].name); say(b, 1.6); return; }
  play_("click"); hold[p] = k; sel = 0;
}
static void put(int p, double x, double z) {
  const int k = hold[p];
  CuUnit *u = NULL; bool ok;
  if (COOP && CG.guest) {
    ok = CG.coins >= cu_kinds[k].price && cu_can_place(k, x, z) && !(k == CU_FARM && cu_farms('g') >= CU_FARMS);
    if (ok) { x = floor(x * 100 + .5) / 100; z = floor(z * 100 + .5) / 100; const double q[3] = {x, 0, z}; CG.coins -= cu_kinds[k].price; match_send("pl", json_pack("{s:s,s:f,s:f}", "k", cu_kinds[k].key, "x", x, "z", z)); c3_fx(CUX_PUFF, q, q, 0, 0); play_("place"); }
  } else ok = (u = cu_place(k, x, z)) != NULL;
  if (!ok) { play_("deny"); say(CG.coins < cu_kinds[k].price ? "Not enough coins." : CG.units >= CU_UNITS ? "The field is full." : "You can’t place it there. Keep off the road, trees and rocks.", 1.8); return; }
  rumble(p, 4);
  if (u && COOP) tell_unit(u);
  if (CG.coins < cu_kinds[k].price || (k == CU_FARM && cu_farms(COOP ? side() : 0) >= CU_FARMS)) hold[p] = NONE_;
}
static void choose(float px, float py) {                          // whoever's nearest on the screen: their middle, or their feet
  float best = 20; sel = 0;
  for (int i = 0; i < CG.units; i++) {
    const CuUnit *t = &CG.unit[i]; const bool big = t->kind >= CU_DEPOT;
    for (int k = 0; k < 2; k++) { float x, y; c3_point(t->x, k ? big ? 1.2 : 2 : 0, t->z, &x, &y); const float d = hypotf(x - px, y - py) - (big ? 7 : 0); if (d < best) { best = d; sel = t->id; } }
  }
  if (sel) play_("click");
}
static void upgrade(CuUnit *u, char b) {
  if (!cu_upgradable(u, b)) return;
  const int cost = cu_kinds[u->kind].cost[u->lvl]; char s[150];
  if (!mine(u)) { play_("deny"); snprintf(s, sizeof s, "That unit belongs to %s.", match.name); say(s, 1.5); return; }
  if (CG.coins < cost) { play_("deny"); snprintf(s, sizeof s, "Not enough coins for %s yet.", cu_kinds[u->kind].path[b == 'B'].lv[u->lvl].name); say(s, 1.6); return; }
  CG.coins -= cost;
  if (COOP && CG.guest) { match_send("up", json_pack("{s:i,s:s}", "i", u->id, "b", b == 'B' ? "B" : "A")); return; }
  cu_apply_upgrade(u, b);
  if (COOP) match_send("ua", json_pack("{s:i,s:s}", "i", u->id, "b", b == 'B' ? "B" : "A"));
  const double q[3] = {u->x, 0, u->z}; c3_fx(CUX_PUFF, q, q, 0, 0); play_("place");
}
static void sell(CuUnit *u) {
  char s[80];
  if (!mine(u)) { play_("deny"); snprintf(s, sizeof s, "That unit belongs to %s.", match.name); say(s, 1.5); return; }
  if (COOP && CG.guest) { match_send("sl", json_pack("{s:i}", "i", u->id)); return; }
  const int id = u->id, n = cu_refund(u);
  CG.coins += n; pop(n, u->x, 1.5, u->z); play_("sell"); sold(u);
  if (COOP) match_send("sd", json_pack("{s:i}", "i", id));
}
static void wave(void) { if (CG.inWave || !CG.play) return; if (COOP && CG.guest) match_send("wv", json_object()); else if (!VS) cu_start_wave(); }

// ---------- the shop ----------
static void f1(char *o, double n) { snprintf(o, 12, "%.1f", floor(n * 10 + .5) / 10); char *e = o + strlen(o); if (e[-1] == '0') e[-2] = 0; }
static void stat_line(const CuUnit *t, char *o, int n) {
  const CuT *T = &t->T; char a[4][12];
  if (t->kind == CU_FARM) { if (T->interest) snprintf(o, n, "Earns %d coins a wave + %d%% of your coins (max %d)", (int)T->income, (int)(T->interest * 100 + .5), (int)T->intMax); else snprintf(o, n, "Earns %d coins a wave", (int)T->income); return; }
  if (t->kind == CU_DEPOT) { f1(a[0], T->tankDmg); f1(a[1], T->rate); snprintf(o, n, "%d tanks at a time · %d health · %s damage · every %ss", (int)T->maxTanks, (int)T->tankHp, a[0], a[1]); return; }
  f1(a[0], T->dmg); f1(a[1], 1 / T->rate); f1(a[2], fmin(T->range, 70));
  int k = snprintf(o, n, "Damage %s", a[0]);
  if (T->multi) k += snprintf(o + k, n - k, " ×%d", (int)T->multi);
  k += snprintf(o + k, n - k, " · %s per second · Range %s", a[1], a[2]);
  if (t->body == 4) { f1(a[3], T->slow); k += snprintf(o + k, n - k, " · Freezes %ss", a[3]); }
  if (T->splash) { f1(a[3], T->splash); snprintf(o + k, n - k, " · Blast %s", a[3]); }
}
static void upg(float x, float y, float w, float h, CuUnit *t, int b, bool done) {
  const Col c = b ? 0x7dd3fcff : 0xfcd34dff; char s[40];
  const CuLevel *l = &cu_kinds[t->kind].path[b].lv[done ? 2 : t->lvl];
  frame(x, y, w, h, 9, b ? 0x38bdf873 : 0xfbbf2473, b ? 0x38bdf814 : 0xfbbf2414);
  caps(s, sizeof s, cu_kinds[t->kind].path[b].name);
  float tw = text_w(FY, 12.5f, s); const float most = w - 92; if (tw > most) tw = most;
  text_fit(FY, 12.5f, x + 8, y + 13, most, AL, c, s);
  for (int i = 0; i < 3; i++) { const float px = x + 8 + tw + 8 + i * 9, py = y + 13; const Col q = t->path == 'A' + b && i < t->lvl ? c : 0xffffff3a; tri(px - 4, py, px, py - 4, px + 4, py, q); tri(px - 4, py, px, py + 4, px + 4, py, q); }
  if (done) text(FY, 12.5f, x + w - 8, y + 13, AR, MUTED, "Max"); else textf(FY, 12.5f, x + w - 8, y + 13, AR, MUTED, "Lv %d", t->lvl + 1);
  text_fit(FX, 15, x + 8, y + 31, w - 14, AL, INK_, l->name);
  text_wrap(FY, 13, x + 8, y + 47, w - 14, 14, 3, 0xd6dde6ff, done ? "Fully upgraded." : l->text);
  if (done) return;
  float g = 0; const float by = y + h - 30; const int cost = cu_kinds[t->kind].cost[t->lvl];
  if (ui_hot(x + 7, by, w - 14, 26, &g, NULL)) { upgrade(t, 'A' + b); return; }
  gfx_push(0, 0, 1, CG.coins < cost ? .5f : 1);
  soft(x + 7, by, w - 14, 26, 9, lerpc(GOLD, 0xffd873ff, g));
  snprintf(s, sizeof s, "Buy for"); const float aw = text_w(FY, 15, s); char v[12]; snprintf(v, sizeof v, "%d", cost); const float bw = text_w(FY, 15, v), sx = x + w / 2 - (aw + bw + 24) / 2;
  text(FY, 15, sx, by + 13, AL, 0x111111ff, s); coin(sx + aw + 12, by + 13, 14); text(FY, 15, sx + aw + 23, by + 13, AL, 0x111111ff, v);
  gfx_pop();
}
static int order(int i, const char **head) {                      // the shop's rows: a heading now and then
  static const struct { int at; const char *n; } H[4] = {{0, "SQUAD"}, {9, "SPECIALISTS"}, {CU_DEPOT, "VEHICLES"}, {CU_FARM, "BUILDINGS"}};
  *head = NULL; for (int k = 0; k < 4; k++) if (H[k].at == i) *head = H[k].n;
  return i;
}
static void card(float x, float y, float w, float h, int k) {
  float g = 0;
  const bool farm = k == CU_FARM && cu_farms(COOP ? side() : 0) >= CU_FARMS, poor = CG.coins < cu_kinds[k].price || farm;
  bool held = false; for (int i = 0; i < 4; i++) held |= hold[i] == k;
  const int m = ui_over(x, y, w, h);
  if (ui_hot(x, y, w, h, &g, NULL)) for (int i = 0; i < 4; i++) if (m >> i & 1 && pads[i].down & (B_A | (pads[i].ir ? 0 : B_2))) pick(i, k);
  gfx_push(0, 0, 1, poor ? .5f : 1);
  frame(x, y, w, h, 10, held ? GOLD : lerpc(LINE_, 0xffffffb0, g), held ? 0xf5b82e30 : lerpc(0xffffff0a, 0xffffff22, g));
  face(k, x + 5, y + (h - 38) / 2, 38, 8);
  text_fit(FX, 14.5f, x + 50, y + h / 2 - 9, w - 56, AL, INK_, cu_kinds[k].name);
  coin(x + 57, y + h / 2 + 10, 13); textf(FY, 15, x + 67, y + h / 2 + 10, AL, GOLDHI, "%d", cu_kinds[k].price);
  if (k == CU_FARM) textf(FY, 13, x + w - 8, y + h / 2 + 10, AR, MUTED, "%d / %d", cu_farms(COOP ? side() : 0), CU_FARMS);
  gfx_pop();
}
static void controls(float cx, float cy, float cw, float bx, float by, float bw, float gap, bool check) {      // auto-start, speed and the next wave
  char b[24];
  if (check && !VS && !(COOP && CG.guest)) { text_fit(FY, 15, cx, cy + 12, cw - 30, AL, INK_, "Auto-start waves"); if (tick(cx + cw - 24, cy, P.autow)) { P.autow ^= 1; CG.autoWave = P.autow; CG.autoT = 1; keep(); } }
  const bool sp = !net;
  if (sp) { snprintf(b, sizeof b, "Speed %d×", speed); if (button(bx, by, bw, 34, b, PLAIN, CG.play)) speed = speed % 3 + 1; }
  if (CG.inWave) snprintf(b, sizeof b, "Wave %d", CG.wave); else snprintf(b, sizeof b, "%s", VS ? "Waves start alone" : CG.wave ? "Next wave" : "Start wave");
  if (button(sp ? bx + bw + gap : bx, by, sp ? bw : bw * 2 + gap, 34, b, PRIMARY, !CG.inWave && CG.play && !VS)) wave();
}
static void shop(void) {
  const bool tall = LATE;
  CuUnit *u = sel ? cu_unit(sel) : NULL;
  char s[200], b[32];
  if (sel && !u) sel = 0;
  const float y0 = tall ? 0 : u ? GH - 200 : bar_y, x = tall ? side_x + 12 : 24, w = tall ? gW - side_x - 34 : gW - 48;
  if (tall) { grad4(side_x - 2, 0, gW - side_x + 2, GH, 0x161c25ff, 0x161c25ff, 0x0f141bff, 0x0f141bff); rect(side_x - 2, 0, 1.4f, GH, 0x3a4048ff); } else { grad4(0, y0, gW, GH - y0, 0x161c25ff, 0x161c25ff, 0x0f141bff, 0x0f141bff); rect(0, y0, gW, 1, 0x3a4048ff); }
  const float cy = tall ? 36 : y0 + 24;
  coin(x + 12, cy, 22); textf(FX, 22, x + 31, cy, AL, INK_, "%d", CG.coins);
  if (tall) controls(x, GH - 104, w, x, GH - 70, (w - 8) / 2, 8, !u); else controls(x + 110, cy - 12, 172, gW - 24 - 262, cy - 17, 127, 8, true);
  const float lx = x, ly = tall ? 58 : y0 + 46, lw = w, lh = tall ? GH - (u ? 82 : 116) - 58 : GH - 24 - ly;
  if (u) {                                                        // the one that's been picked
    const bool max = u->lvl == 3; const float cw = tall ? lw : 188, rx = tall ? lx : lx + 198, rw = tall ? lw : (lw - 198 - 8) / 2;
    text_fit(FX, 17, lx, ly + 10, cw, AL, INK_, cu_kinds[u->kind].name);
    if (!mine(u)) snprintf(s, sizeof s, "%s’s unit", match.name); else if (u->kind == CU_FARM) snprintf(s, sizeof s, "Coins earned: %d", u->earned); else snprintf(s, sizeof s, "Cubes destroyed: %d", u->kills);
    text_fit(FY, 13.5f, lx, ly + 28, cw, AL, MUTED, s);
    stat_line(u, s, sizeof s);
    char *cut = strstr(s, " · Range");
    if (cut) { *cut = 0; text_fit(FY, 13, lx, ly + 45, cw, AL, 0xcbd5e1ff, s); text_fit(FY, 13, lx, ly + 59, cw, AL, 0xcbd5e1ff, cut + 4); } else text_wrap(FY, 13, lx, ly + 45, cw, 14, 2, 0xcbd5e1ff, s);
    const float uy = tall ? ly + 70 : ly, uh = tall ? 112 : lh;
    if (max) upg(rx, uy, rw, tall ? 64 : uh, u, u->path == 'B', true);
    else if (u->lvl) upg(rx, uy, rw, uh, u, u->path == 'B', false);
    else { const int id = u->id; upg(rx, uy, rw, uh, u, 0, false); if ((u = cu_unit(id))) upg(tall ? rx : rx + rw + 8, tall ? uy + uh + 6 : uy, rw, uh, u, 1, false); }
    if (sel && (u = cu_unit(sel))) {
      snprintf(b, sizeof b, "Sell for %d", cu_refund(u));
      const float sy = tall ? ly + lh - 32 : ly + lh - 32, sw = tall ? lw - 78 : 106;
      if (button(lx, sy, sw, 32, b, PLAIN, true)) sell(u);
      if (button(lx + sw + 6, sy, tall ? 72 : 76, 32, "Close", PLAIN, true)) sel = 0;
    }
    return;
  }
  // the cards scroll: with the + Pad, or by pointing at either end
  const float pitch = tall ? 53 : 160, cw = tall ? lw - 8 : 152, ch = tall ? 47 : 56, room = tall ? lh : lw;
  static float pos; static int drag = -1;
  float total = 0; static float at[CU_KINDS]; const char *h;
  for (int i = 0; i < CU_KINDS; i++) { order(i, &h); if (h && tall) total += i ? 24 : 20; at[i] = total; total += pitch; }
  total -= pitch - (tall ? ch : cw);
  if (top > CU_KINDS - 1) top = CU_KINDS - 1;
  int dir = 0;
  for (int i = 0; i < 4; i++) {
    const Pad *p = &pads[i];
    if (!p->on || !p->ptr || !(p->ir || p->stick)) continue;       // (without those it moves the hand)
    dir += !!(p->repeat & (tall ? B_DOWN : B_RIGHT)) - !!(p->repeat & (tall ? B_UP : B_LEFT));
    dir += tall ? 0 : !!(p->repeat & B_DOWN) - !!(p->repeat & B_UP);
  }
  static float goal; if (!top) goal = 0;
  if (dir) goal += dir * pitch;
  for (int i = 0; i < 4; i++) if (pads[i].ptr) {                   // held against either end
    const float q = tall ? pads[i].y - ly : pads[i].x - lx, o = tall ? pads[i].x - lx : pads[i].y - ly;
    if (o < -4 || o > (tall ? lw + 40 : lh) || q < 0 || q > room) continue;
    if (q < 22) goal -= (22 - q) * .22f; else if (q > room - 22) goal += (q - room + 22) * .22f;
  }
  const float most = total - room;
  const float tx = lx + lw - 3, th = tall ? lh * room / total : lw * room / total;      // the scroll bar
  for (int i = 0; i < 4 && tall; i++) if (pads[i].ptr && pads[i].x > tx - 6 && pads[i].x < tx + 20 && pads[i].y > ly && pads[i].y < ly + lh && pads[i].down & B_A) drag = i;
  if (drag >= 0) { if (pads[drag].held & B_A) goal = (pads[drag].y - ly - th / 2) / (lh - th) * most; else drag = -1; }
  goal = goal < 0 ? 0 : goal > most ? most : goal; top = goal > 0;
  pos += (goal - pos) * .3f; if (fabsf(goal - pos) < .3f) pos = goal;
  if (tall) gfx_clip(ly, ly + lh); else gfx_clip_x(lx - 2, lx + lw + 2);
  for (int i = 0; i < CU_KINDS; i++) {
    const float a = at[i] - pos;
    order(i, &h);
    if (a > room || a + pitch < 0) continue;
    if (h && tall) spaced(FY, 12.5f, .16f, lx, ly + a - 9, AL, MUTED, h);
    const float vis = a < 0 ? pitch + a : room - a;
    ui_block(vis < pitch * .45f || !CG.play);                      // mostly out of sight
    card(tall ? lx : lx + a, tall ? ly + a : ly, cw, ch, i);
    ui_block(!CG.play || scr != PLAY);
  }
  gfx_clip(0, GH);
  if (tall) { soft(tx, ly, 4, lh, 2, 0xffffff14); soft(tx, ly + (lh - th) * pos / most, 4, th, 2, 0xffffff70); } else { soft(lx, GH - 20, lw, 3, 1.5f, 0xffffff14); soft(lx + (lw - th) * pos / most, GH - 20, th, 3, 1.5f, 0xffffff70); }
}

// ---------- over the field ----------
static void pill(float x, float y, float w, float h, float r) { frame(x, y, w, h, r, LINE_, PILL); }
static void rival(void) {
  const float w = LATE ? 190 : 164, k = (w - 16) / CU_FW, h = 36 * k + 42, x = 22, y = bar_y - h - (LATE ? 24 : 8), mx = x + 8, my = y + 26;
  char b[48];
  #define PX(v) (mx + ((v) + 32) * k)
  #define PY(v) (my + ((v) + 18) * k)
  pill(x, y, w, h, 11);
  snprintf(b, sizeof b, "%s", match.name); text_fit(FY, 14, x + 9, y + 13, w * .46f, AL, INK_, b);
  snprintf(b, sizeof b, "Wave %d · %d", O.w, O.c); text_fit(FY, 13, x + w - 9, y + 13, w * .44f, AR, MUTED, b);
  rect(mx, my, 64 * k, 36 * k, 0x3f6b2eff);
  for (int i = 0; i < CU_PATH - 1; i++) { float x0 = PX(fmax(-32, fmin(cu_path[i][0], cu_path[i + 1][0]))), x1 = PX(fmin(32, fmax(cu_path[i][0], cu_path[i + 1][0]))), y0 = PY(fmin(cu_path[i][1], cu_path[i + 1][1])), y1 = PY(fmax(cu_path[i][1], cu_path[i + 1][1])); const float q = 1.8f * k; rect(x0 - (i ? q : 0), y0 - q, x1 - x0 + (i && i < CU_PATH - 2 ? 2 * q : q), y1 - y0 + 2 * q, 0xc9b48aff); }
  for (int i = 0; i < CG.nobst; i++) if (fabs(CG.obst[i].x) < 31.5 && fabs(CG.obst[i].z) < 17.5) circle(PX(CG.obst[i].x), PY(CG.obst[i].z), fmax(1, CG.obst[i].r * k * .8), 0x2d4f22ff);
  rect(mx + 64 * k - 11, PY(-4) - 5, 11, 11, 0xd6cfbdff); rect(mx + 64 * k - 7, PY(-4) - 8, 4, 4, 0x9b3a2eff);
  for (int i = 0; i < O.nt; i++) { const float a = PX(O.t[i].x), c = PY(O.t[i].z), r = O.t[i].kind >= CU_DEPOT ? 3.4f : 2.7f; circle(a, c, r, 0x111111ff); circle(a, c, r - .9f, cu_kinds[O.t[i].kind].ring); if (O.t[i].lvl) rect(a - 2, c - 5.5f, 4 * O.t[i].lvl / 3.0f, 1.5f, 0xfbbf24ff); }
  const double age = fmin(now - O.at, 1.5);
  for (int i = 0; i < O.ne; i++) { const CubeKind *T = &cu_cubes[O.e[i].kind]; double px, pz; cu_pos(fmax(0, fmin(cu_base_d, O.e[i].d + (O.iw ? T->speed * age : 0))), &px, &pz, NULL, NULL); if (px < -31) continue; const float s = fmax(2.4, T->size * k * .9); rect(PX(px) - s / 2, PY(pz) - s / 2, s, s, T->color); }
  bar(x + 8, y + h - 11, w - 16, 5, O.hp / 100.0f, GREEN, GREEN);
}
static bool hud(void) {                                           // true: paused
  char b[64]; float fx_, fy;
  c3_point(34, 11.2, cu_path[CU_PATH - 1][1], &fx_, &fy);
  const float bw = 122, bh = 46;
  float bx = fx_ - bw / 2, by = fy - bh - 7;
  if (bx > side_x - bw - 8) bx = side_x - bw - 8;
  if (by < 22) by = 22;
  pill(bx, by, bw, bh, 11); tri(fx_ - 7, by + bh, fx_ + 7, by + bh, fx_, by + bh + 7, PILL);
  spaced(FY, 13, .08f, bx + 10, by + 15, AL, MUTED, "BASE"); textf(FX, 20, bx + bw - 10, by + 15, AR, INK_, "%d", (int)ceil(CG.hp));
  if (CG.hp <= 30) bar(bx + 10, by + 29, bw - 20, 9, CG.hp / 100, 0xdc2626ff, 0xf87171ff); else bar(bx + 10, by + 29, bw - 20, 9, CG.hp / 100, 0x22c55eff, 0x86efacff);
  if (CG.inWave) snprintf(b, sizeof b, "%d cube%s left", CG.nq + CG.cubes, CG.nq + CG.cubes == 1 ? "" : "s"); else snprintf(b, sizeof b, "%s", CG.wave ? "Get ready for the next wave" : VS ? "Build before the first wave" : "Place towers, then start the wave");
  const float ww = fmax(text_w(FY, 13.5f, b), 70) + 24;
  pill(24, 22, ww, 46, 11); textf(FX, 18, 36, 37, AL, INK_, "Wave %d", CG.wave); text(FY, 13.5f, 36, 56, AL, MUTED, b);
  if (net && began) {
    if (CG.mode == CUM_COOP) snprintf(b, sizeof b, "Co-op with %s · their coins %d", match.name, CG.guest ? their_coins : CG.gc); else snprintf(b, sizeof b, "Versus %s · base %d", match.name, O.hp);
    const float w = text_w(FY, 14, b) + 24; const float cx = LATE ? (side_x + 24 + ww) / 2 : 330; float px = cx - w / 2; if (px < 32 + ww) px = 32 + ww;
    pill(px, 22, w, 28, 11); text(FY, 14, px + 12, 36, AL, GOLDHI, b);
    if (CG.mode == CUM_VS) rival();
  }
  // pause
  const float px = LATE ? side_x - 52 : gW - 64, py = LATE ? GH - 66 : bar_y - 48; float g = 0;
  const bool hit = CG.play && ui_hot(px, py, 40, 40, &g, NULL);
  frame(px, py, 40, 40, 11, lerpc(LINE_, 0xffffffff, g), lerpc(PILL, 0x3d4855e0, g)); rect(px + 13, py + 12, 5, 16, INK_); rect(px + 22, py + 12, 5, 16, INK_);
  const float mid = side_x / 2;
  if (ban_t > 0 && scr == PLAY) {
    const float a = ban_t < .4f ? ban_t / .4f : ban_t > 2 ? (2.2f - ban_t) / .2f : 1, y = bar_y * .18f + 30;
    float px2 = 42; const float tw = text_w(FX, px2, ban[0]); if (tw > side_x - 40) px2 *= (side_x - 40) / tw;
    text(FX, px2, mid, y + 4, AC, alpha(0x0000008c, a), ban[0]); text(FX, px2, mid, y, AC, alpha(0xffffffff, a), ban[0]);
    caps(b, sizeof b, ban[1]); spaced(FY, 14.5f, .18f, mid + 1, y + 34, AC, alpha(0x000000ff, a), b); spaced(FY, 14.5f, .18f, mid, y + 32, AC, alpha(GOLDHI, a), b);
  }
  char t[150] = ""; int h = NONE_; for (int i = 0; i < 4; i++) if (hold[i] != NONE_) h = hold[i];
  if (tip[0]) snprintf(t, sizeof t, "%s", tip);
  else if (h == CU_DEPOT) strcpy(t, "Build the Mini Tank Base on the grass. Its tanks drive out of your fort."); else if (h == CU_FARM) strcpy(t, "Plant the Farm on the grass. It pays 20 coins after every wave.");
  else if (h != NONE_) snprintf(t, sizeof t, "Press A on the grass to place the %s. B cancels.", cu_kinds[h].name);
  if (t[0] && !(VS)) { const float tw = text_w(FY, 15, t) + 26, w = tw > side_x - 90 ? side_x - 90 : tw, y = bar_y - (LATE ? 60 : 38); pill(mid - w / 2, y, w, 30, 11); text_fit(FY, 15, mid, y + 15, w - 20, AC, INK_, t); }
  for (int i = 0; i < npops; i++) { const float q = pops[i].t / .9f, e = 1 - (1 - q) * (1 - q); snprintf(b, sizeof b, "+%d", pops[i].n); text(FX, 17, pops[i].x, pops[i].y - 46 * e + 2, AC, alpha(0x000000ff, 1 - q), b); text(FX, 17, pops[i].x, pops[i].y - 46 * e, AC, alpha(GOLDHI, 1 - q), b); }
  return hit;
}
static void hands(float dt) {                                     // before drawing: where everyone's hand is, over the field
  static float quick_[4], rest[4][2];                             // rest: where the last one was put, until the hand moves off
  for (int i = 0; i < 4; i++) {
    Pad *p = &pads[i];
    hand[i].show = false;
    if (!p->on) { hold[i] = NONE_; continue; }
    if (!p->ir && !p->stick) {                                     // no pointer and no stick: the + Pad moves the hand
      const float dx = !!(p->held & B_RIGHT) - !!(p->held & B_LEFT), dy = !!(p->held & B_DOWN) - !!(p->held & B_UP);
      if (!p->ptr && p->side) input_warp(i, side_x / 2, bar_y / 2);
      if (dx || dy) { quick_[i] = fmin(quick_[i] + dt * 900, 520); const float v = quick_[i] * dt * (dx && dy ? .7071f : 1); float x = p->x + dx * v, y = p->y + dy * v; input_warp(i, x < 4 ? 4 : x > gW - 4 ? gW - 4 : x, y < 4 ? 4 : y > GH - 4 ? GH - 4 : y); } else quick_[i] = 130;
    }
    if (p->down & B_B || (!p->ir && p->down & B_1)) { if (hold[i] != NONE_) hold[i] = NONE_; else sel = 0; }
    else if (p->down & (B_C | B_Z) || (p->ir && p->down & B_1)) { if (!net) { speed = speed % 3 + 1; play_("click"); } }
    if (p->down & B_MINUS) wave();
    const float end = LATE ? GH : sel ? GH - 200 : bar_y, px = LATE ? side_x - 52 : gW - 64, py = LATE ? GH - 66 : bar_y - 48;
    if (!p->ptr || p->x >= side_x || p->y >= end || (p->x > px - 4 && p->x < px + 44 && p->y > py - 4 && p->y < py + 44)) continue;
    double x, z;
    if (!c3_ground(p->x, p->y, &x, &z)) continue;
    const bool act = p->down & (B_A | (p->ir ? 0 : B_2));
    if (hold[i] != NONE_) {
      const int n = CG.coins;
      if (act) { put(i, x, z); if (CG.coins < n) { rest[i][0] = p->x; rest[i][1] = p->y; } }
      if (fabsf(p->x - rest[i][0]) + fabsf(p->y - rest[i][1]) < 14) continue;
      rest[i][0] = -99;
      if (hold[i] != NONE_) hand[i] = (C3Hand){.kind = hold[i], .skin = i, .x = x, .z = z, .show = true, .ok = CG.coins >= cu_kinds[hold[i]].price && cu_can_place(hold[i], x, z)};
    } else if (act) choose(p->x, p->y);
  }
}

// ---------- menus ----------
static void scrim(void) { rect(0, 0, gW, GH, 0x06090ec7); }
static const char *name(void) { return signed_in() && save.name[0] ? save.name : "Player"; }
static int faces(void) { return CU_KINDS + 5; }
static void main_menu(void) {
  const float x = LATE ? 62 : 40, mid = gW * .45f, far = gW * .8f;
  grad4(0, 0, mid, GH, 0x06090eed, 0x06090e9e, 0x06090e9e, 0x06090eed); grad4(mid, 0, far - mid, GH, 0x06090e9e, 0x06090e1a, 0x06090e1a, 0x06090e9e); rect(far, 0, gW - far, GH, 0x06090e1a);
  hop_cubes(x, 40, 22);
  tex_draw(&t_title, x - 4, 64, 420 * .74f, 212 * .74f, 0xffffffff);
  text_wrap(FY, 16, x, 234, 330, 20, 3, MUTED, "The cubes are marching on your base. Place your squad along the road and stop them before they get through.");
  char b[24]; float tx = x;
  #define BIT(c, s) text(FY, 15.5f, tx, 303, AL, c, s); tx += text_w(FY, 15.5f, s) + 6;
  BIT(MUTED, "Best wave") snprintf(b, sizeof b, "%d", CG.stats.best); BIT(INK_, b) BIT(0xb6bec766, "|") BIT(MUTED, "Cubes destroyed") snprintf(b, sizeof b, "%d", CG.stats.kills); BIT(INK_, b)
  ui_first();
  if (button(x, 320, 300, 40, "Play", PRIMARY, true)) { leave(); CG.guest = false; begin(CUM_SOLO); return; }
  if (button(x, 367, 300, 38, "Online: Co-op · Versus", PRIMARY, true)) { scr = ONLINE; match.st = M_IDLE; match.error[0] = 0; }
  if (button(x, 412, 146, 36, "Settings", PLAIN, true)) { from = MAIN; scr = SETTINGS; }
  if (button(x + 154, 412, 146, 36, "Leave", PLAIN, true) || back_()) { leave(); tune_end(); left_ = true; input_sideways(false); ui_nav(true); scene_go(shop_home); return; }
  if (link_(x + 322, 430, "How to play", AL)) { from = MAIN; scr = HOWTO; }
  // whoever's playing
  char lv[24]; snprintf(lv, sizeof lv, "LEVEL %d", cu_level(CG.stats.xp));
  const float w = 44 + 30 + fmax(text_w(FY, 16, name()), text_w(FY, 12.5f, lv)), px = gW - 30 - w; float g = 0;
  if (ui_hot(px, 26, w, 54, &g, NULL)) { scr = PROFILE; play_("click"); }
  frame(px, 26, w, 54, 13, lerpc(LINE_, 0xffffffff, g), lerpc(0x0c1016d1, 0x2a333fe0, g)); face(P.face, px + 6, 31, 44, 9); text(FY, 16, px + 60, 45, AL, INK_, name()); text(FY, 12.5f, px + 60, 63, AL, GOLDHI, lv);
}
static void profile(void) {
  const float w = 580, x = gW / 2 - w / 2; char b[32];
  const int l = cu_level(CG.stats.xp), a = cu_level_xp(l), z = cu_level_xp(l + 1);
  scrim();
  face(P.face, x, 26, 62, 13); text(FX, 27, x + 76, 46, AL, INK_, name()); text(FY, 13.5f, x + 76, 72, AL, MUTED, signed_in() ? "Your name is your Arcade account’s." : "Sign in from The Arcade’s Settings to use your name.");
  textf(FY, 15.5f, x, 104, AL, INK_, "Level %d", l); textf(FY, 15.5f, x + w, 104, AR, MUTED, "%d / %d XP", (int)CG.stats.xp - a, z - a); bar(x, 117, w, 9, (CG.stats.xp - a) / (float)(z - a), GOLD, GOLDHI);
  const char *const n[8] = {"Best wave", "Cubes destroyed", "Games played", "Waves cleared", "Towers placed", "Coins earned", "Time played", "Versus wins"};
  const int v[8] = {CG.stats.best, CG.stats.kills, P.games, CG.stats.waves, CG.stats.towers, P.coins, P.secs, P.wins};
  for (int i = 0; i < 8; i++) { if (i == 6) { if (v[i] >= 3600) snprintf(b, sizeof b, "%dh %dm", v[i] / 3600, v[i] / 60 % 60); else snprintf(b, sizeof b, "%dm %ds", v[i] / 60, v[i] % 60); } else snprintf(b, sizeof b, "%d", v[i]); stat(x + i % 4 * 147, 136 + i / 4 * 54, 139, 47, n[i], b); }
  spaced(FY, 12.5f, .16f, x, 256, AL, MUTED, "PROFILE PICTURE");
  for (int i = 0; i < faces(); i++) {
    const float fx_ = x + i % 14 * 41.6f, fy = 268 + i / 14 * 43; float g = 0;
    if (i == P.face) ui_first();
    if (ui_hot(fx_, fy, 38, 39, &g, NULL)) { P.face = i; play_("click"); keep(); }
    frame(fx_, fy, 38, 39, 8, i == P.face ? GOLD : lerpc(LINE_, 0xffffffff, g), i == P.face ? 0xf5b82e40 : 0xffffff0d); face(i, fx_ + 2, fy + 2.5f, 34, 6);
  }
  if (button(gW / 2 - 130, 408, 260, 38, "Back", PRIMARY, true) || back_()) scr = MAIN;
}
static void set_row(float x, float y, float w, const char *n) { text(FY, 16.5f, x, y + 23, AL, INK_, n); rect(x, y + 46, w, 1, LINE_); }
static void settings(void) {
  const float w = 480, x = gW / 2 - w / 2, r = x + w; int v;
  scrim(); text(FX, 32, gW / 2, 54, AC, INK_, "Settings");
  const float y = 84;
  set_row(x, y, w, "Volume"); set_row(x, y + 47, w, "Music"); set_row(x, y + 94, w, "Graphics"); set_row(x, y + 141, w, "Auto-start waves");
  for (int d = 0; d < 2; d++) { float g = 0; const float bx = d ? r - 86 : r - 286; if (ui_hot(bx, y + 7, 34, 32, &g, NULL)) { const int q = P.vol + (d ? 5 : -5); P.vol = q < 0 ? 0 : q > 100 ? 100 : q; play_("click"); keep(); } box_(bx, y + 7, 34, 32, 8, lerpc(0x46505cff, 0xffffffff, g), lerpc(0x242c36ff, 0x3d4855ff, g)); rect(bx + 11, y + 22, 12, 2, GOLD); if (d) rect(bx + 16, y + 17, 2, 12, GOLD); }
  bar(r - 242, y + 20, 146, 6, 1, 0x3a4450ff, 0x3a4450ff); if (P.vol > 4) bar(r - 242, y + 20, 146, 6, P.vol / 100.0f, GOLD, GOLD); circle(r - 242 + 146 * P.vol / 100.0f, y + 23, 8, GOLDHI); textf(FY, 15.5f, r, y + 23, AR, INK_, "%d%%", P.vol);
  if ((v = seg2(r - 140, y + 54, "On", "Off", P.quiet)) >= 0) { P.quiet = v; keep(); }
  if ((v = seg2(r - 140, y + 101, "High", "Low", P.low)) >= 0) { P.low = v; c3_shadows(!v); keep(); }
  if (tick(r - 24, y + 152, P.autow)) { P.autow ^= 1; CG.autoWave = P.autow; keep(); }
  text(FY, 13.5f, x, y + 204, AL, MUTED, !save.music ? "Music is off in The Arcade’s Settings." : "Low graphics leaves out the shadows.");
  if (button(gW / 2 - 150, y + 228, 300, 36, "Reset all data", BAD, from == MAIN)) scr = RESET;
  ui_first();
  if (button(gW / 2 - 150, y + 274, 300, 40, "Back", PRIMARY, true) || back_()) scr = from;
}
static void reset(void) {
  scrim(); text(FX, 32, gW / 2, 150, AC, INK_, "Reset all data?");
  text_wrap_mid(FY, 16.5f, gW / 2, 192, 440, 22, 3, MUTED, "This deletes your level, stats, best wave, profile picture and settings for this game. It can’t be undone.");
  if (button(gW / 2 - 150, 260, 300, 42, "Yes, delete everything", BAD, true)) { memset(&P, 0, sizeof P); P.magic = KEEP_MAGIC; P.vol = 60; P.face = CU_KINDS; memset(&CG.stats, 0, sizeof CG.stats); c3_shadows(true); keep(); scr = MAIN; }
  ui_first();
  if (button(gW / 2 - 150, 312, 300, 40, "Cancel", PLAIN, true) || back_()) scr = SETTINGS;
}
static void key(float x, float y, const char *k, const char *t) { const float w = text_w(FY, 15, k) + 20; box_(x, y - 15, w, 30, 7, 0x5a6470ff, 0x242c36ff); text(FY, 15, x + w / 2, y, AC, GOLDHI, k); text_fit(FY, 15, x + w + 10, y, 262 - w, AL, INK_, t); }
static void howto(void) {
  const float x = gW / 2 - 284, r = gW / 2 + 12;
  scrim(); text(FX, 30, gW / 2, 48, AC, INK_, "How to play");
  key(x, 94, "Point + A", "Pick a unit, then place it"); key(r, 94, "B", "Put it back, or close");
  key(x, 132, "-", "Start the next wave"); key(r, 132, "1", "Speed: 1×, 2×, 3× (or C, Z)");
  key(x, 170, "+ Pad", "Scroll the shop"); key(r, 170, "+", "Pause");
  key(x, 208, "Sideways", "+ Pad moves, 2 picks, 1 cancels"); key(r, 208, "2+ remotes", "Build together, a hand each");
  rect(x, 236, 568, 1, LINE_);
  static const struct { int f; const char *t; } T[3] = {{CU_SNIPER, "Press A on a unit in the field to see its two upgrade paths. Your first upgrade picks one and locks the other."}, {CU_FARM, "Farms pay 20 coins after every wave. You can have three. Selling a unit gives back 70% of what you spent on it."}, {CU_KINDS + 4, "From wave 15, and every 5 waves after it, the King Cube comes. It summons five red cubes every 6 seconds."}};
  for (int i = 0; i < 3; i++) { face(T[i].f, x, 248 + i * 52, 44, 10); text_wrap(FY, 15, x + 56, 261 + i * 52, 510, 19, 2, MUTED, T[i].t); }
  ui_first();
  if (button(gW / 2 - 130, 410, 260, 38, "Back", PRIMARY, true) || back_()) scr = from;
}
static void online(void) {
  const float w = 560, x = gW / 2 - w / 2;
  if (typing) {
    char c[204]; const int k = kb_frame(c);
    if (k) typing = false;
    if (k == 1) { if (strlen(c) == 5) { match_kind(mode == CUM_VS ? "vs" : "coop", 1); match_join("ctd", "", c); net = true; } else { match.st = M_FAILED; strcpy(match.error, "Type the 5-letter room code."); } }
    return;
  }
  const bool on = signed_in(), idle = !net;
  scrim(); text(FX, 32, gW / 2, 50, AC, INK_, "Play online");
  for (int i = 0; i < 2; i++) {
    const float bx = x + i * 285; float g = 0; const bool is = mode == (i ? CUM_VS : CUM_COOP);
    if (idle && ui_hot(bx, 78, 275, 128, &g, NULL)) { mode = i ? CUM_VS : CUM_COOP; play_("click"); }
    frame(bx, 78, 275, 128, 13, is ? GOLD : lerpc(LINE_, 0xffffffff, g), is ? 0xf5b82e24 : 0xffffff0d); if (is) frame(bx + 1, 79, 273, 126, 12, GOLD, 0);
    text(FX, 21, bx + 14, 101, AL, INK_, i ? "Versus" : "Co-op");
    text_wrap(FY, 14, bx + 14, 125, 250, 17, 5, MUTED, i ? "Same map, same waves, one base each. You can watch your rival’s map. Waves start on their own. The last base standing wins." : "Two players defend one base together. You both place your own units with your own coins. The cubes are 50% tougher.");
  }
  ui_first();
  if (button(x, 220, w, 42, "Quick match", PRIMARY, on && idle)) { match_kind(mode == CUM_VS ? "vs" : "coop", 1); match_quick("ctd", mode == CUM_VS ? "ctd-lobby-vs" : "ctd-lobby-coop", ""); net = true; }
  if (button(x, 272, 275, 40, "Create private room", PLAIN, on && idle)) { match_kind(mode == CUM_VS ? "vs" : "coop", 1); match_create("ctd", ""); net = true; }
  if (button(x + 285, 272, 275, 40, "Join with a code", PLAIN, on && idle)) { typing = true; kb_open("Room code", "", 5, KB_CODE); }
  char b[160] = ""; Col c = GOLDHI; const char *m = mode == CUM_VS ? "Versus" : "Co-op";
  if (!on) { strcpy(b, "Sign in from The Arcade’s Settings first. Then you can play people on the website and on other Wiis."); c = MUTED; }
  else switch (match.st) {
    case M_JOINING: strcpy(b, "Connecting…"); break;
    case M_QUEUE: if (match.waiting > 1) strcpy(b, "Pairing up…"); else snprintf(b, sizeof b, "Looking for another player… (%s)", m); break;
    case M_SEATING: strcpy(b, "Pairing up…"); break;
    case M_TABLE_WAIT: if (match.host) snprintf(b, sizeof b, "Waiting for a friend to join (%s)", m); else snprintf(b, sizeof b, "Joining %s…", match.code); break;
    case M_PLAYING: snprintf(b, sizeof b, "Matched with %s!", match.name); break;
    case M_FAILED: snprintf(b, sizeof b, "%s", match.error); c = 0xfca5a5ff; break;
    default: break;
  }
  if (net && match.st == M_TABLE_WAIT && match.host) { text(FY, 16, gW / 2 - 50, 344, AR, MUTED, "Room code"); spaced(FX, 30, .14f, gW / 2 - 36, 343, AL, INK_, match.code); text(FY, 16, gW / 2, 374, AC, c, b); }
  else text_wrap_mid(FY, 16, gW / 2, 340, w - 20, 21, 3, c, b);
  if (net) { ui_spinner(gW / 2 - 150 - 26, 423, 12, GOLD); if (button(gW / 2 - 150, 404, 300, 40, "Cancel", PLAIN, true) || back_()) { leave(); match.error[0] = 0; } }
  else if (button(gW / 2 - 150, 404, 300, 40, "Back", PLAIN, true) || back_()) scr = MAIN;
}
static void paused(void) {
  scrim(); text(FX, 34, gW / 2, 104, AC, INK_, "Paused");
  if (net) text(FY, 15, gW / 2, 136, AC, GOLDHI, "Online games don’t stop.");
  ui_first();
  if (button(gW / 2 - 150, 158, 300, 44, "Resume", PRIMARY, true) || any.down & (B_B | B_PLUS | B_HOME)) { scr = PLAY; return; }
  if (button(gW / 2 - 150, 212, 300, 40, "Settings", PLAIN, true)) { from = PAUSE; scr = SETTINGS; }
  if (button(gW / 2 - 150, 262, 300, 40, "How to play", PLAIN, true)) { from = PAUSE; scr = HOWTO; }
  if (button(gW / 2 - 150, 312, 300, 40, "Quit to menu", PLAIN, true)) to_menu();
}
static void over(void) {
  const float x = gW / 2 - 220; const bool online_ = net || !strncmp(eyebrow, "VERSUS", 6) || !strncmp(eyebrow, "CO-OP", 5);
  scrim(); spaced(FY, 14, .14f, gW / 2, 78, AC, GOLD, eyebrow); text_fit(FX, 34, gW / 2, 112, 560, AC, INK_, headline);
  text_wrap_mid(FY, 16.5f, gW / 2, 150, 520, 22, 3, MUTED, story);
  for (int i = 0; i < stats_n; i++) stat(x + i % 2 * 224, 200 + i / 2 * 60, 216, 52, stat_n[i], stat_v[i]);
  ui_first();
  if (button(gW / 2 - 150, 336, 300, 44, online_ ? "Back to online" : "Play again", PRIMARY, true)) { if (online_) { to_menu(); scr = ONLINE; match.st = M_IDLE; match.error[0] = 0; } else begin(CUM_SOLO); return; }
  if (button(gW / 2 - 150, 390, 300, 40, "Main menu", PLAIN, true) || back_()) to_menu();
}

// ---------- music: the website's two tunes ----------
static double song(int w, Loop *l) {
  static const struct { int bpm, key, prog[4][4], n, scale[5], seed; } T[2] = {{132, 57, {{0, 3, 7}, {-4, 0, 3}, {3, 7, 10}, {-2, 2, 5}}, 3, {0, 3, 5, 7, 10}, 7}, {92, 60, {{0, 4, 7, 11}, {-3, 0, 4, 7}, {5, 9, 12, 16}, {7, 11, 14, 17}}, 4, {0, 2, 4, 7, 9}, 3}};
  const double sp = 60.0 / T[w].bpm / 4;
  if (!l) return sp * 64;
  double s = T[w].seed * 101 + 5; int d = 4, mel[64];
  #define R_ (s = fmod(s * 16807, 2147483647), (s - 1) / 2147483646)
  for (int i = 0; i < 64; i++) { if (R_ < (w ? .4 : .25)) { mel[i] = 0; continue; } d += (int)floor((R_ - .5) * 3 + .5); d = d < 0 ? 0 : d > 9 ? 9 : d; mel[i] = T[w].key + T[w].scale[d % 5] + 12 * (d / 5); }
  #define HZ(n) (440 * powf(2, ((n) - 69) / 12.0f))
  #define NOTE(k, n, len, v, cut) tune_note(l, t, &(Note){k, HZ(n), len, v, .01f, .0001f, 0, 0, cut})
  #define KICK(v) tune_note(l, t, &(Note){N_KICK, 140, .18f, v, 0, .0001f, 45, .12f})
  #define SNARE(v) tune_note(l, t, &(Note){N_CLAP, 1700, .12f, v, 0, .0001f})
  #define HAT(v) tune_note(l, t, &(Note){N_HAT, 7000, .04f, v, 0, .0001f})
  for (int i = 0; i < 64; i++) {
    const int b = i & 15, n = T[w].n, *ch = T[w].prog[i >> 4], key = T[w].key, m = mel[i]; const double t = i * sp;
    if (!w) {
      if (b == 0 || b == 8 || b == 11) KICK(.5f);
      if (b == 4 || b == 12) SNARE(.18f);
      if (b % 2 == 0) HAT(.05f);
      if (b == 0 || b == 3 || b == 6 || b == 8 || b == 11 || b == 14) NOTE(N_TRI, key + ch[0] - 12, sp * 1.8, .22f, 0);
      NOTE(N_SQUARE, key + ch[b % n] + 12, sp * .8, .028f, 2600);
      if (m && b % 2 == 0) NOTE(N_SQUARE, m + 12, sp * 1.7, .05f, 3200);
    } else {
      if (b == 0 || b == 10) KICK(.28f);
      if (b == 8) SNARE(.06f);
      if (b % 4 == 2) HAT(.025f);
      if (b == 0 || b == 8) NOTE(N_TRI, key + ch[0] - 12, sp * 7, .2f, 0);
      if (b == 0) for (int k = 0; k < n; k++) NOTE(N_TRI, key + ch[k], sp * 15, .035f, 0);
      if (b % 2 == 0) NOTE(N_SINE, key + ch[b / 2 % n] + 12, sp * 1.6, .03f, 0);
      if (m && b % 4 == 0) NOTE(N_TRI, m + 12, sp * 3.5, .07f, 0);
    }
  }
  return sp * 64;
}

void cube_scene(void) {
  static u64 last; static u32 seen;
  if (seen + 1 != gFrame) left_ = false;                          // back again
  seen = gFrame;
  if (!pack_use(pack_cube_bin)) { if (open_) c3_free(); rect(0, 0, gW, GH, 0x0d1117ff); ui_spinner(gW / 2, GH / 2, 26, GOLD); open_ = false; return; }
  const u64 t = gettime();
  if (!open_) {
    open_ = true; last = t; srand(t);
    pack_tex(&t_av, "av"); pack_tex(&t_coin, "coin"); pack_tex(&t_disc, "disc"); pack_tex(&t_title, "title"); pack_tex(&t_big, "big"); pack_tex(&t_small, "small");
    font_pack(FX, &t_big, pack_data("big.g", NULL)); font_pack(FY, &t_small, pack_data("small.g", NULL));
    memset(&CG, 0, sizeof CG);
    cu_random = dice; cu_sound = sound; cu_fx = fx; cu_event = event;
    if (file_read("cube", &P, sizeof P) != sizeof P || P.magic != KEEP_MAGIC || P.vol > 100 || P.face >= faces()) { memset(&P, 0, sizeof P); P.magic = KEEP_MAGIC; P.vol = 60; P.face = CU_KINDS; }
    CG.stats.xp = P.xp; CG.stats.best = P.best; CG.stats.kills = P.kills; CG.stats.waves = P.waves; CG.stats.towers = P.towers;
    c3_load(); c3_shadows(!P.low); cu_reset(); cu_demo_squad();
    for (int i = 0; i < 4; i++) hold[i] = NONE_;
    scr = was = MAIN; now = 0; typing = false; net = began = false; npops = 0; tip[0] = 0; ban_t = 0; sel = 0; stage();
  }
  float dt = ticks_to_microsecs(t - last) / 1e6f;
  last = t;
  if (dt > .05f) dt = .05f;
  now += dt;
  if (!left_) { input_sideways(true); ui_nav(scr != PLAY); }
#ifdef TRACE
  const u64 t0 = gettime();
#endif
  const int s0 = scr;
  net_frame(dt);
  const bool fresh = scr != s0;
#ifdef TRACE
  if (any.held & B_1 && any.down & B_MINUS && scr == PLAY) { CG.coins += 5000; CG.nobst = 0; if (any.held & B_Z) CG.wave = 14; static const struct { int k; double x, z; } T[] = {{CU_GUNNER, -13, 3}, {CU_SNIPER, 1, -3}, {CU_FREEZER, 14, 1}, {CU_ARCHER, -26, 2}, {CU_ROCKETEER, 14, -8}, {CU_COMMANDO, -2, 2}, {CU_FARM, 4, 14}, {CU_DEPOT, 24, 4}, {CU_FLAMER, -10, -10}, {CU_SHOTGUNNER, 2, 6}}; for (int i = 0; i < 10; i++) cu_place(T[i].k, T[i].x, T[i].z); }
  if (any.held & B_1 && any.down & B_UP && scr == PLAY) { for (int i = 0; i < 110; i++) cu_make(i % 36, dice() * 56 - 28, dice() * 34 - 17); CG.wave = 40; CG.inWave = true; for (int i = 0; i < 150; i++) { CuCube *c = cu_spawn(i % 4, 5); c->d = dice() * 90; } }
  if (any.held & B_1 && any.down & B_PLUS && scr == PLAY) { any.down = 0; CG.hp = 1; if (!CG.inWave) cu_start_wave(); cu_spawn(CUBE_RED, 1)->d = cu_base_d - 3; }
#endif
  if (scr == PLAY && CG.play && !fresh) hands(dt); else for (int i = 0; i < 4; i++) hand[i].show = false;
  if (CG.play && (scr == PLAY || net)) for (int i = 0; i < speed && CG.play; i++) cu_step(dt, i ? 0 : dt);      // at 3× in three steps, so nothing's missed
  else if (scr <= ONLINE && from != PAUSE) cu_demo(dt);
  if (over_t > 0 && (over_t -= dt) <= 0) scr = OVER;
  if (scr != PAUSE && !(from == PAUSE && (scr == SETTINGS || scr == HOWTO))) c3_step(dt * (scr == PLAY ? speed : 1));
  if (tip_t > 0 && (tip_t -= dt) <= 0) tip[0] = 0;
  if (ban_t > 0) ban_t -= dt;
  for (int i = npops - 1; i >= 0; i--) if ((pops[i].t += dt) >= .9f) { memmove(&pops[i], &pops[i + 1], (npops - i - 1) * sizeof *pops); npops--; }
  if (!left_) { tune_loud(!P.quiet); tune(song, CG.play); tune_frame(); }
  const CuUnit *u = scr == PLAY && sel ? cu_unit(sel) : NULL;
#ifdef TRACE
  const u64 t1 = gettime();
#endif
  c3_draw(hand, 4, u ? u->x : 0, u ? u->z : 0, u ? u->T.range : 0, u ? cu_kinds[u->kind].ring : 0);
#ifdef TRACE
  if (gFrame % 30 == 0) SYS_Report("CUBE rules %u drawing %u\n", (unsigned)ticks_to_microsecs(t1 - t0), (unsigned)ticks_to_microsecs(gettime() - t1));
#endif
  if (scr != was) { ui_refocus(); was = scr; if (scr == PLAY || scr == PAUSE) stage(); }
  const bool game = scr == PLAY || scr == PAUSE || scr == OVER || (from == PAUSE && (scr == SETTINGS || scr == HOWTO));
  if (game) {
    ui_block(scr != PLAY || !CG.play);
    const bool p = hud();
    shop();
    ui_block(false);
    if (scr == PLAY && !fresh && CG.play && (p || any.down & (B_PLUS | B_HOME))) { scr = PAUSE; play_("click"); return; }
  }
  if (fresh || scr != was) return;
  switch (scr) {
    case MAIN: from = MAIN; main_menu(); break;
    case PROFILE: profile(); break;
    case SETTINGS: settings(); break;
    case RESET: reset(); break;
    case HOWTO: howto(); break;
    case ONLINE: online(); break;
    case PAUSE: paused(); break;
    case OVER: over(); break;
  }
}
