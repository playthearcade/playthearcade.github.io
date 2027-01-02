// Snake Rush: the website's game with its own look, its ten modes and its daily challenges, against bots, each other on this
// Wii, or online. The rules are in snakegame.c. Online, one player's machine runs the game and sends everybody the board after
// every move ('snakerush-NAME', as the website does it), and the others only send it their turns; either can be a Wii.
#include "assets.h"
#include "audio.h"
#include "board.h"
#include "input.h"
#include "net.h"
#include "pack.h"
#include "rules.h"
#include "save.h"
#include "snakegame.h"
#include "ui.h"
#include <malloc.h>
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// ---------- the page's own colours, and its lists ----------
#define C_BG    0x0d1a13ffu
#define PANEL   0x153226ffu
#define PANEL2  0x1c4232ffu
#define PANEL3  0x245240ffu
#define WELL    0x0b1711ffu
#define C_INK   0xf2f7eeffu
#define C_MUTE  0x94b3a0ffu
#define LIME    0x8be04effu
#define LIME_D  0x4f9a22ffu
#define C_RED   0xff5a3cffu
#define RED_D   0xb8371dffu
#define C_GOLD  0xffcf3fffu
#define GOLD_D  0xc99600ffu
#define ON_LIME 0x10240affu
#define ON_GOLD 0x3a2600ffu
enum { E_APPLE, E_WRAP, E_WALL, E_PORTAL, E_POISON, E_REVERSE, E_SPEED, E_NIGHT, E_PEACE, E_CUSTOM, E_GHOST, E_FOG, E_RUN, E_MIRROR, E_GOLD, E_ROCKS, E_TIME, E_BOX, E_MAP, E_HOLE, E_TOXIC, E_CHAOS, E_CUP, E_SNAKE, E_STAR, E_FIRE, E_LOCK };
enum { I_SKIN, I_BEST, I_HOW, I_SET, I_BACK, I_PAUSE, I_NEXT, I_PLAY, I_ONLINE, I_BOT, I_QUICK };
static const struct { const char *n; double ms; } SPEEDS[4] = {{"Slow", 165}, {"Normal", 125}, {"Fast", 92}, {"Insane", 66}};
static const struct { const char *n; int w, h; } SIZES[4] = {{"Small", 13, 11}, {"Normal", 17, 15}, {"Large", 24, 19}, {"Huge", 30, 22}};
static const int FRUITS[3] = {1, 3, 5};
enum { P_PLAIN, P_STRIPES, P_DOTS, P_GALAXY, P_RAINBOW };
#define SKIN_N 14
static const struct { const char *n; Col a, b, c; int pat, stars, best; } SKINS[SKIN_N] = {
  {"Blue", 0x4e7cf6ff, 0x2f56c4ff}, {"Lime", 0x3ccf6eff, 0x1f8a45ff}, {"Orange", 0xff8a2bff, 0xc95c0dff}, {"Purple", 0x9b5cf6ff, 0x6a35c2ff}, {"Pink", 0xff5fa8ff, 0xc43579ff},
  {"Gold", 0xffc83dff, 0xc8920fff}, {"Red", 0xef4444ff, 0xb02424ff}, {"Teal", 0x22c6c6ff, 0x118a8aff},
  {"Coral", 0xff7a59ff, 0xc2482cff, 0xffe0d4ff, P_STRIPES, 5, 0}, {"Mint", 0x6fe3b4ff, 0x2f9e74ff, 0xffffffff, P_DOTS, 0, 30}, {"Tiger", 0xff9d1fff, 0xb35f00ff, 0x2a1a0aff, P_STRIPES, 15, 0},
  {"Zebra", 0xf4f4f4ff, 0x8f8f8fff, 0x1d1d1dff, P_STRIPES, 30, 0}, {"Galaxy", 0x4a35a0ff, 0x1d1440ff, 0xffffffff, P_GALAXY, 0, 60}, {"Rainbow", 0xff5a5aff, 0x3a3a4aff, 0, P_RAINBOW, 50, 0}};
static const struct { const char *n, *d; int icon; } RULE_[SK_RULES] = {
  {"Borderless", "Go out one edge, come in the other", E_WRAP}, {"Growing walls", "Every fruit you eat drops a wall", E_WALL}, {"Portals", "Fruit come in pairs: eat one, exit the other", E_PORTAL},
  {"Poison", "Purple fruit are deadly", E_POISON}, {"Reverse", "Each bite flips you: your tail leads", E_REVERSE}, {"Speed up", "Faster with every fruit", E_SPEED},
  {"Peaceful", "Pass through yourself and walls", E_GHOST}, {"Fog", "Only see what's near your head", E_FOG}, {"Runaway fruit", "Fruit run away from you", E_RUN},
  {"Mirror", "Left is right and up is down", E_MIRROR}, {"Gold fruit", "Worth 5, gone in 5 seconds", E_GOLD}, {"Rocks", "Rocks scattered over the board", E_ROCKS}};
#define MODE_N 10
enum { M_CUSTOM = 9 };
static const struct { const char *id, *n, *d; int rules, icon; } MODES[MODE_N] = {
  {"classic", "Classic", "The original. Eat the fruit, grow longer, and don't crash into the walls or your own tail.", 0, E_APPLE},
  {"borderless", "Borderless", "No walls at the edges: go out one side and come straight back in the other.", R_WRAP, E_WRAP},
  {"walls", "Walls", "Every fruit you eat drops a brick wall somewhere. The board slowly fills up.", R_WALLS, E_WALL},
  {"portal", "Portal", "Fruit come in pairs. Bite one and you shoot out of its twin, still going the same way.", R_PORTAL, E_PORTAL},
  {"poison", "Poison", "Purple fruit are poison, and they jump somewhere new every time you eat. One bite and it's over.", R_POISON, E_POISON},
  {"reverse", "Reverse", "Every bite flips you round: your tail becomes your head. Think one move ahead!", R_REVERSE, E_REVERSE},
  {"speed", "Speed Rush", "You get a little faster with every fruit. How long can you keep up?", R_SPEEDUP, E_SPEED},
  {"night", "Night", "Lights out. You only see the board right around your head.", R_FOG, E_NIGHT},
  {"peaceful", "Peaceful", "No game over: glide through your own body and wrap round the edges. Just snack.", R_GHOST | R_WRAP, E_PEACE},
  {"custom", "Custom", "Your own mix of rules. Switch them on and off in Settings.", 0, E_CUSTOM}};
static const u8 ONLINE_MODES[8] = {0, 1, 2, 3, 4, 5, 7, 8};
static const u8 DAILY_ICON[20] = {E_APPLE, E_WRAP, E_WALL, E_PORTAL, E_POISON, E_REVERSE, E_SPEED, E_FOG, E_RUN, E_MIRROR, E_ROCKS, E_GOLD, E_TIME, E_BOX, E_MAP, E_PEACE, E_HOLE, E_TOXIC, E_NIGHT, E_CHAOS};
static const char *const BOTS[8] = {"Noodle", "Slinky", "Hiss", "Zigzag", "Pretzel", "Wiggles", "Sprout", "Coil"};
static const char *const MONTHS[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
static const char *const DAYS[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};

// ---------- what's kept ----------
#define K_MAGIC 0x534e4b31u    // SNK1
#define K_DAYS 2048
typedef struct { u16 day, best; u8 stars, tries; } DayRec;       // day: counted from 1 January 2026
typedef struct {
  u32 magic;
  u8 speed, size, fruit, skin, mode, seen;
  u16 custom;
  struct { u8 who, bots, skill, score, mode; } vs;
  u8 pad[3];
  u16 best[MODE_N][4][4][3];                                     // by mode, board, speed and fruit
  u32 days;
  DayRec d[K_DAYS];
} Keep;
static Keep K;
static void keep(void) { file_write("snake", &K, offsetof(Keep, d) + K.days * sizeof(DayRec)); }
static void keep_load(void) {
  int n = file_read("snake", &K, sizeof K), head = offsetof(Keep, d);
  if (n < head || K.magic != K_MAGIC || K.days > K_DAYS || n < head + (int)(K.days * sizeof(DayRec))) {
    memset(&K, 0, sizeof K);
    K.magic = K_MAGIC; K.speed = K.size = 1; K.seen = 8; K.custom = R_WRAP | R_GOLD; K.vs.who = 1; K.vs.bots = 3; K.vs.skill = 1;
  }
  K.speed &= 3; K.size %= 3; K.fruit %= 3; K.skin %= SKIN_N; K.mode %= MODE_N; K.vs.mode %= MODE_N - 1; K.vs.skill %= 3;
  if (K.vs.who < 1 || K.vs.who > 4) K.vs.who = 1;
}

// ---------- days ----------
typedef struct { int y, m, d; } Day;                             // m: 0 to 11
static Day T;                                                    // today
static int day_no(int y, int m, int d) { int a = m < 2, yy = y - a, mm = m + (a ? 10 : -2), era = yy / 400, yo = yy % 400, dy = (153 * mm + 2) / 5 + d - 1; return era * 146097 + yo * 365 + yo / 4 - yo / 100 + dy - 739922; }   // since 1 January 2026
static int days_in(int y, int m) { return day_no(m == 11 ? y + 1 : y, m == 11 ? 0 : m + 1, 1) - day_no(y, m, 1); }
static int weekday(int y, int m, int d) { return ((day_no(y, m, d) + 3) % 7 + 7) % 7; }       // 0: Monday
static void today(void) {                                        // by the Wii's own clock, as the website goes by the computer's; if that's far out, by the server's
  time_t t = time(NULL);
  double off = net_now() / 1000 - t;
  if (net_clock && (off > 54000 || off < -54000)) t += (time_t)off;
  struct tm *g = gmtime(&t);
  T = (Day){g->tm_year + 1900, g->tm_mon, g->tm_mday};
  if (T.y < 2026) T = (Day){2026, 0, 1};
}
static DayRec *day_rec(int y, int m, int d) { int n = day_no(y, m, d); for (u32 i = 0; i < K.days; i++) if (K.d[i].day == n) return &K.d[i]; return NULL; }
static int stars_all(void) { int n = 0; for (u32 i = 0; i < K.days; i++) n += K.d[i].stars; return n; }
static int best_all(void) { int b = 0; const u16 *p = &K.best[0][0][0][0]; for (int i = 0; i < MODE_N * 48; i++) if (p[i] > b) b = p[i]; return b; }
static int streak(void) {
  int n = 0, t = day_no(T.y, T.m, T.d);
  bool first = true;
  for (;; t--) {
    bool done = false;
    for (u32 i = 0; i < K.days; i++) if (K.d[i].day == t && K.d[i].stars) done = true;
    if (!done && !first) return n;
    n += done; first = false;
  }
}
static bool skin_open(int i) { return SKINS[i].stars ? stars_all() >= SKINS[i].stars : SKINS[i].best ? best_all() >= SKINS[i].best : true; }
static int skins_open(void) { int n = 0; for (int i = 0; i < SKIN_N; i++) n += skin_open(i); return n; }
static int my_skin(void) { if (!skin_open(K.skin)) K.skin = 0; return K.skin; }
static void clean(char *to, const char *s) {                     // names as the website allows them
  int n = 0;
  while (*s == ' ') s++;
  for (; *s && n < 16; s++) if ((*s >= '0' && *s <= '9') || ((*s | 32) >= 'a' && (*s | 32) <= 'z') || strchr("_ .'-", *s)) to[n++] = *s;
  while (n && to[n - 1] == ' ') n--;
  to[n] = 0;
  if (!n) strcpy(to, "Player");
}
static const char *my_name(void) {
  static char n[20];
  static int k;
  if (!k) { u32 r; rand_bytes(&r, 4); k = 10 + r % 90; }
  if (signed_in()) clean(n, save.name); else sprintf(n, "Snake %d", k);
  return n;
}

// ---------- drawing: the pieces ----------
static Tex t_apple, t_poison, t_gold, t_rock, t_wall, t_hole, t_swirl, t_emoji, t_icons, t_star, t_scales, t_disp, t_body;
static void art_load(void) {
  static const struct { Tex *t; const char *n; } a[] = {{&t_apple, "apple"}, {&t_poison, "poison"}, {&t_gold, "gold"}, {&t_rock, "rock"}, {&t_wall, "wall"}, {&t_hole, "hole"}, {&t_swirl, "swirl"}, {&t_emoji, "emoji"}, {&t_icons, "icons"}, {&t_star, "star"}, {&t_scales, "scales"}, {&t_disp, "disp"}, {&t_body, "body"}};
  for (unsigned i = 0; i < sizeof a / sizeof *a; i++) pack_tex(a[i].t, a[i].n);
  font_pack(FX, &t_disp, pack_data("disp.g", NULL)); font_pack(FY, &t_body, pack_data("body.g", NULL));
}
static void part(Tex *t, float x, float y, float w, float h, float turn, float s0, float t0, float s1, float t1, Col c) {
  float co = cosf(turn), si = sinf(turn), p[4][2];
  for (int i = 0; i < 4; i++) { float a = (i == 1 || i == 2 ? .5f : -.5f) * w, b = (i > 1 ? .5f : -.5f) * h; p[i][0] = x + a * co - b * si; p[i][1] = y + a * si + b * co; }
  tex_part(t, p, s0, t0, s1, t1, c);
}
static void emoji(int e, float x, float y, float s, float a) { part(&t_emoji, x, y, s, s, 0, e % 9 / 9.0f, e / 9 / 3.0f, (e % 9 + 1) / 9.0f, (e / 9 + 1) / 3.0f, alpha(0xffffffff, a)); }
static void icon(int k, float x, float y, float s, Col c) { mask_part(&t_icons, x - s / 2, y - s / 2, s, s, k / 11.0f, 0, (k + 1) / 11.0f, 1, c); }
static void soft(float x, float y, float w, float h, float r, Col c) { rrect(x, y, w, h, r, c, c); }
static void star(float x, float y, float s, Col c) { mask_draw(&t_star, x - s / 2, y - s / 2, s, s, c); }
static void stars(float x, float y, float s, float step, int got, Col on, Col off) { for (int i = 0; i < 3; i++) star(x + i * step, y, s, i < got ? on : off); }
static void shady(float px, float x, float y, Align a, Col c, Col edge, float drop, const char *s) { text(FX, px, x, y + drop, a, edge, s); text(FX, px, x, y, a, c, s); }

// ---------- drawing: the snakes ----------
static Col hue(float k, float t) {                                // hsl(k * 24 + t * 90, 92%, 62%)
  float h = fmodf(k * 24 + t * 90, 360) / 60, c = .76f * .92f, m = .62f - c / 2, x = c * (1 - fabsf(fmodf(h, 2) - 1)), r = h < 1 || h >= 5 ? c : h < 2 || h >= 4 ? x : 0, g = h < 1 ? x : h < 3 ? c : h < 4 ? x : 0, b = h < 2 ? 0 : h < 3 ? x : h < 5 ? c : x;
  return (u32)((r + m) * 255) << 24 | (u32)((g + m) * 255) << 16 | (u32)((b + m) * 255) << 8 | 255;
}
static bool touching(const float *a, const float *b) { return fabsf(a[0] - b[0]) + fabsf(a[1] - b[1]) <= 1.5f; }
typedef struct { int dir; bool dead, tongue; float al, t; const float *lump; int nl; } Look;
static float pix[SK_LEN][2];
static void pass(const float (*p)[2], int n, float cs, float w, Col c, float oy, const Look *o) {
  float (*q)[2] = pix;
  for (int i = 0; i < n; i++) { q[i][0] = p[i][0] * cs; q[i][1] = p[i][1] * cs + oy; }
  bool thin = o->al < 1 || (c & 255) < 255;
  if (thin) gfx_once(true);
  for (int a = 0, b; a < n; a = b) { for (b = a + 1; b < n && touching(p[b - 1], p[b]); b++); stroke(q + a, b - a, w, alpha(c, o->al), NULL); }
  if (thin) gfx_once(false);
}
static void snake_draw(const float (*p)[2], int n, float cs, int k, const Look *o) {      // p: the middles of its cells, in cells, the head first
  static Col each[SK_LEN];
  const Col A = SKINS[k].a, B = SKINS[k].b, C = SKINS[k].c;
  const int pat = SKINS[k].pat;
  if (!n) return;
  pass(p, n, cs, cs * .82f, B, 0, o);
  if (pat == P_RAINBOW) {
    for (int i = 0; i < n; i++) { pix[i][0] = p[i][0] * cs; pix[i][1] = p[i][1] * cs; each[i] = alpha(hue(i, o->t), o->al); }
    for (int a = 0, b; a < n; a = b) { for (b = a + 1; b < n && touching(p[b - 1], p[b]); b++); stroke((const float (*)[2])pix + a, b - a, cs * .66f, 0, each + a); }
  } else pass(p, n, cs, cs * .66f, A, 0, o);
  for (int i = 0; i < o->nl; i++) {                               // a bite of fruit travelling down the body
    int j = (int)o->lump[i];
    if (j >= n || j < 0) continue;
    const float u = o->lump[i] - j, *a = p[j], *b = j + 1 < n && touching(a, p[j + 1]) ? p[j + 1] : a;
    float x = (a[0] + (b[0] - a[0]) * u) * cs, y = (a[1] + (b[1] - a[1]) * u) * cs;
    circle(x, y, cs * .5f, alpha(B, o->al)); circle(x, y, cs * .42f, alpha(pat == P_RAINBOW ? hue(j, o->t) : A, o->al));
  }
  if (pat && pat != P_RAINBOW) for (int i = 1; i < n; i++) {
    float vx = p[i - 1][0] - p[i][0], vy = p[i - 1][1] - p[i][1], l = sqrtf(vx * vx + vy * vy), x = p[i][0] * cs, y = p[i][1] * cs;
    if (l > 1.5f || l < 1e-5f) { vx = 1; vy = 0; } else { vx /= l; vy /= l; }
    if (pat == P_STRIPES) { if (i % 2) continue; float q[2][2] = {{x - vy * cs * .29f, y + vx * cs * .29f}, {x + vy * cs * .29f, y - vx * cs * .29f}}; stroke((const float (*)[2])q, 2, cs * .2f, alpha(C, o->al), NULL); }
    else if (pat == P_DOTS) { float d = (i % 2 ? 1 : -1) * cs * .14f; circle(x - vy * d, y + vx * d, cs * .085f, alpha(C, o->al)); }
    else { float r = i * 37 % 7 / 7.0f, d = (r - .5f) * cs * .45f; circle(x - vy * d, y + vx * d, cs * (.035f + r * .05f), alpha(C, o->al * (.45f + r * .55f))); }
  }
  pass(p, n, cs, cs * .18f, 0xffffff33, -cs * .12f, o);
  float vx, vy, l;
  if (n > 1) { vx = p[0][0] - p[1][0]; vy = p[0][1] - p[1][1]; } else { vx = sk_dx[o->dir]; vy = sk_dy[o->dir]; }
  l = sqrtf(vx * vx + vy * vy);
  if (l > 1.5f || l < 1e-5f) { vx = sk_dx[o->dir]; vy = sk_dy[o->dir]; } else { vx /= l; vy /= l; }
  float hx = p[0][0] * cs, hy = p[0][1] * cs, nx = -vy, ny = vx;
  circle(hx, hy, cs * .45f, alpha(B, o->al)); circle(hx, hy, cs * .37f, alpha(pat == P_RAINBOW ? hue(0, o->t) : A, o->al));
  for (int s = -1; s <= 1; s += 2) {
    float x = hx + vx * cs * .12f + nx * cs * .2f * s, y = hy + vy * cs * .12f + ny * cs * .2f * s, e = cs * .09f;
    if (o->dead) {
      const float a[2][2] = {{x - e, y - e}, {x + e, y + e}}, b[2][2] = {{x + e, y - e}, {x - e, y + e}};
      stroke(a, 2, cs * .09f, alpha(0x1a1a1aff, o->al), NULL); stroke(b, 2, cs * .09f, alpha(0x1a1a1aff, o->al), NULL);
    } else { circle(x, y, cs * .13f, 0xffffffff); circle(x + vx * cs * .05f, y + vy * cs * .05f, cs * .07f, 0x14161cff); }
  }
  if (o->tongue && !o->dead) {
    float tx = hx + vx * cs * .4f, ty = hy + vy * cs * .4f, ex = tx + vx * cs * .22f, ey = ty + vy * cs * .22f, f = cs * .1f;
    const float a[2][2] = {{tx, ty}, {ex, ey}}, b[3][2] = {{ex + (vx + nx) * f, ey + (vy + ny) * f}, {ex, ey}, {ex + (vx - nx) * f, ey + (vy - ny) * f}};
    stroke(a, 2, cs * .07f, 0xe8222eff, NULL); stroke(b, 3, cs * .07f, 0xe8222eff, NULL);
  }
}

// ---------- drawing: a board ----------
typedef struct { SnakeSim s; struct { float l[24]; int n; double dead_at; } v[SK_MAX]; } Board;       // and how far each bite has got down each snake
static Board game, demo;
static double now;                                                // this frame's time, in milliseconds
static float pts[SK_LEN][2];
static int points(const SnakeSim *S, const Snake *s, float a, int max) {
  int n = s->len < max ? s->len : max;
  for (int k = 0; k < n; k++) {
    int c = s->body[k], q = k < s->plen ? s->prev[k] : c;
    float x = c % S->w + .5f, y = c / S->w + .5f;
    if (q != c) { float px = q % S->w + .5f, py = q / S->w + .5f; if (fabsf(x - px) + fabsf(y - py) <= 1.01f) { x = px + (x - px) * a; y = py + (y - py) * a; } }
    pts[k][0] = x; pts[k][1] = y;
  }
  return n;
}
static void fruit_draw(const SnakeSim *S, const SkFruit *f, float cs, float a) {
  float x = (f->c % S->w + .5f) * cs, y = (f->c / S->w + .5f) * cs, t = now / 1000;
  if (f->t == 'o') {
    int k = f->p % 5;
    part(&t_hole, x, y, cs, cs, 0, k / 5.0f, 0, (k + 1) / 5.0f, 1, 0xffffffff); part(&t_swirl, x, y, cs, cs, t * 3, k / 5.0f, 0, (k + 1) / 5.0f, 1, 0xffffffff);
    return;
  }
  float s = cs * (1 + .05f * sinf(t * 4 + x * .05f));
  part(f->t == 'p' ? &t_poison : f->t == 'g' ? &t_gold : &t_apple, x, y, s, s, 0, 0, 0, 1, 1, 0xffffffff);
  if (f->t == 'g' && f->life) {                                   // how long it has left
    float left = (f->exp - S->tick - a) / f->life, r[26][2];
    int n = (int)(left * 24) + 2;
    if (left <= 0) return;
    if (left > 1) { left = 1; n = 26; }
    for (int i = 0; i < n; i++) { float k = -1.5708f + 6.2832f * left * i / (n - 1); r[i][0] = x + cosf(k) * cs * .47f; r[i][1] = y + sinf(k) * cs * .47f; }
    stroke((const float (*)[2])r, n, cs * .08f, 0xffffffd8, NULL);
  }
}
static void fog(const SnakeSim *S, const int *who, int n, float a, float cs) {      // dark, but for round these heads
  static float f[2 * 22 + 1][2 * 30 + 1];
  const int W = S->w * 2, H = S->h * 2;
  float hx[4], hy[4];
  for (int i = 0; i < n; i++) { const Snake *s = &S->s[who[i]]; points(S, s, s->alive ? a : 1, 1); hx[i] = pts[0][0]; hy[i] = pts[0][1]; }
  for (int y = 0; y <= H; y++) for (int x = 0; x <= W; x++) {
    float k = .97f;
    for (int i = 0; i < n; i++) { float dx = x * .5f - hx[i], dy = y * .5f - hy[i], d = (sqrtf(dx * dx + dy * dy) - 2.2f) / 2.6f; k *= d < 0 ? 0 : d > 1 ? 1 : d; }
    f[y][x] = k;
  }
  cs /= 2;
  for (int y = 0; y < H; y++) for (int x = 0, e; x < W; x = e) {
    const float k = f[y][x];
    const Col c = 0x060a08ff;
    for (e = x; e < W && f[y][e] == k && f[y + 1][e] == k && f[y][e + 1] == k && f[y + 1][e + 1] == k; e++);      // squares all of one darkness go together
    if (e > x) { if (k > 0) rect(x * cs, y * cs, (e - x) * cs, cs, alpha(c, k)); }
    else { e = x + 1; grad4(x * cs, y * cs, cs, cs, alpha(c, k), alpha(c, f[y][e]), alpha(c, f[y + 1][e]), alpha(c, f[y + 1][x])); }
  }
}
static void board_draw(Board *B, float a, float cs, bool names, int me) {
  const SnakeSim *S = &B->s;
  rect(0, 0, S->w * cs, S->h * cs, 0xaad751ff);
  for (int y = 0; y < S->h; y++) for (int x = y & 1; x < S->w; x += 2) rect(x * cs, y * cs, cs, cs, 0xa2d149ff);
  for (int c = 0; c < S->n; c++) if (S->solid[c]) tex_draw(S->solid[c] == 2 ? &t_rock : &t_wall, c % S->w * cs, c / S->w * cs, cs, cs, 0xffffffff);
  for (int i = 0; i < S->nf; i++) fruit_draw(S, &S->f[i], cs, a);
  bool multi = S->ns > 1;
  for (int i = 0; i < S->ns; i++) {
    const Snake *s = &S->s[i];
    Look o = {.dir = s->dir, .dead = !s->alive, .al = 1, .t = now / 1000, .tongue = s->alive && sinf(now / 1000 * 2.3f + i) > .92f};
    if (s->left) continue;
    if (!s->alive && multi) {                                     // a crashed snake fades away: it's in nobody's way any more
      float f = 1 - (S->tick - s->dead_tick + a) * S->ms / 1400;
      if (f <= 0) continue;
      o.al = .55f * f;
    }
    double dead = now - B->v[i].dead_at;
    if (!s->alive && !multi && dead < 900 && (int)(dead / 120) % 2) continue;
    float l[24];
    for (int k = 0; k < B->v[i].n; k++) l[k] = B->v[i].l[k] + (s->alive ? a : 0);
    o.lump = l; o.nl = B->v[i].n;
    int n = points(S, s, s->alive ? a : 1, SK_LEN);
    snake_draw((const float (*)[2])pts, n, cs, s->skin % SKIN_N, &o);
  }
  if (multi && names) for (int i = 0; i < S->ns; i++) {
    const Snake *s = &S->s[i];
    if (!s->alive || s->left) continue;
    points(S, s, a, 1);
    char b[32];
    snprintf(b, sizeof b, "%s%s", s->name, me == i ? " (you)" : "");
    float px = cs * .5f < 12 ? 12 : cs * .5f, x = pts[0][0] * cs, y = pts[0][1] * cs - cs * .82f, w = text_w(FY, px, b) + 10;
    soft(x - w / 2, y - px * .62f, w, px * 1.24f, 5, 0x14161eb4); text(FY, px, x, y, AC, 0xffffffff, b);
  }
}
static void lumps(Board *B) {                                     // each bite moves one cell down the body every move
  const SnakeSim *S = &B->s;
  for (int i = 0; i < S->ns; i++) { int n = 0; for (int k = 0; k < B->v[i].n; k++) if (B->v[i].l[k] + 1 < S->s[i].len - 1) B->v[i].l[n++] = B->v[i].l[k] + 1; B->v[i].n = n; }
  for (int k = 0; k < S->nev; k++) {
    int i = S->ev[k].s, t = S->ev[k].t;
    if (i < 0) continue;
    typeof(B->v[0]) *v = &B->v[i];
    if (t == SE_EAT || t == SE_GOLD || t == SE_PORTAL) { if (v->n == 24) memmove(v->l, v->l + 1, 23 * sizeof *v->l), v->n--; v->l[v->n++] = 0; }
    else if (t == SE_FLIP) for (int j = 0; j < v->n; j++) v->l[j] = S->s[i].len - 1 - v->l[j];
    else if (t == SE_DIE || t == SE_SPAWN) v->n = 0;
  }
}
static void wavy(int skin, float x, float y, float w, float h, float al) {         // a snake on a bit of board, to pick from
  float p[64][2], cs = h / 2, cols = w / cs, l[1] = {7};
  int n = 0;
  rect(x, y, w, h, 0xaad751ff);
  for (int r = 0; r < 2; r++) for (int c = r; c < cols; c += 2) rect(x + c * cs, y + r * cs, c + 1 > cols ? (cols - c) * cs : cs, cs, 0xa2d149ff);
  for (float q = cols - .6f; q >= .5f && n < 64; q -= .25f) { p[n][0] = q; p[n++][1] = 1 + .42f * sinf((cols - .6f - q) * 1.7f); }
  Look o = {.dir = 1, .al = 1, .t = now / 1000, .lump = l, .nl = 1};
  gfx_push(x, y, 1, 1); snake_draw((const float (*)[2])p, n, cs, skin, &o); gfx_pop();
  if (al < 1) rect(x, y, w, h, alpha(0x0b1711ff, 1 - al));
}

// ---------- buttons and boxes ----------
enum { ST_LIME, ST_RED, ST_BLUE, ST_GOLD, ST_GRAY };
static bool cbtn(float x, float y, float w, float h, const char *s, int st, int ic, bool on) {
  static const Col c[5][3] = {{LIME, LIME_D, ON_LIME}, {C_RED, RED_D, 0xffffffff}, {0x4e9bffff, 0x2a64c2ff, 0xffffffff}, {C_GOLD, GOLD_D, ON_GOLD}, {0x3a5a4aff, 0x22382dff, C_INK}};
  float g = 0, r = h * .3f;
  bool hit = on && ui_hot(x, y, w, h, &g, NULL);
  Col a = c[st][0], b = c[st][1], t = c[st][2];
  if (!on) { a = 0x46574eff; b = 0x2a352fff; t = 0x0d1a13ff; }
  a = lerpc(a, 0xffffffff, g * .22f);
  soft(x - g * 3, y - g * 3, w + g * 6, h + 4 + g * 6, r + g * 3, alpha(0xffffffff, g * .9f));
  soft(x, y + 4, w, h, r, b); soft(x, y, w, h, r, a);
  float px = h > 52 ? 30 : h > 40 ? 22 : 18, iw = ic < 0 ? 0 : px + 8, tw = text_w(FX, px, s);
  if (tw + iw > w - 16) px *= (w - 16 - iw) / tw, tw = w - 16 - iw;
  if (ic >= 0) icon(ic, x + w / 2 - (tw + iw) / 2 + px / 2, y + h / 2, px * 1.05f, t);
  text(FX, px, x + w / 2 + iw / 2, y + h / 2, AC, t, s);
  if (hit) sfx(S_CLICK);
  return hit;
}
static bool ibtn(float x, float y, float s, int ic, bool on) {
  float g = 0;
  bool hit = on && ui_hot(x, y, s, s, &g, NULL);
  soft(x - g * 2, y - g * 2, s + g * 4, s + 3 + g * 4, s * .3f + g * 2, alpha(0xffffffff, g * .9f));
  soft(x, y + 3, s, s, s * .3f, WELL); soft(x, y, s, s, s * .3f, lerpc(PANEL2, PANEL3, g));
  icon(ic, x + s / 2, y + s / 2, s * .56f, alpha(C_INK, on ? 1 : .3f));
  if (hit) sfx(S_CLICK);
  return hit;
}
static void box(float x, float y, float w, float h) { soft(x, y + 5, w, h, 20, WELL); soft(x, y, w, h, 20, 0x29443aff); soft(x + 1.5f, y + 1.5f, w - 3, h - 3, 18.5f, PANEL); }
static void label(float x, float y, const char *s) { text(FY, 13, x, y, AL, C_MUTE, s); }
// a row of choices; returns the one just picked, or -1. off: which can't be (a bit for each); ic: emoji for each
static int seg(float x, float y, float w, float h, const char *const *names, const u8 *ic, int n, int cur, u32 off, bool locked) {
  float cw = (w - 8) / n;
  int got = -1;
  soft(x, y, w, h, 11, WELL);
  for (int i = 0; i < n; i++) {
    float g = 0, bx = x + 4 + i * cw;
    bool dead = off >> i & 1;
    if (!locked && !dead) { if (ui_hot(bx, y + 3, cw, h - 6, &g, NULL) && i != cur) got = i; }
    if (i == cur) { soft(bx + 1, y + 5, cw - 2, h - 8, 8, LIME_D); soft(bx + 1, y + 3, cw - 2, h - 8, 8, lerpc(LIME, 0xffffffff, g * .3f)); } else if (g > .02f) soft(bx + 1, y + 3, cw - 2, h - 6, 8, alpha(0xffffffff, g * .22f));
    float iw = ic ? 18 : 0, tw = text_w(FY, 15, names[i]), px = 15;
    if (tw + iw > cw - 8) { px *= (cw - 8 - iw) / tw; tw = cw - 8 - iw; }
    if (ic) emoji(ic[i], bx + cw / 2 - (tw + iw) / 2 + 7, y + h / 2 - 1, 17, 1);
    text(FY, px, bx + cw / 2 + iw / 2, y + h / 2 - 1, AC, i == cur ? ON_LIME : alpha(lerpc(C_MUTE, 0xffffffff, g), dead ? .3f : 1), names[i]);
  }
  if (got >= 0) sfx(S_CLICK);
  return got;
}
static float chip(float x, float y, Col bg, int ic, const char *s) {        // returns how wide it is
  float w = text_w(FY, 13, s) + 16 + (ic >= 0 ? 17 : 0);
  soft(x, y - 10, w, 20, 10, bg);
  if (ic >= 0) emoji(ic, x + 15, y, 15, 1);
  text(FY, 13, x + (ic >= 0 ? 26 : 8), y, AL, C_INK, s);
  return w;
}
static void background(void) {
  rect(0, 0, gW, GH, C_BG);
  for (float y = 0; y < GH; y += 192) for (float x = 0; x < gW; x += 320) mask_draw(&t_scales, x, y, 320, 192, 0xffffff09);
  const float glow[2][5] = {{gW / 2, -48, gW * .56f, 200, 0}, {gW, GH * 1.1f, gW * .42f, 170, 1}};
  for (int k = 0; k < 2; k++) for (int i = 0; i < 24; i++) {
    float a = i * .2618f, b = a + .2618f;
    Col c = k ? 0xff5a3c22 : 0x8be04e30;
    const float p[3][2] = {{glow[k][0], glow[k][1]}, {glow[k][0] + cosf(a) * glow[k][2], glow[k][1] + sinf(a) * glow[k][3]}, {glow[k][0] + cosf(b) * glow[k][2], glow[k][1] + sinf(b) * glow[k][3]}};
    const Col cc[3] = {c, c & ~255u, c & ~255u};
    tri3(p, cc);
  }
}
static char note[96];
static double note_at;
static void toast(const char *s) { snprintf(note, sizeof note, "%s", s); note_at = now; }

// ---------- confetti ----------
static struct { float x, y, vx, vy, r, s; Col c; } conf[240];
static int nconf, conf_t;
static float frand(void) { static u32 z = 77; z = z * 1103515245u + 12345u; return (z >> 8 & 0xffff) / 65536.0f; }
static double conf_at; static int conf_want;
static void confetti(int n, int wait) { conf_want = n; conf_at = now + wait; }
static void confetti_draw(void) {
  static const Col c[6] = {0x3ccf6eff, 0xffc83dff, 0x4e7cf6ff, 0xff5fa8ff, 0xff8a2bff, 0xffffffff};
  if (conf_want && now >= conf_at) {
    nconf = conf_want > 240 ? 240 : conf_want; conf_want = 0; conf_t = 0;
    for (int i = 0; i < nconf; i++) { conf[i].x = frand() * gW; conf[i].y = -20 - frand() * GH * .5f; conf[i].vx = (frand() - .5f) * 2; conf[i].vy = 1.2f + frand() * 2.6f; conf[i].r = frand() * 6; conf[i].s = 4 + frand() * 5; conf[i].c = c[(int)(frand() * 6)]; }
  }
  if (!nconf) return;
  if (++conf_t > 240) { nconf = 0; return; }
  for (int i = 0; i < nconf; i++) {
    typeof(conf[0]) *p = &conf[i];
    p->x += p->vx; p->y += p->vy; p->vy += .03f; p->r += .1f;
    if (p->y < -10 || p->y > GH + 10) continue;
    float a = cosf(p->r) * p->s / 2, b = sinf(p->r) * p->s / 2;
    tri(p->x - a + b / 2, p->y - b - a / 2, p->x + a + b / 2, p->y + b - a / 2, p->x + a - b / 2, p->y + b + a / 2, p->c);
    tri(p->x - a + b / 2, p->y - b - a / 2, p->x + a - b / 2, p->y + b + a / 2, p->x - a - b / 2, p->y - b + a / 2, p->c);
  }
}

// ---------- a game ----------
enum { HOME, SKINS_, SETTINGS, HOWTO, BESTS, DAILY, VERSUS, ONLINE, LOBBY, GAME };
enum { G_SOLO, G_DAILY, G_VERSUS, G_ONLINE };
static int scr;
typedef struct { char name[20]; int skin, score, len; bool me, bot; } Row;
static struct {
  int kind, mode, nh, best;
  struct { int s, pad; } h[4];                                    // the people here: their snake and their controller (-1: any)
  bool paused, over, started, running, local, leaving, newbest, isday;
  double acc, count, end_at, snap_at;                             // count: when the 3, 2, 1 began
  int said;                                                       // how far it has counted
  Day day;
  int before, got, opened;                                        // stars before this game, and from it; which snakes were open
  Row row[SK_MAX]; int nrow;
  char note[40];
  float shake, bump;
  int score_was, starred;
} G;
static struct { float x, y, vx, vy, life, r; Col c; } bits[180];
static struct { float x, y, life; char s[4]; Col c; } rise[12];
static float cell_;                                               // how big a cell is on the screen
static Day cal;

static void burst(int c, Col col, int n, float power) {
  float x = (c % game.s.w + .5f) * cell_, y = (c / game.s.w + .5f) * cell_;
  for (int i = 0; i < 180 && n; i++) if (bits[i].life <= 0) { float a = frand() * 6.2832f, v = (1 + frand() * 3) * power * cell_ * .06f; bits[i].x = x; bits[i].y = y; bits[i].vx = cosf(a) * v; bits[i].vy = sinf(a) * v; bits[i].life = 1; bits[i].r = cell_ * (.06f + frand() * .08f); bits[i].c = col; n--; }
}
static void rise_text(int c, const char *s, Col col) { for (int i = 0; i < 12; i++) if (rise[i].life <= 0) { rise[i].x = (c % game.s.w + .5f) * cell_; rise[i].y = (c / game.s.w + .2f) * cell_; rise[i].life = 1; strcpy(rise[i].s, s); rise[i].c = col; return; } }
static int human_of(int s) { for (int i = 0; i < G.nh; i++) if (G.h[i].s == s) return i; return -1; }
static void events(void) {
  const SnakeSim *S = &game.s;
  for (int k = 0; k < S->nev; k++) {
    int i = S->ev[k].s, c = S->ev[k].c, h = i < 0 ? -1 : human_of(i);
    bool mine = h >= 0 || S->ns == 1;
    switch (S->ev[k].t) {
      case SE_EAT: burst(c, 0xff6a3dff, 10, 1); if (mine) { rise_text(c, "+1", 0xffffffff); pack_sfx("eat", 190); } break;
      case SE_GOLD: burst(c, 0xffd447ff, 18, 1.3f); if (mine) { rise_text(c, "+5", C_GOLD); pack_sfx("gold", 190); } break;
      case SE_PORTAL: burst(c, 0x29d3ffff, 16, 1.2f); if (mine) { rise_text(c, "+1", 0xffffffff); pack_sfx("portal", 190); } break;
      case SE_POISON: burst(c, 0x8e44ffff, 16, 1); rise_text(c, "-1", 0xc99bffff); pack_sfx("poison", 190); break;
      case SE_FLIP: if (mine) pack_sfx("flip", 190); break;
      case SE_DIE:
        game.v[i].dead_at = now;
        burst(S->s[i].body[0], SKINS[S->s[i].skin % SKIN_N].a, 26, 1.6f);
        if (mine) { pack_sfx("die", 200); G.shake = 10; if (h >= 0 && G.h[h].pad >= 0) rumble(G.h[h].pad, 18); else if (h >= 0) for (int p = 0; p < 4; p++) if (pads[p].on) rumble(p, 18); } else pack_sfx("poison", 150);
    }
  }
}
static void begin(int kind, int humans) {
  for (int i = 0; i < SK_MAX; i++) { game.v[i].n = 0; game.v[i].dead_at = -1e9; }
  memset(bits, 0, sizeof bits); memset(rise, 0, sizeof rise);
  int mode = G.mode; Day d = G.day; bool isday = G.isday; int best = G.best;
  memset(&G, 0, sizeof G);
  G.kind = kind; G.mode = mode; G.day = d; G.isday = isday; G.best = best; G.local = true; G.nh = humans;
  for (int i = 0; i < SKIN_N; i++) G.opened |= skin_open(i) << i;
  for (int i = 0; i < humans; i++) { G.h[i].s = i; G.h[i].pad = -1; }
  if (kind >= G_VERSUS) { G.count = now; pack_sfx("beep", 190); }
  scr = GAME;
}
static u32 seed(void) { u32 r; rand_bytes(&r, 4); return r; }
static void start_solo(int mode) {
  SkPlayer p = {my_name(), my_skin(), false, 1, NULL};
  SkSetup o = {SIZES[K.size].w, SIZES[K.size].h, mode == M_CUSTOM ? K.custom : MODES[mode].rules, FRUITS[K.fruit], SPEEDS[K.speed].ms, seed(), 0, SM_SOLO, 0};
  sk_make(&game.s, &o, &p, 1);
  G.mode = mode; G.best = K.best[mode][K.size][K.speed][K.fruit];
  begin(G_SOLO, 1);
}
static void start_daily(Day d) {
  const SkDaily *c = &sk_daily[sk_daily_index(d.y, d.m, d.d)];
  SkPlayer p = {my_name(), my_skin(), false, 1, NULL};
  SkSetup o = {SIZES[c->size].w, SIZES[c->size].h, c->rules, FRUITS[c->fruit], SPEEDS[c->speed].ms, sk_day_seed(d.y, d.m, d.d), c->time, SM_SOLO, c->gold_rate};
  sk_make(&game.s, &o, &p, 1);
  G.day = d; G.isday = d.y == T.y && d.m == T.m && d.d == T.d;
  begin(G_DAILY, 1);
}
static int controllers(int *out) { int n = 0; for (int i = 0; i < 4; i++) if (pads[i].on) { if (out) out[n] = i; n++; } return n; }
static void start_versus(void) {
  SkPlayer p[SK_MAX];
  char nm[4][12];
  int n = 0, pad[4] = {0, 1, 2, 3}, who = K.vs.who;
  u32 used = 0;
  controllers(pad);
#define SKIN(want) ({ int k_ = (want); while (used >> k_ & 1) k_ = (k_ + 1) % SKIN_N; used |= 1u << k_; k_; })
  for (int i = 0; i < who; i++) { sprintf(nm[i], "Player %d", (who > 1 ? pad[i] : i) + 1); p[n++] = (SkPlayer){who > 1 ? nm[i] : my_name(), i ? SKIN((my_skin() + 2 * i) % 8) : SKIN(my_skin()), false, 1, NULL}; }
  for (int i = 0; i < K.vs.bots && n < SK_MAX; i++) p[n++] = (SkPlayer){BOTS[i], SKIN(i + 1), true, K.vs.skill, NULL};
  int z = n > 3 ? 2 : 1;
  SkSetup o = {SIZES[z].w, SIZES[z].h, MODES[K.vs.mode].rules, n > 3 ? 5 : 3, SPEEDS[1].ms, seed(), K.vs.score ? 120 : 180, K.vs.score ? SM_SCORE : SM_SURVIVAL, 0};
  sk_make(&game.s, &o, p, n);
  begin(G_VERSUS, who);
  if (who > 1) for (int i = 0; i < who; i++) G.h[i].pad = pad[i];
}
static void standings(void) {
  int r[SK_MAX];
  G.nrow = sk_rank(&game.s, r);
  for (int i = 0; i < G.nrow; i++) { const Snake *s = &game.s.s[r[i]]; Row *w = &G.row[i]; strcpy(w->name, s->name); w->skin = s->skin; w->score = s->score; w->len = s->len; w->me = human_of(r[i]) >= 0; w->bot = s->bot; }
}
static void cheer(void) { if (G.nrow > 1 && ((G.nh == 1 && G.row[0].me) || (G.nh > 1 && !G.row[0].bot))) { confetti(240, 500); pack_sfx("win", 190); } }
static void net_end(void);
static void finish(void) {
  const Snake *me = &game.s.s[G.h[0].s];
  G.over = true; G.running = false; G.paused = G.leaving = false;
  G.end_at = now + (G.kind == G_ONLINE ? 400 : 750);
  if (G.kind == G_SOLO) {
    u16 *b = &K.best[G.mode][K.size][K.speed][K.fruit];
    int score = me->score > 65535 ? 65535 : me->score;
    G.newbest = score > G.best;
    if (G.newbest) { *b = score; keep(); if (G.best) confetti(160, 500); }
  } else if (G.kind == G_DAILY) {
    const SkDaily *c = &sk_daily[sk_daily_index(G.day.y, G.day.m, G.day.d)];
    DayRec *r = day_rec(G.day.y, G.day.m, G.day.d);
    if (!r && K.days < K_DAYS) { r = &K.d[K.days++]; memset(r, 0, sizeof *r); r->day = day_no(G.day.y, G.day.m, G.day.d); }
    if (r) {
      G.before = r->stars;
      if (r->tries < 255) r->tries++;
      if (me->score > r->best) r->best = me->score;
      r->stars = 0;
      for (int i = 0; i < 3; i++) { r->stars += r->best >= c->goal[i]; G.got += me->score >= c->goal[i]; }
      keep();
    }
    if (G.got == 3) confetti(220, 1000);
  } else { standings(); if (G.kind == G_ONLINE) net_end(); cheer(); }
}
static void leave_game(void);
static void again(void) { if (G.kind == G_SOLO) start_solo(G.mode); else if (G.kind == G_DAILY) start_daily(G.day); else if (G.kind == G_VERSUS) start_versus(); }
static void net_turn(int d), net_state_out(void);
#ifdef TRACE
static void trace_board(void);
#endif
static void steer(int pad, int d) {
  if (G.over || G.paused) return;
  if (G.kind == G_ONLINE && !G.local) { if (G.started) net_turn(d); return; }
  for (int i = 0; i < G.nh; i++) if (G.h[i].pad < 0 || G.h[i].pad == pad) {
    if (!G.started) { if (G.kind >= G_VERSUS) return; G.started = G.running = true; G.acc = 0; }
    sk_turn(&game.s, G.h[i].s, d);
    return;
  }
}
static void controls(void) {
  static int stick_was[4];
  for (int i = 0; i < 4; i++) {
    const Pad *p = &pads[i];
    static const u32 b[4] = {B_UP, B_RIGHT, B_DOWN, B_LEFT};
    for (int d = 0; d < 4; d++) if (p->down & b[d]) steer(i, d);
    // a stick counts once each time it's pushed a new way
    float ax = fabsf(p->sx), ay = fabsf(p->sy);
    int d = ax < .45f && ay < .45f ? -1 : ax > ay * 1.15f ? p->sx > 0 ? 1 : 3 : ay > ax * 1.15f ? p->sy > 0 ? 2 : 0 : stick_was[i];
    if (d != stick_was[i] && d >= 0) steer(i, d);
    stick_was[i] = d;
  }
}
static void run(double dt) {
  if (G.count && !G.over) {                                       // 3, 2, 1, GO!
    int n = (int)((now - G.count) / 800);
    if (n > G.said && n <= 3) { G.said = n; pack_sfx(n == 3 ? "go" : "beep", 190); if (n == 3) { G.started = true; G.running = G.local; G.acc = 0; } }
  }
  if (!G.local || !G.running || G.paused || G.over) return;
  for (int i = 0; G.kind == G_VERSUS && G.nh > 1 && i < G.nh; i++) if (!pads[G.h[i].pad].on) { G.paused = true; return; }      // a remote switched itself off
  G.acc += dt;
  for (int k = 0; G.acc >= game.s.ms && k < 4 && !G.over; k++) {
    G.acc -= game.s.ms;
#ifdef TRACE
    for (int i = 0; i < G.nh; i++) { Snake *s = &game.s.s[G.h[i].s]; s->bot = pads[G.h[i].pad < 0 ? 0 : G.h[i].pad].held & B_1; s->skill = 2; }      // for tests: holding 1 plays by itself
#endif
    sk_step(&game.s);
    lumps(&game); events();
    if (G.kind == G_ONLINE) net_state_out();
#ifdef TRACE
    if (G.kind == G_ONLINE) trace_board();
#endif
    if (game.s.over) finish();
  }
}

// ---------- what's on the screen in a game ----------
static float hud_cell(float x, float w, int ic, const char *l, const char *v, Col tint, Col box_) {
  soft(x, 19, w, 42, 14, WELL); soft(x, 15, w, 42, 14, PANEL); soft(x + 5, 20, 32, 32, 10, box_ ? box_ : PANEL3);
  if (ic >= 0) emoji(ic, x + 21, 36, 23, 1); else circle(x + 21, 36, 9, SKINS[-ic - 1].a);
  text_fit(FY, 12, x + 43, 24, w - 48, AL, C_MUTE, l); text_fit(FX, 23, x + 43, 43, w - 48, AL, tint, v);
  return x + w + 7;
}
static void fmt_time(char *b, double ms) { int s = ms > 0 ? (int)ceil(ms / 1000) : 0; sprintf(b, "%d:%02d", s / 60, s % 60); }
static void hud(void) {
  const SnakeSim *S = &game.s;
  struct { int ic; char l[24], v[12]; Col tint, box_; } c[6];
  int n = 0;
  const Snake *me = &S->s[G.h[0].s];
#define CELL(i_, t_, b_, l_, ...) do { c[n].ic = i_; c[n].tint = t_; c[n].box_ = b_; snprintf(c[n].l, 24, "%s", l_); snprintf(c[n].v, 12, __VA_ARGS__); n++; } while (0)
  char tm[12];
  fmt_time(tm, S->limit - S->t);
  Col low = S->limit - S->t < 10000 && gFrame % 48 < 24 ? C_RED : C_INK;
  if (G.kind <= G_DAILY) {
    CELL(E_APPLE, LIME, LIME, "SCORE", "%d", me->score);
    if (G.kind == G_DAILY) {
      const SkDaily *d = &sk_daily[sk_daily_index(G.day.y, G.day.m, G.day.d)];
      int k = 0;
      while (k < 3 && me->score >= d->goal[k]) k++;
      if (k < 3) CELL(E_STAR, C_GOLD, C_GOLD, k == 2 ? "FOR 3 STARS" : k ? "FOR 2 STARS" : "FOR 1 STAR", "%d", d->goal[k]); else CELL(E_STAR, C_GOLD, C_GOLD, "ALL STARS", "Got it!");
    } else CELL(E_CUP, C_INK, 0, "BEST", "%d", G.best > me->score ? G.best : me->score);
    if (S->limit) CELL(E_TIME, low, 0, "TIME", "%s", tm); else CELL(E_SNAKE, C_INK, 0, "LENGTH", "%d", me->len);
  } else {
    if (G.nh == 1) CELL(E_APPLE, LIME, LIME, "YOUR SCORE", "%d", me->score);
    else if (G.nh == 2) for (int i = 0; i < 2; i++) { const Snake *s = &S->s[G.h[i].s]; char b[24]; sprintf(b, "PLAYER %d", G.h[i].pad + 1); CELL(-(s->skin % SKIN_N) - 1, LIME, 0, b, "%d", s->score); }
    if (S->limit) CELL(E_TIME, low, 0, "TIME LEFT", "%s", tm);
    if (S->match == SM_SURVIVAL) { int a = 0, all = 0; for (int i = 0; i < S->ns; i++) { a += S->s[i].alive && !S->s[i].left; all += !S->s[i].left; } CELL(E_SNAKE, C_INK, 0, "ALIVE", "%d/%d", a, all); }
  }
  float w = gW > 700 ? 124 : 112, x = gW / 2 - (n * (w + 7) - 7) / 2;
  if (x < 112) x = 112;
  if (S->ns > 1 && gW < 700) w = 104, x = 108;
  for (int i = 0; i < n; i++) {
    bool first = !i && G.bump > .01f;
    if (first) gfx_push(0, 0, 1, 1);
    x = hud_cell(x, w, c[i].ic, c[i].l, c[i].v, first ? lerpc(c[i].tint, 0xffffffff, G.bump) : c[i].tint, c[i].box_);
    if (first) gfx_pop();
  }
  if (S->ns > 1) {                                                // who's ahead
    int r[SK_MAX], k = sk_rank(S, r);
    float rw = gW > 700 ? 158 : 106, rx = gW - rw - 16, y = gW > 700 ? 16 : 68;
    for (int i = 0; i < k; i++, y += 33) {
      const Snake *s = &S->s[r[i]];
      int h = human_of(r[i]);
      gfx_push(0, 0, 1, s->alive ? 1 : .45f);
      if (h >= 0) soft(rx - 2, y - 2, rw + 4, 31, 12, LIME);
      soft(rx, y, rw, 27, 10, PANEL);
      circle(rx + 14, y + 13.5f, 7, SKINS[s->skin % SKIN_N].a);
      char b[28];
      if (h >= 0 && G.nh > 1) snprintf(b, sizeof b, gW > 700 ? "Player %d" : "P%d", G.h[h].pad + 1); else snprintf(b, sizeof b, "%s", s->name);
      float nw = rw - 62, tw = text_w(FX, 16, b);
      text_fit(FX, 16, rx + 27, y + 13.5f, nw, AL, C_INK, b);
      if (!s->alive) rect(rx + 27, y + 13, tw > nw ? nw : tw, 1.5f, C_INK);
      textf(FX, 16, rx + rw - 9, y + 13.5f, AR, C_GOLD, "%d", S->match == SM_SCORE ? s->score : s->len);
      gfx_pop();
    }
  }
}
static void unlocked(float x, float y, float w) {                 // a snake this game opened up
  for (int i = 0; i < SKIN_N; i++) if (skin_open(i) && !(G.opened >> i & 1)) {
    soft(x, y + 4, w, 46, 14, 0x6b3cc4ff); soft(x, y, w, 46, 14, 0xa46bffff);
    wavy(i, x + 10, y + 7, 64, 32, 1);
    text(FY, 12, x + 86, y + 14, AL, 0xffffffcc, "NEW SNAKE UNLOCKED");
    textf(FX, 18, x + 86, y + 31, AL, 0xffffffff, "%s · pick it in Snakes", SKINS[i].n);
    return;
  }
}
static void stat(float x, float y, float w, const char *l, int ic, const char *v) {
  soft(x, y, w, 48, 13, PANEL2); text(FY, 12, x + w / 2, y + 12, AC, C_MUTE, l);
  float tw = text_w(FX, 24, v);
  if (ic >= 0) emoji(ic, x + w / 2 - tw / 2 - 4, y + 32, 20, 1);
  text(FX, 24, x + w / 2 + (ic >= 0 ? 10 : 0), y + 32, AC, C_INK, v);
}
static void end_box(void) {
  const SnakeSim *S = &game.s;
  const Snake *me = &S->s[G.h[0].s];
  rect(0, 0, gW, GH, 0x060e0999);
  char b[80];
  bool fresh = false;
  for (int i = 0; i < SKIN_N; i++) fresh |= skin_open(i) && !(G.opened >> i & 1);
  float w = 440, x = gW / 2 - w / 2, h, y;
  if (G.kind <= G_DAILY) {
    bool day = G.kind == G_DAILY;
    const SkDaily *d = day ? &sk_daily[sk_daily_index(G.day.y, G.day.m, G.day.d)] : NULL;
    const DayRec *r = day ? day_rec(G.day.y, G.day.m, G.day.d) : NULL;
    bool gain = day ? r && r->stars > G.before : G.newbest;
    h = (day ? 346 : 322) + (gain ? 34 : 0) + (fresh ? 54 : 0); y = 240 - h / 2;
    if (y < 8) y = 8;
    box(x, y, w, h);
    text(FX, 38, gW / 2, y + 34, AC, C_INK, day ? G.got == 3 ? "Perfect!" : G.got ? "Challenge complete!" : S->time_up ? "Time's up!" : "So close!" : S->won ? "You filled the board!" : S->time_up ? "Time's up!" : me->kill == SD_POISON ? "Poisoned!" : me->kill == SD_SELF ? "You bit your tail!" : "Game over");
    if (day) { if (G.isday) snprintf(b, sizeof b, "%s · today's challenge", d->name); else snprintf(b, sizeof b, "%s · %s %d", d->name, MONTHS[G.day.m], G.day.d); }
    else snprintf(b, sizeof b, "%s · %s · %s board", MODES[G.mode].n, SPEEDS[K.speed].n, SIZES[K.size].n);
    emoji(day ? DAILY_ICON[d - sk_daily] : MODES[G.mode].icon, gW / 2 - text_w(FY, 15, b) / 2 - 12, y + 64, 18, 1); text(FY, 15, gW / 2, y + 64, AC, C_MUTE, b);
    float yy = y + 82;
    if (day) {
      for (int i = 0; i < 3; i++) {
        float a = (float)(now - G.end_at - 300 - i * 250) / 300, k = a < 0 ? 0 : a > 1 ? 1 : a;
        if (i < G.got && a > 0 && G.starred == i) { char s[8]; sprintf(s, "star%d", i); pack_sfx(s, 190); G.starred++; }
        star(gW / 2 + (i - 1) * 60, yy + 22, 48, 0xffffff2e);
        if (i < G.got && k > 0) star(gW / 2 + (i - 1) * 60, yy + 22, 48 * (2.2f - 1.2f * k), alpha(C_GOLD, k));
      }
      yy += 50;
    }
    text(FY, 13, gW / 2, yy + 6, AC, C_MUTE, "SCORE");
    sprintf(b, "%d", me->score); shady(day ? 54 : 78, gW / 2, yy + (day ? 38 : 50), AC, LIME, LIME_D, 5, b);
    yy += day ? 68 : 92;
    if (gain) { const char *s = day ? r->stars == 3 ? "ALL THREE STARS!" : r->stars - G.before > 1 ? "NEW STARS!" : "NEW STAR!" : "NEW BEST!"; float tw = text_w(FX, 19, s) + 30; soft(gW / 2 - tw / 2, yy + 3, tw, 26, 9, GOLD_D); soft(gW / 2 - tw / 2, yy, tw, 26, 9, C_GOLD); text(FX, 19, gW / 2, yy + 13, AC, ON_GOLD, s); yy += 34; }
    char v[2][12];
    sprintf(v[0], "%d", day ? r ? r->best : me->score : G.best > me->score ? G.best : me->score); sprintf(v[1], "%d", day ? streak() : me->len);
    stat(x + 24, yy, w / 2 - 29, day ? "DAY BEST" : "BEST", -1, v[0]); stat(x + w / 2 + 5, yy, w / 2 - 29, day ? "STREAK" : "LENGTH", day ? E_FIRE : -1, v[1]);
    yy += 56;
    if (day) {
      for (int i = 0; i < 3; i++) { bool on = me->score >= d->goal[i]; float gw = 92, gx = gW / 2 + (i - 1) * 100 - gw / 2; soft(gx, yy, gw, 24, 9, on ? C_GOLD : PANEL2); float k = gw / 2 - (i * 13 + 34) / 2.0f; for (int j = 0; j <= i; j++) star(gx + k + 7 + j * 13, yy + 12, 13, on ? ON_GOLD : C_MUTE); textf(FY, 14, gx + k + 18 + i * 13, yy + 12, AL, on ? ON_GOLD : C_INK, "%d", d->goal[i]); }
      yy += 32;
    }
    if (fresh) { unlocked(x + 24, yy, w - 48); yy += 54; }
    ui_first();
    if (cbtn(x + 24, yy + 4, w * .55f - 28, 44, day ? "TRY AGAIN" : "PLAY AGAIN", day ? ST_GOLD : ST_LIME, -1, true) || any.down & B_PLUS) { again(); return; }
    if (cbtn(x + w * .55f + 4, yy + 4, w * .45f - 28, 44, day ? "CALENDAR" : "MENU", ST_GRAY, -1, true) || any.down & B_HOME) leave_game();
    return;
  }
  h = 168 + G.nrow * 40; y = 240 - h / 2;
  w = 480; x = gW / 2 - w / 2;
  box(x, y, w, h);
  const Row *win = &G.row[0];
  if (G.note[0] || !G.nrow) strcpy(b, "Game over"); else if (G.nh == 1 && win->me && G.nrow > 1) strcpy(b, "You win!"); else snprintf(b, sizeof b, "%s wins%s", win->name, G.nh > 1 ? "!" : "");
  text_fit(FX, 38, gW / 2, y + 34, w - 40, AC, C_INK, b);
  text(FY, 15, gW / 2, y + 64, AC, C_MUTE, G.note[0] ? G.note : S->match == SM_SCORE ? "Score attack: most fruit wins" : "Last snake standing");
  for (int i = 0; i < G.nrow; i++) {
    const Row *r = &G.row[i];
    float yy = y + 82 + i * 40;
    if (r->me) soft(x + 20, yy - 2, w - 40, 38, 12, LIME);
    soft(x + 22, yy, w - 44, 34, 10, PANEL2);
    if (!i) emoji(E_CUP, x + 42, yy + 17, 22, 1); else textf(FX, 19, x + 42, yy + 17, AC, C_MUTE, "%d", i + 1);
    circle(x + 68, yy + 17, 8, SKINS[r->skin % SKIN_N].a);
    snprintf(b, sizeof b, "%s%s", r->name, r->me && G.nh == 1 ? " (you)" : "");
    float tw = text_w(FX, 19, b);
    text_fit(FX, 19, x + 86, yy + 17, 190, AL, C_INK, b);
    if (r->bot) text(FY, 13, x + 92 + (tw > 190 ? 190 : tw), yy + 18, AL, C_MUTE, "bot");
    textf(FY, 13, x + w - 92, yy + 18, AR, C_MUTE, "length %d", r->len); textf(FX, 22, x + w - 36, yy + 17, AR, C_GOLD, "%d", r->score);
  }
  float yy = y + 90 + G.nrow * 40;
  ui_first();
  if (G.kind == G_ONLINE) { if (cbtn(x + 22, yy, w - 44, 46, "BACK TO THE LOBBY", ST_BLUE, -1, true) || any.down & (B_B | B_HOME | B_PLUS)) leave_game(); return; }
  if (cbtn(x + 22, yy, w * .58f - 26, 46, "PLAY AGAIN", ST_RED, -1, true) || any.down & B_PLUS) { again(); return; }
  if (cbtn(x + w * .58f + 4, yy, w * .42f - 26, 46, "MENU", ST_GRAY, -1, true) || any.down & B_HOME) leave_game();
}
static void game_frame(double dt) {
  const SnakeSim *S = &game.s;
#ifdef TRACE
  if (any.down & B_MINUS) for (int i = 0; i < S->ns; i++) { game.s.s[i].grow += 50; game.s.s[i].skin = 8 + (S->tick + i) % 6; }      // for tests: patterned, and very long
#endif
  bool overlay = G.paused || G.leaving || (G.over && now > G.end_at);
  input_sideways(true); input_sticks(!overlay); ui_nav(overlay);
  static bool was;
  if (overlay != was) { ui_refocus(); was = overlay; }
  if (!overlay) for (int i = 0; i < 4; i++) if (pads[i].y > 62) pads[i].ptr = false;      // no hands over the board, only up at the buttons
  if (!overlay && !G.over) {
    if (any.down & (B_PLUS | B_HOME)) {
      if (G.kind == G_ONLINE) G.leaving = true;                   // the others keep playing meanwhile
      else if (G.started) G.paused = true;
      else if (any.down & B_HOME) { leave_game(); return; }
    }
    else controls();
  } else if (G.paused && any.down & B_PLUS) { G.paused = false; any.down &= ~B_PLUS; }
  run(dt);
  // the board, as big as fits under the numbers
  bool multi = S->ns > 1;
  float top = 72, side = multi && gW < 700 ? 126 : 20, aw = gW - side - 20, ah = GH - top - 20;
  float cs = aw / (S->w + .8f) < ah / (S->h + .8f) ? aw / (S->w + .8f) : ah / (S->h + .8f);
  if (multi && gW > 700 && S->w * cs + 360 > gW) { aw = gW - 196; if (aw / (S->w + .8f) < cs) cs = aw / (S->w + .8f); }
  float right = multi && (gW < 700 || S->w * cs + 370 > gW) ? (gW < 700 ? 110 : 172) : 0, ox = (gW - right - S->w * cs) / 2, oy = top + (ah - S->h * cs) / 2, fr = cs * .4f;
  cell_ = cs;
  double a = G.kind == G_ONLINE && !G.local ? G.snap_at ? (now - G.snap_at) / S->ms : 1 : G.started ? G.acc / S->ms : 0;
  a = G.over ? 1 : a < 0 ? 0 : a > 1 ? 1 : a;
  if (G.shake > 0) { if (!save.still) { ox += (frand() - .5f) * G.shake; oy += (frand() - .5f) * G.shake; } G.shake -= .65f; }
  for (int i = 4; i > 0; i--) soft(ox - fr - i * 2, oy - fr - i * 2 + 7, S->w * cs + fr * 2 + i * 4, S->h * cs + fr * 2 + i * 4, fr + i * 2, 0x00000016);
  soft(ox - fr, oy - fr, S->w * cs + fr * 2, S->h * cs + fr * 2, fr * 1.2f, 0x4f7f2cff);
  gfx_push(ox, oy, 1, 1);
  board_draw(&game, a, cs, true, G.nh == 1 ? G.h[0].s : -1);
  for (int i = 0; i < 180; i++) if (bits[i].life > 0) {
    typeof(bits[0]) *p = &bits[i];
    p->x += p->vx; p->y += p->vy; p->vx *= .94f; p->vy *= .94f; p->life -= .0367f;
    if (p->life > 0) circle(p->x, p->y, p->r, alpha(p->c, p->life));
  }
  float px = cs * .8f < 16 ? 16 : cs * .8f;
  for (int i = 0; i < 12; i++) if (rise[i].life > 0) {
    typeof(rise[0]) *f = &rise[i];
    f->y -= cs * .027f; f->life -= .0217f;
    float k = f->life * 2 > 1 ? 1 : f->life * 2;
    if (k <= 0) continue;
    for (int j = 0; j < 8; j++) text(FX, px, f->x + cosf(j * .785f) * 2, f->y + sinf(j * .785f) * 2, AC, alpha(0x14280f8c, k * .5f), f->s);
    text(FX, px, f->x, f->y, AC, alpha(f->c, k), f->s);
  }
  if (S->rules & R_FOG) { int who[4]; for (int i = 0; i < G.nh; i++) who[i] = G.h[i].s; fog(S, who, G.nh, a, cs); }
  gfx_pop();
  const int sc = S->s[G.h[0].s].score;
  if (sc > G.score_was) G.bump = 1;
  G.score_was = sc; G.bump *= .88f;
  hud();
  if (!overlay) {
    if (ibtn(16, 16, 38, I_BACK, !G.over)) { if (G.kind == G_ONLINE) G.leaving = true; else { leave_game(); return; } }
    if (G.kind != G_ONLINE && ibtn(60, 16, 38, I_PAUSE, G.started && !G.over)) G.paused = true;
  }
  if (!G.started && G.kind <= G_DAILY) {
    bool mir = S->rules & R_MIRROR;
    const char *s = mir ? "Press a direction to start · controls are flipped!" : "Press a direction to start";
    float w = text_w(FX, 23, s) + 36, k = .72f + .28f * sinf(gFrame * .065f);
    soft(gW / 2 - w / 2, 404, w, 40, 15, alpha(0x0a160ee0, k)); text(FX, 23, gW / 2, 424, AC, alpha(0xffffffff, k), s);
  }
  if (G.count && now - G.count < 3300) {
    int n = (int)((now - G.count) / 800);
    float u = (float)(now - G.count - n * 800) / 1000, k = u < .15f ? u / .15f : u > .7f ? 1 - (u - .7f) / .3f : 1, z = u < .15f ? 1.7f - .7f * u / .15f : 1 - (u > .7f ? (u - .7f) * .5f : 0);
    static const char *const c[4] = {"3", "2", "1", "GO!"};
    if (n < 4) shady(150 * z, gW / 2, 250, AC, alpha(C_GOLD, k), alpha(GOLD_D, k), 8, c[n]);
  }
  if (G.paused || (G.leaving && !G.over)) {
    rect(0, 0, gW, GH, 0x060e0999);
    box(gW / 2 - 170, 140, 340, 200);
    int off = 0;
    for (int i = 0; G.nh > 1 && i < G.nh; i++) if (!pads[G.h[i].pad].on) off = G.h[i].pad + 1;
    text(FX, 38, gW / 2, 178, AC, C_INK, G.leaving ? "Leave the match?" : "Paused");
    if (off) { char b[48]; sprintf(b, "Turn Wii Remote %d back on to play.", off); text(FY, 14, gW / 2, 208, AC, C_GOLD, b); }
    ui_first();
    if (cbtn(gW / 2 - 145, 222, 290, 46, G.leaving ? "KEEP PLAYING" : "RESUME", ST_LIME, -1, true) || any.down & B_B) G.paused = G.leaving = false;
    if (cbtn(gW / 2 - 145, 280, 290, 42, "LEAVE", ST_GRAY, -1, true)) { G.paused = false; leave_game(); return; }
  }
  if (G.over && now > G.end_at) end_box();
}

// ---------- online: the website's rooms and messages ----------
#define ROOM_MAX 6
typedef struct { int mode, bots, speed, size; bool score; } Cfg;
typedef struct { char id[16], name[20]; double t; bool game; int k; Cfg c; } Member;
enum { TRY_NONE, TRY_QUICK, TRY_MAKE, TRY_JOIN };
static struct {
  Chan *ch;
  char id[12], room[16], gid[40], host_id[16];
  bool open, tracked, in, game;                                   // open: a public room. in: the room has let us in
  int trying, k;                                                  // which public room is being tried
  double since, auto_at, said_at, joined;
  Member m[16]; int n;
  Cfg cfg;
} N;
static char online_msg[80];
static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static double num(json_t *o, const char *k, double none) { json_t *j = json_object_get(o, k); return json_is_number(j) ? json_number_value(j) : none; }
static int within(double v, int a, int b) { return v < a ? a : v > b ? b : (int)v; }
static bool i_host(void) { return N.n && !strcmp(N.m[0].id, N.id); }
static int member(const char *id) { for (int i = 0; i < N.n; i++) if (!strcmp(N.m[i].id, id)) return i; return -1; }
static void say(const char *ev, json_t *p) {
  if (!N.ch || chan_state(N.ch) != CH_JOINED) { json_decref(p); return; }
  json_object_set_new(p, "f", json_string(N.id));
  chan_send(N.ch, json_pack("{s:s,s:s,s:o}", "t", "b", "e", ev, "p", p));
}
static json_t *cfg_out(const Cfg *c) { return json_pack("{s:s,s:s,s:i,s:i,s:i}", "mode", MODES[c->mode].id, "match", c->score ? "score" : "survival", "bots", c->bots, "speed", c->speed, "size", c->size); }
static Cfg cfg_in(json_t *o) {
  Cfg c = {0};
  for (int i = 0; i < 8; i++) if (!strcmp(str(o, "mode"), MODES[ONLINE_MODES[i]].id)) c.mode = ONLINE_MODES[i];
  if (!strcmp(str(o, "mode"), "speed")) c.mode = 6;
  c.score = !strcmp(str(o, "match"), "score"); c.bots = within(num(o, "bots", 0), 0, 5); c.speed = within(num(o, "speed", 1), 0, 2); c.size = within(num(o, "size", 1), 1, 3);
  return c;
}
static void track(void) {
  if (!N.ch || chan_state(N.ch) != CH_JOINED) return;
  chan_send(N.ch, json_pack("{s:s,s:{s:s,s:s,s:f,s:s,s:i,s:o}}", "t", "track", "p", "id", N.id, "n", my_name(), "t", N.joined, "s", N.game ? "game" : "lobby", "k", my_skin(), "cfg", cfg_out(&N.cfg)));
}
static void drop(void) { if (N.ch) chan_close(N.ch); N.ch = NULL; N.n = 0; N.gid[0] = N.host_id[0] = 0; N.tracked = N.in = N.game = false; N.auto_at = 0; }
static void enter(const char *room) {
  char t[40];
  drop();
  snprintf(N.room, sizeof N.room, "%s", room);
  rand_id(N.id, 8);
  N.cfg = (Cfg){0, 0, 1, 1, false}; N.since = now;
  sprintf(t, "snakerush-%s", N.room);
  N.ch = chan_open(t, N.id);
}
static void try_(int how, const char *code) {
  char r[16];
  N.trying = how; N.k = 1; N.open = how == TRY_QUICK;
  online_msg[0] = 0;
  if (how == TRY_QUICK) strcpy(r, "pub1");
  else if (how == TRY_JOIN) snprintf(r, sizeof r, "r-%s", code);
  else { u8 b[4]; rand_bytes(b, 4); strcpy(r, "r-"); for (int i = 0; i < 4; i++) { r[2 + i] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"[b[i] % 31]; r[3 + i] = 0; } }
  enter(r);
}
static void give_up(const char *why) { drop(); N.trying = TRY_NONE; scr = ONLINE; snprintf(online_msg, sizeof online_msg, "%s", why); }

static void net_state_out(void) {                                 // the whole board, after every move
  const SnakeSim *S = &game.s;
  static char b[SK_CELLS * 2 + 2];
  static const char D[] = "0123456789abcdefghijklmnopqrstuvwxyz";
  json_t *l = json_array();
  for (int i = 0; i < S->ns; i++) {
    const Snake *s = &S->s[i];
    int n = 0;
    for (int k = 0; k < s->len && k < SK_CELLS; k++) { b[n++] = D[s->body[k] / 36]; b[n++] = D[s->body[k] % 36]; }
    b[n] = 0;
    json_array_append_new(l, json_pack("[s,i,i,i,i]", b, s->dir, s->alive ? 1 : 0, s->score, s->left ? 1 : 0));
  }
  char f[SK_FRUIT * 4 + 1];
  int n = 0;
  for (int i = 0; i < S->nf; i++) { f[n++] = S->f[i].t; f[n++] = D[S->f[i].c / 36]; f[n++] = D[S->f[i].c % 36]; f[n++] = D[S->f[i].p % 36]; }
  f[n] = 0; n = 0;
  for (int i = 0; i < S->nwall; i++) { b[n++] = D[S->wall[i] / 36]; b[n++] = D[S->wall[i] % 36]; }
  b[n] = 0;
  double left = S->limit - S->t;
  say("st", json_pack("{s:s,s:i,s:i,s:i,s:o,s:s,s:s}", "gid", N.gid, "k", S->tick, "ms", (int)floor(S->ms + .5), "tl", S->limit && left > 0 ? (int)floor(left + .5) : 0, "s", l, "fz", f, "w", b));
}
static void net_end(void) {
  int r[SK_MAX], n = sk_rank(&game.s, r);
  json_t *l = json_array();
  if (!G.local) { json_decref(l); return; }
  for (int i = 0; i < n; i++) { const Snake *s = &game.s.s[r[i]]; json_array_append_new(l, json_pack("[s,i,i,i,i,s]", s->name, s->skin, s->score, s->len, s->bot ? 1 : 0, s->uid)); }
  say("end", json_pack("{s:s,s:o}", "gid", N.gid, "res", l));
}
static void net_turn(int d) {
  if (now - N.said_at < 40) return;
  N.said_at = now;
  say("in", json_pack("{s:s,s:i}", "gid", N.gid, "d", d));
}
static void on_go(json_t *p) {
  static SkPlayer pl[SK_MAX];
  static char nm[SK_MAX][20], id[SK_MAX][16];
  json_t *l = json_object_get(p, "roster"), *r;
  size_t i;
  int n = 0, mine = -1;
  if (!json_is_array(l) || (N.n && strcmp(str(p, "f"), N.m[0].id)) || scr != LOBBY) return;
  Cfg c = cfg_in(json_object_get(p, "cfg"));
  json_array_foreach(l, i, r) if (n < SK_MAX) {
    snprintf(id[n], 16, "%s", str(r, "id")); clean(nm[n], str(r, "n"));
    pl[n] = (SkPlayer){nm[n], within(num(r, "k", 0), 0, SKIN_N - 1), num(r, "b", 0) != 0, 1, id[n]};
    if (!strcmp(id[n], N.id)) mine = n;
    n++;
  }
  if (mine < 0 || n < 2) return;                                  // not in this one: wait for the next
  N.auto_at = 0;
  snprintf(N.gid, sizeof N.gid, "%s", str(p, "gid")); snprintf(N.host_id, sizeof N.host_id, "%s", str(p, "f"));
  N.game = true; track();
  SkSetup o = {SIZES[c.size].w, SIZES[c.size].h, MODES[c.mode].rules, n > 3 ? 5 : 3, SPEEDS[c.speed].ms, (u32)num(p, "seed", 0), c.score ? 120 : 180, c.score ? SM_SCORE : SM_SURVIVAL, 0};
  sk_make(&game.s, &o, pl, n);
  begin(G_ONLINE, 1);
  G.h[0].s = mine; G.local = !strcmp(N.host_id, N.id);
}
static int players_ready(void) { int n = 0; for (int i = 0; i < N.n; i++) n += !N.m[i].game; return n; }
static bool busy(void) { for (int i = 0; i < N.n; i++) if (N.m[i].game) return true; return false; }
static const Cfg *room_cfg(void) { return N.n ? &N.m[0].c : &N.cfg; }
static int room_bots(void) { int b = room_cfg()->bots, max = ROOM_MAX - N.n; return b < max ? b : max < 0 ? 0 : max; }
static void start_room(void) {
  int ready = players_ready(), bots = room_cfg()->bots < ROOM_MAX - ready ? room_cfg()->bots : ROOM_MAX - ready;
  u32 used = 0;
  if (!i_host() || busy() || ready + bots < 2) return;
  json_t *l = json_array();
  for (int i = 0; i < N.n; i++) json_array_append_new(l, json_pack("{s:s,s:s,s:i}", "id", N.m[i].id, "n", N.m[i].name, "k", SKIN(N.m[i].k % SKIN_N)));
  for (int i = 0; i < bots; i++) json_array_append_new(l, json_pack("{s:s,s:s,s:i,s:i}", "id", "", "n", BOTS[i], "k", SKIN(i + 1), "b", 1));
  char gid[40], t[14];
  rand_id(t, 9);
  snprintf(gid, sizeof gid, "%s-%s", N.id, t);
  json_t *p = json_pack("{s:s,s:o,s:f,s:o}", "gid", gid, "cfg", cfg_out(room_cfg()), "seed", (double)seed(), "roster", l);
  say("go", json_incref(p));                                      // (adds who it's from)
  on_go(p);
  json_decref(p);
}
static void host_gone(void) { G.over = true; G.leaving = false; G.end_at = now; standings(); strcpy(G.note, "The host left the room"); }
static void members_changed(void) {
  if (scr == GAME && G.kind == G_ONLINE && !G.over) {
    if (!G.local) { if (member(N.host_id) < 0) host_gone(); }
    else for (int i = 0; i < game.s.ns; i++) { Snake *s = &game.s.s[i]; if (!s->bot && s->uid[0] && !s->left && member(s->uid) < 0) { s->left = true; s->alive = false; } }
  }
  bool ready = N.open && i_host() && players_ready() >= 2 && !busy();
  if (ready && !N.auto_at) N.auto_at = now + 15000; else if (!ready) N.auto_at = 0;
}
static void people(json_t *s) {
  const char *k;
  json_t *l, *m;
  int n = 0, was = N.n, mine = -1;
  static Member a[16];
  json_object_foreach(s, k, l) {
    m = json_array_get(l, 0);
    if (!*str(m, "id")) continue;
    Member b = {.t = num(m, "t", 0), .game = !strcmp(str(m, "s"), "game"), .k = within(num(m, "k", 0), 0, SKIN_N - 1), .c = cfg_in(json_object_get(m, "cfg"))};
    snprintf(b.id, sizeof b.id, "%s", str(m, "id")); clean(b.name, str(m, "n"));
    int at = n < 16 ? n++ : 15;                                   // by who's been here longest, then by id
    while (at && (a[at - 1].t > b.t || (a[at - 1].t == b.t && strcmp(a[at - 1].id, b.id) > 0))) { a[at] = a[at - 1]; at--; }
    a[at] = b;
  }
  for (int i = 0; i < n; i++) if (!strcmp(a[i].id, N.id)) mine = i;
  if (mine < 0) return;
  if (!N.in && mine >= ROOM_MAX) {                                // full
    if (N.trying != TRY_QUICK) give_up("That room is full.");
    else if (++N.k > 20) give_up("Every public room is full. Try again soon.");
    else { char r[16]; sprintf(r, "pub%d", N.k); enter(r); }
    return;
  }
  N.n = n > ROOM_MAX ? ROOM_MAX : n;
  memcpy(N.m, a, sizeof N.m);
  if (!N.in) { N.in = true; N.trying = TRY_NONE; if (scr == ONLINE) scr = LOBBY; } else if (N.n > was && scr == LOBBY) pack_sfx("beep", 150);
  members_changed();
}
static int b36(const char *s) { int v = 0; for (int i = 0; i < 2; i++) { char c = s[i]; v = v * 36 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : 9999); } return v; }
#ifdef TRACE
static void trace_board(void) {                    // for tests: what this Wii has on its board, in one number
  const SnakeSim *S = &game.s;
  u32 h = 2166136261u;
#define H(v_) h = (h ^ (u32)(v_)) * 16777619u
  for (int i = 0; i < S->ns; i++) { const Snake *s = &S->s[i]; H(s->len); H(s->score); H(s->alive); for (int k = 0; k < s->len; k++) H(s->body[k]); }
  for (int i = 0; i < S->nf; i++) { H(S->f[i].t); H(S->f[i].c); }
  for (int c = 0; c < S->n; c++) H(S->solid[c] == 1);
  SYS_Report("SNAKE at %d: %08x\n", S->tick, h);
}
#endif
static void on_state(json_t *p) {
  SnakeSim *S = &game.s;
  json_t *l = json_object_get(p, "s"), *r;
  size_t i;
  int k = (int)num(p, "k", 0);
  if (scr != GAME || G.kind != G_ONLINE || G.local || G.over || strcmp(str(p, "gid"), N.gid) || strcmp(str(p, "f"), N.host_id) || k <= S->tick || !json_is_array(l)) return;
  if (!G.started) { G.started = true; G.count = 0; }
  S->nev = 0;
  json_array_foreach(l, i, r) if ((int)i < S->ns) {
    Snake *s = &S->s[i];
    const char *b = json_string_value(json_array_get(r, 0));
    static u16 body[SK_LEN];
    int n = 0, score = (int)json_number_value(json_array_get(r, 3));
    bool alive = json_number_value(json_array_get(r, 2)) != 0;
    for (; b && b[0] && b[1] && n < SK_LEN; b += 2) { int c = b36(b); if (c < S->n) body[n++] = c; }
    if (!n) continue;
    if (s->alive && alive) { memcpy(s->prev, s->body, s->len * 2); s->plen = s->len; } else { memcpy(s->prev, body, n * 2); s->plen = n; }
    memcpy(s->body, body, n * 2); s->len = n;
    s->dir = within(json_number_value(json_array_get(r, 1)), 0, 3); s->left = json_number_value(json_array_get(r, 4)) != 0;
    if (alive && score > s->score && S->nev < 60) S->ev[S->nev++] = (SkEvent){score - s->score >= 5 ? SE_GOLD : SE_EAT, i, body[0]};
    if (s->alive && !alive) { s->dead_tick = k; if (S->nev < 60) S->ev[S->nev++] = (SkEvent){SE_DIE, i, body[0]}; }
    s->score = score; s->alive = alive;
  }
  const char *f = str(p, "fz"), *w = str(p, "w");
  S->nf = 0;
  for (; f[0] && f[1] && f[2] && f[3]; f += 4) { int c = b36(f + 1); if (strchr("aopg", f[0]) && c < S->n && S->nf < SK_FRUIT) S->f[S->nf++] = (SkFruit){f[0], f[3] <= '9' ? f[3] - '0' : f[3] - 'a' + 10, c, 0, 0}; }
  memset(S->solid, 0, sizeof S->solid);
  for (; w[0] && w[1]; w += 2) { int c = b36(w); if (c < S->n) S->solid[c] = 1; }
  S->tick = k; S->ms = num(p, "ms", 125);
  if (S->ms < 40) S->ms = 40;
  if (S->ms > 400) S->ms = 400;
  if (S->limit) S->t = S->limit - num(p, "tl", 0);
  G.snap_at = now;
  lumps(&game); events();
#ifdef TRACE
  if (pads[0].held & B_1) { static SnakeSim c; int me = G.h[0].s; c = *S; c.s[me].bot = true; c.s[me].skill = 2; c.limit = 0; sk_step(&c); if (c.s[me].dir != S->s[me].dir) net_turn(c.s[me].dir); }
  trace_board();
#endif
}
static void on_end(json_t *p) {
  json_t *l = json_object_get(p, "res"), *r;
  size_t i;
  if (scr != GAME || G.kind != G_ONLINE || G.local || G.over || strcmp(str(p, "gid"), N.gid) || strcmp(str(p, "f"), N.host_id) || !json_is_array(l)) return;
  G.nrow = 0;
  json_array_foreach(l, i, r) if (G.nrow < SK_MAX) {
    Row *w = &G.row[G.nrow++];
    const char *nm = json_string_value(json_array_get(r, 0)), *id = json_string_value(json_array_get(r, 5));
    clean(w->name, nm ? nm : ""); w->skin = within(json_number_value(json_array_get(r, 1)), 0, SKIN_N - 1); w->score = (int)json_number_value(json_array_get(r, 2)); w->len = (int)json_number_value(json_array_get(r, 3));
    w->bot = json_number_value(json_array_get(r, 4)) != 0; w->me = id && !strcmp(id, N.id);
  }
  G.over = true; G.leaving = false; G.end_at = now + 400;
  cheer();
}
static void net_frame(void) {
  json_t *m;
  if (!N.ch) return;
  if (chan_state(N.ch) == CH_LOST) {
    int h = chan_http(N.ch);
    if (scr == GAME && G.kind == G_ONLINE && !G.over && G.local) {              // the game is here: it goes on without them
      chan_close(N.ch); N.ch = NULL; N.n = 0;
      members_changed();
      toast("The connection was lost.");
    } else if (scr == GAME && G.kind == G_ONLINE && !G.over) { host_gone(); strcpy(G.note, "The connection was lost"); chan_close(N.ch); N.ch = NULL; N.n = 0; }
    else if (scr == GAME) { chan_close(N.ch); N.ch = NULL; N.n = 0; }
    else give_up(h == 403 ? "The Arcade's server isn't letting Wiis in yet." : "Couldn't connect. Check your Internet.");
    return;
  }
  if (!N.in && now - N.since > 12000) { give_up("Couldn't connect. Check your Internet."); return; }
  if (chan_state(N.ch) == CH_JOINED && !N.tracked) { N.tracked = true; N.joined = floor(net_now()); track(); }
  while (N.ch && (m = chan_recv(N.ch))) {
    const char *ty = str(m, "t"), *e = str(m, "e");
    json_t *p = json_object_get(m, "p");
    if (!strcmp(ty, "state")) people(json_object_get(m, "s"));
    else if (strcmp(ty, "b") || !N.in) ;
    else if (!strcmp(e, "go")) on_go(p);
    else if (!strcmp(e, "st")) on_state(p);
    else if (!strcmp(e, "end")) on_end(p);
    else if (!strcmp(e, "in") && scr == GAME && G.kind == G_ONLINE && G.local && G.started && !strcmp(str(p, "gid"), N.gid)) {
      for (int i = 0; i < game.s.ns; i++) if (game.s.s[i].uid[0] && !strcmp(game.s.s[i].uid, str(p, "f"))) { sk_turn(&game.s, i, within(num(p, "d", 0), 0, 3)); break; }
    }
    json_decref(m);
  }
  if (N.auto_at && now > N.auto_at) { N.auto_at = 0; start_room(); }
}
static void demo_reset(void);
static void leave_game(void) {
  input_sideways(false); input_sticks(false); ui_nav(true);
  if (G.kind == G_ONLINE) {
    if (G.over && N.ch) { N.gid[0] = N.host_id[0] = 0; N.game = false; scr = LOBBY; track(); }
    else { bool lost = G.over; drop(); scr = ONLINE; strcpy(online_msg, lost ? "The connection was lost." : "You left the room."); }
  } else scr = G.kind == G_DAILY ? DAILY : G.kind == G_VERSUS ? VERSUS : HOME;
  if (scr == HOME) demo_reset();
}

// ---------- the home page, with a bot playing the picked mode ----------
static double demo_acc, demo_end;
static float stage_w, stage_h;
static void demo_reset(void) {
  float a = stage_h > 0 ? stage_w / stage_h : 1.32f;
  int w = 22, h = (int)(w / a + .5f);
  if (a < 1) { w = 13; h = (int)(w / a + .5f); }
  SkPlayer p = {"demo", my_skin(), true, 2, NULL};
  double ms = SPEEDS[K.speed].ms - 15;
  SkSetup o = {w, h < 9 ? 9 : h > 26 ? 26 : h, K.mode == M_CUSTOM ? K.custom : MODES[K.mode].rules, 3, ms < 85 ? 85 : ms, seed(), 0, SM_SOLO, .5};
  sk_make(&demo.s, &o, &p, 1);
  demo.v[0].n = 0; demo.v[0].dead_at = -1e9; demo_acc = demo_end = 0;
}
static void demo_draw(float x, float y, float w, float h, double dt) {
  SnakeSim *S = &demo.s;
  if (!S->n) demo_reset();
  if (S->over) { if (!demo_end) demo_end = now; if (now - demo_end > 1500) demo_reset(); }
  else {
    demo_acc += dt;
    for (int k = 0; demo_acc >= S->ms && k < 3 && !S->over; k++) { demo_acc -= S->ms; sk_step(S); lumps(&demo); for (int i = 0; i < S->nev; i++) if (S->ev[i].t == SE_DIE) demo.v[0].dead_at = now; }
    if (S->t > 40000) S->over = true;
  }
  float a = S->over ? 1 : demo_acc / S->ms, cs = w / S->w < h / S->h ? w / S->w : h / S->h;
  int me = 0;
  if (a > 1) a = 1;
  gfx_push(x + (w - S->w * cs) / 2, y + (h - S->h * cs) / 2, 1, 1);
  board_draw(&demo, a, cs, false, -1);
  if (S->rules & R_FOG) fog(S, &me, 1, a, cs);
  gfx_pop();
}
static void corners(float x, float y, float w, float h, float r, Col c) {       // rounds off what's been drawn square
  for (int i = 0; i < 4; i++) {
    float cx = i & 1 ? x + w : x, cy = i & 2 ? y + h : y, dx = i & 1 ? -1 : 1, dy = i & 2 ? -1 : 1, px = cx + dx * r, py = cy;
    for (int k = 1; k <= 8; k++) { float a = k * 1.5708f / 8, nx = cx + dx * r * (1 - sinf(a)), ny = cy + dy * r * (1 - cosf(a)); tri(cx, cy, px, py, nx, ny, c); px = nx; py = ny; }
  }
}
static float chips(float x, float y, float w, int rules, Col bg) {
  float cx = x;
  if (!rules) { chip(x, y, bg, E_APPLE, "Classic rules"); return y; }
  for (int i = 0; i < SK_RULES; i++) if (rules >> i & 1) {
    float cw = text_w(FY, 13, RULE_[i].n) + 33;
    if (cx > x && cx + cw > x + w) { cx = x; y += 24; }
    cx += chip(cx, y, bg, RULE_[i].icon, RULE_[i].n) + 6;
  }
  return y;
}
static void home(double dt) {
  const float mx = 24, top = 72, sw = gW > 700 ? 288 : 244, sx = gW - mx - sw, w = sx - mx - 14, h = 388;
  char b[64];
  // the name, and the buttons beside it
  { float p[24][2]; int n = 0; for (float a = 5.7f; a > .5f; a -= .22f) { p[n][0] = 2 + 1.25f * cosf(a); p[n++][1] = 2 + 1.25f * sinf(a); }
    Look o = {.dir = 1, .al = 1, .t = .5f};
    gfx_push(mx - 2, 18, 1, 1); snake_draw((const float (*)[2])p, n, 11.5f, my_skin(), &o); gfx_pop(); tex_draw(&t_apple, mx + 14, 34, 15, 15, 0xffffffff); }
  float tpx = gW > 700 ? 36 : 29;
  shady(tpx, mx + 52, 40, AL, LIME, LIME_D, 3, "SNAKE"); shady(tpx, mx + 60 + text_w(FX, tpx, "SNAKE"), 40, AL, C_RED, RED_D, 3, "RUSH");
  static const u8 ics[5] = {I_SKIN, I_BEST, I_HOW, I_SET, I_BACK};
  static const u8 to[4] = {SKINS_, BESTS, HOWTO, SETTINGS};
  float x = gW - mx - 5 * 43 + 5;
  float px = x;
  for (int i = 0; i < 5; i++, x += 43) {
    if (ibtn(x, 20, 38, ics[i], true)) { if (i == 4) { scene_go(shop_home); return; } scr = to[i]; return; }
    if (!i && skins_open() > K.seen) { circle(x + 37, 22, 7, C_BG); circle(x + 37, 22, 5, C_RED); }
  }
  sprintf(b, "%d", stars_all());
  float pw = text_w(FY, 16, b) + 42;
  px -= pw + 7;
  soft(px, 23, pw, 38, 19, WELL); soft(px, 20, pw, 38, 19, PANEL2); star(px + 20, 39, 18, C_GOLD); text(FY, 16, px + 32, 39, AL, C_INK, b);
  if (gW > 700) { const char *nm = my_name(); float tw = text_w(FY, 15, nm); pw = tw + 48; px -= pw + 7; if (px > 400) { soft(px, 23, pw, 38, 19, WELL); soft(px, 20, pw, 38, 19, PANEL2); circle(px + 20, 39, 9, SKINS[my_skin()].a); text(FY, 15, px + 35, 39, AL, C_INK, nm); } }
  // the stage
  if (stage_w != w) { stage_w = w; stage_h = h; demo_reset(); }
  soft(mx, top + 6, w, h, 24, 0x2d4d18ff); rect(mx, top, w, h, 0x4f7f2cff);
  demo_draw(mx, top, w, h, dt);
  { float k = gW > 700 ? .42f : .2f; vgrad(mx, top + h * k, w, h * (1 - k), 0x08120a00, 0x08120ae8); }
  corners(mx, top, w, h, 24, C_BG);
  const typeof(MODES[0]) *m = &MODES[K.mode];
  int best = K.best[K.mode][K.size][K.speed][K.fruit];
  soft(mx + 13, top + 13, 118, 25, 12, 0x0a160ebf); text(FY, 13, mx + 72, top + 25, AC, 0xdfeadfff, "LIVE PREVIEW");
  soft(mx + w - 99, top + 13, 86, 47, 14, 0x0a160ebf); text(FY, 12, mx + w - 24, top + 25, AR, C_MUTE, "YOUR BEST"); sprintf(b, "%d", best); text(FX, 24, mx + w - 24, top + 45, AR, C_GOLD, best ? b : "–");
  bool wide = gW > 700;
  float iw = wide ? w - 190 : w - 36, lines = text_lines(FY, 15, iw, m->d), by = top + h - (wide ? 24 : 82), y = by - lines * 19 - 66;
  snprintf(b, sizeof b, "MODE %d OF %d · %s · %s BOARD", K.mode + 1, MODE_N, SPEEDS[K.speed].n, SIZES[K.size].n);
  for (char *c = b; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
  emoji(m->icon, mx + 27, y, 18, 1); text_fit(FY, 13, mx + 40, y, iw - 20, AL, LIME, b);
  shady(wide ? 42 : 36, mx + 18, y + 29, AL, 0xffffffff, 0x00000059, 3, m->n);
  text_wrap(FY, 15, mx + 18, y + 57, iw, 19, 3, 0xdfeadfff, m->d);
  int r = K.mode == M_CUSTOM ? K.custom : m->rules, nr = __builtin_popcount(r);
  if (nr <= (wide ? 3 : 2)) chips(mx + 18, by, iw, r, 0xffffff26); else { sprintf(b, "%d rules on", nr); chip(mx + 18, by, 0xffffff26, E_CUSTOM, b); }
  ui_first();
  if (wide ? cbtn(mx + w - 164, top + h - 78, 146, 56, "PLAY", ST_LIME, I_PLAY, true) : cbtn(mx + 18, top + h - 64, w - 36, 48, "PLAY", ST_LIME, I_PLAY, true)) { start_solo(K.mode); return; }
  // today's challenge
  int di = sk_daily_index(T.y, T.m, T.d), st = streak();
  const SkDaily *d = &sk_daily[di];
  const DayRec *rec = day_rec(T.y, T.m, T.d);
  float g = 0;
  bool hit = ui_hot(sx, top, sw, 74, &g, NULL);
  soft(sx - g * 3, top - g * 3, sw + g * 6, 79 + g * 6, 19 + g * 3, alpha(0xffffffff, g * .9f));
  soft(sx, top + 5, sw, 74, 19, 0xb8661aff); rrect(sx, top, sw, 74, 19, 0xffc53eff, 0xffa03cff);
  soft(sx + 11, top + 11, 52, 52, 15, 0xffffff8c); emoji(DAILY_ICON[di], sx + 37, top + 37, 36, 1);
  if (st) { sprintf(b, "%d", st); float k = text_w(FX, 14, b) + 28; soft(sx + 68 - k, top + 53, k, 20, 8, RED_D); soft(sx + 68 - k, top + 51, k, 20, 8, C_RED); emoji(E_FIRE, sx + 68 - k + 12, top + 61, 14, 1); text(FX, 14, sx + 62, top + 61, AR, 0xffffffff, b); }
  sprintf(b, "DAILY · %.3s %d", MONTHS[T.m], T.d); text(FY, 12, sx + 74, top + 16, AL, 0x3a1d00bf, b);
  text_fit(FX, 24, sx + 74, top + 36, sw - 84, AL, 0x3a1d00ff, d->name);
  if (rec && rec->best) snprintf(b, sizeof b, "Best %d · goals %d / %d / %d", rec->best, d->goal[0], d->goal[1], d->goal[2]); else snprintf(b, sizeof b, "Goals %d / %d / %d", d->goal[0], d->goal[1], d->goal[2]);
  text_fit(FY, 13, sx + 74, top + 58, sw - 84, AL, 0x3a1d00d0, b);
  stars(sx + sw - 46, top + 16, 14, 16, rec ? rec->stars : 0, 0xffffffff, 0x3a1d0040);
  if (hit) { sfx(S_CLICK); cal = T; scr = DAILY; return; }
  // the modes
  float ly = top + 90;
  soft(sx, ly + 5, sw, 234, 18, WELL); soft(sx, ly, sw, 234, 18, PANEL);
  for (int i = 0; i < MODE_N; i++) {
    float iw2 = (sw - 23) / 2, bx = sx + 8 + (i & 1) * (iw2 + 7), yy = ly + 8 + (i >> 1) * 44;
    bool on = i == K.mode;
    int bst = K.best[i][K.size][K.speed][K.fruit];
    g = 0;
    bool click = ui_hot(bx, yy, iw2, 39, &g, NULL);
    if (on) soft(bx, yy + 2, iw2, 39, 12, LIME_D);
    float up = on ? 2 : 0;
    soft(bx, yy - up, iw2, 39, 12, on ? lerpc(LIME, 0xffffffff, g * .3f) : lerpc(PANEL2, 0x3a7a60ff, g));
    soft(bx + 5, yy + 5 - up, 29, 29, 9, on ? 0xffffff59 : 0x00000033); emoji(MODES[i].icon, bx + 19.5f, yy + 19.5f - up, 21, 1);
    text_fit(FX, 17, bx + 40, yy + (bst ? 13 : 20) - up, iw2 - 46, AL, on ? ON_LIME : C_INK, MODES[i].n);
    if (bst) { star(bx + 46, yy + 29 - up, 11, on ? 0x2b4d18ff : C_GOLD); textf(FY, 13, bx + 54, yy + 29 - up, AL, on ? 0x2b4d18ff : C_GOLD, "Best %d", bst); }
    if (click) { if (on) { start_solo(i); return; } K.mode = i; keep(); demo_reset(); sfx(S_CLICK); }
  }
  if (cbtn(sx, top + 340, sw / 2 - 5, 44, "ONLINE", ST_BLUE, I_ONLINE, true)) { online_msg[0] = 0; scr = ONLINE; return; }
  if (cbtn(sx + sw / 2 + 5, top + 340, sw / 2 - 5, 44, "VERSUS", ST_RED, I_BOT, true)) { scr = VERSUS; return; }
  if (any.down & (B_B | B_HOME)) scene_go(shop_home);
}

// ---------- the other pages ----------
static float page(const char *title, const char *sub, float w, float h, float *x) {       // returns where to go on from
  if (w > gW - 32) w = gW - 32;
  *x = gW / 2 - w / 2;
  float y = 236 - h / 2;
  box(*x, y, w, h);
  text(FX, 30, *x + 22, y + 30, AL, C_INK, title);
  if (sub) { float a = text_w(FX, 30, title) + 36; if (text_w(FY, 14, sub) < w - a - 20) text(FY, 14, *x + 22 + a - 14, y + 33, AL, C_MUTE, sub); else { text_fit(FY, 14, *x + 22, y + 58, w - 44, AL, C_MUTE, sub); return y + 74; } }
  return y + 56;
}
static bool back(int to) { if (any.down & (B_B | B_HOME)) { sfx(S_BACK); scr = to; return true; } return false; }
static void skins(void) {
  float x, w = gW > 700 ? 790 : 608, y = page("Your snake", "Patterned snakes unlock with daily stars and high scores.", w, 436, &x);
  int cols = gW > 700 ? 7 : 5, rows = (SKIN_N + cols - 1) / cols;
  if (w > gW - 32) w = gW - 32;
  float cw = (w - 44 - (cols - 1) * 8) / cols, top = y, ch = (236 + 218 - 62 - top) / rows - 8;
  for (int i = 0; i < SKIN_N; i++) {
    float bx = x + 22 + i % cols * (cw + 8), by = top + i / cols * (ch + 8), g = 0, pw = cw - 14, ph = pw / 2 < ch - 46 ? pw / 2 : ch - 46, py = by + (ch - ph - 40) / 2;
    bool open = skin_open(i), on = i == K.skin;
    if (on) ui_first();
    bool hit = ui_hot(bx, by, cw, ch, &g, NULL);
    if (on) soft(bx, by + 4, cw, ch, 14, LIME_D);
    soft(bx, by, cw, ch, 14, on ? lerpc(LIME, 0xffffffff, g * .3f) : lerpc(PANEL2, open ? 0x3a7a60ff : PANEL3, g));
    wavy(i, bx + 7, py, pw, ph, open ? 1 : .3f);
    corners(bx + 7, py, pw, ph, 9, on ? LIME : lerpc(PANEL2, open ? 0x3a7a60ff : PANEL3, g));
    if (!open) emoji(E_LOCK, bx + cw / 2, py + ph / 2, 26, 1);
    text(FX, 18, bx + cw / 2, py + ph + 16, AC, on ? ON_LIME : C_INK, SKINS[i].n);
    char b[32];
    if (SKINS[i].stars) sprintf(b, "%d daily stars", SKINS[i].stars); else sprintf(b, "Score %d", SKINS[i].best);
    text_fit(FY, 13, bx + cw / 2, py + ph + 33, cw - 8, AC, on ? 0x2b4d18ff : C_MUTE, open ? SKINS[i].pat ? "Unlocked!" : "Classic" : b);
    if (hit) { if (open && !on) { K.skin = i; keep(); pack_sfx("eat", 190); } else if (!open) sfx(S_TICK); }
  }
  if (K.seen != skins_open()) { K.seen = skins_open(); keep(); }
  if (cbtn(gW / 2 - 110, 236 + 218 - 56, 220, 40, "DONE", ST_LIME, -1, true) || any.down & (B_B | B_HOME)) { scr = HOME; demo_reset(); }
}
static void settings(void) {
  static const char *const sp[4] = {"Slow", "Normal", "Fast", "Insane"}, *const sz[3] = {"Small", "Normal", "Large"}, *const fr[3] = {"1", "3", "5"};
  float x, w = gW > 700 ? 800 : 608, y = page("Settings & rules", "Speed, board and fruit are for every solo mode.", w, 444, &x), sw = (w - 68) / 3;
  int v;
  label(x + 24, y + 4, "SPEED"); label(x + 36 + sw, y + 4, "BOARD"); label(x + 48 + 2 * sw, y + 4, "FRUIT");
  if ((v = seg(x + 22, y + 15, sw, 36, sp, NULL, 4, K.speed, 0, false)) >= 0) { K.speed = v; keep(); }
  if ((v = seg(x + 34 + sw, y + 15, sw, 36, sz, NULL, 3, K.size, 0, false)) >= 0) { K.size = v; keep(); }
  if ((v = seg(x + 46 + 2 * sw, y + 15, sw, 36, fr, NULL, 3, K.fruit, 0, false)) >= 0) { K.fruit = v; keep(); }
  label(x + 24, y + 68, "CUSTOM MODE'S RULES");
  int cols = gW > 700 ? 3 : 2, rows = SK_RULES / cols;
  float cw = (w - 44 - (cols - 1) * 8) / cols, top = y + 80, ch = (236 + 222 - 60 - top) / rows - 6;
  for (int i = 0; i < SK_RULES; i++) {
    float bx = x + 22 + i % cols * (cw + 8), by = top + i / cols * (ch + 6), g = 0;
    bool on = K.custom >> i & 1;
    if (ui_hot(bx, by, cw, ch, &g, NULL)) { K.custom ^= 1 << i; keep(); sfx(S_CLICK); }
    soft(bx, by, cw, ch, 12, lerpc(PANEL2, 0x3a7a60ff, g));
    emoji(RULE_[i].icon, bx + 22, by + ch / 2, 24, 1);
    bool two = ch > 34;
    text(FX, 17, bx + 42, by + ch / 2 - (two ? 8 : 0), AL, C_INK, RULE_[i].n);
    if (two) { if (ch > 50 && text_w(FY, 13, RULE_[i].d) > cw - 98) text_wrap(FY, 12.5f, bx + 42, by + ch / 2 + 7, cw - 94, 13, 2, C_MUTE, RULE_[i].d); else text_fit(FY, 13, bx + 42, by + ch / 2 + 10, cw - 98, AL, C_MUTE, RULE_[i].d); }
    soft(bx + cw - 48, by + ch / 2 - 11, 38, 22, 11, on ? LIME_D : WELL); circle(bx + cw - (on ? 21 : 37), by + ch / 2, 8, on ? 0xffffffff : 0x7f9a8aff);
  }
  ui_first();
  if (cbtn(gW / 2 - 110, 236 + 222 - 54, 220, 40, "DONE", ST_LIME, -1, true) || any.down & (B_B | B_HOME)) { scr = HOME; demo_reset(); }
}
static void howto(void) {
  static const struct { int ic; const char *s; } t[6] = {
    {E_SNAKE, "Steer with the + Control Pad, holding the Wii Remote sideways, or with the stick of a Nunchuk, Classic Controller or GameCube Controller. The snake moves on its own: you only turn."},
    {E_APPLE, "Eat fruit to grow and score. Don't hit the walls or your own tail. Quick double turns are remembered, so you can whip round tight corners."},
    {E_CUSTOM, "Every mode changes the rules: wrap through the edges, jump through portals, dodge poison, flip round on every bite. Mix your own in Custom (Settings)."},
    {E_STAR, "A new daily challenge every day, the same one as on the website, with three star goals. The calendar keeps every day you've played, and stars unlock new snakes."},
    {E_CUP, "Versus: you against bots, or up to four of you on this Wii with a Wii Remote each. Online: up to 6 snakes on one board, on the website and on other Wiis."},
    {E_TIME, "+ pauses. HOME leaves."}};
  float x, w = gW > 700 ? 720 : 608, y = page("How to play", NULL, w, 440, &x) + 10;
  float lh = gW > 700 ? 19 : 17;
  for (int i = 0; i < 6; i++) { emoji(t[i].ic, x + 38, y + 4, 26, 1); y += lh * text_wrap(FY, gW > 700 ? 15 : 14, x + 64, y, w - 84, lh, 4, C_INK, t[i].s) + (gW > 700 ? 10 : 8); }
  ui_first();
  if (cbtn(gW / 2 - 110, 236 + 220 - 54, 220, 40, "GOT IT", ST_LIME, -1, true)) scr = HOME;
  back(HOME);
}
static void bests(void) {
  float x, w = gW > 700 ? 720 : 608, y = page("Best scores", "Your best in each mode, at any speed and board size.", w, 372, &x) + 4;
  for (int i = 0; i < MODE_N; i++) {
    int top = 0, a = 0, b = 0;
    for (int s = 0; s < 4; s++) for (int v = 0; v < 4; v++) for (int f = 0; f < 3; f++) if (K.best[i][s][v][f] > top) { top = K.best[i][s][v][f]; a = s; b = v; }
    float cw = (w - 54) / 2, bx = x + 22 + (i & 1) * (cw + 10), yy = y + (i >> 1) * 47;
    soft(bx, yy, cw, 41, 13, PANEL2); emoji(MODES[i].icon, bx + 23, yy + 20, 24, 1);
    text(FX, 18, bx + 44, yy + (top ? 13 : 20), AL, C_INK, MODES[i].n);
    if (top) textf(FY, 13, bx + 44, yy + 30, AL, C_MUTE, "%s · %s", SPEEDS[b].n, SIZES[a].n);
    char n[12]; sprintf(n, "%d", top); text(FX, 24, bx + cw - 16, yy + 20, AR, C_GOLD, top ? n : "–");
  }
  ui_first();
  if (cbtn(gW / 2 - 110, 236 + 186 - 56, 220, 40, "BACK", ST_LIME, -1, true)) scr = HOME;
  back(HOME);
}
static void daily(void) {
  const float w = gW > 700 ? 800 : 612, x = gW / 2 - w / 2, y = 16, h = 444, cell = gW > 700 ? 50 : 41, gx = x + 20, gw = cell * 7 + 24, rx = gx + gw + 18, rw = x + w - 20 - rx;
  char b[96];
  box(x, y, w, h);
  int idx = cal.y * 12 + cal.m, cur = T.y * 12 + T.m, days = days_in(cal.y, cal.m), first = weekday(cal.y, cal.m, 1);
  if (ibtn(gx, y + 14, 34, I_BACK, idx > cur - 12) || (any.down & B_MINUS && idx > cur - 12)) { if (--cal.m < 0) { cal.m = 11; cal.y--; } cal.d = 1; return; }
  if (ibtn(gx + gw - 34, y + 14, 34, I_NEXT, idx < cur) || (any.down & B_PLUS && idx < cur)) { if (++cal.m > 11) { cal.m = 0; cal.y++; } cal.d = cal.y == T.y && cal.m == T.m ? T.d : 1; return; }
  textf(FX, 25, gx + gw / 2, y + 32, AC, C_INK, "%s %d", MONTHS[cal.m], cal.y);
  int done = 0, got = 0, sofar = idx < cur ? days : idx == cur ? T.d : 0, weeks = (first + days + 6) / 7;
  float ch = (h - 158) / weeks - 4, cy = y + 126;
  if (ch > cell) ch = cell;
  for (int d = 1; d <= days; d++) { const DayRec *r = day_rec(cal.y, cal.m, d); if (r) { done += r->stars > 0; got += r->stars; } }
  const float s3 = (gw - 12) / 3;
  const char *const sl[3] = {"STREAK", "DAYS DONE", "STARS"};
  for (int i = 0; i < 3; i++) {
    float bx = gx + i * (s3 + 6);
    soft(bx, y + 56, s3, 40, 12, PANEL2); text(FY, 11.5f, bx + s3 / 2, y + 66, AC, C_MUTE, sl[i]);
    if (!i) sprintf(b, "%d", streak()); else if (i == 1) sprintf(b, "%d/%d", done, sofar); else sprintf(b, "%d/%d", got, sofar * 3);
    if (!i) emoji(E_FIRE, bx + s3 / 2 - text_w(FX, 20, b) / 2 - 5, y + 84, 17, 1);
    text(FX, 20, bx + s3 / 2 + (i ? 0 : 9), y + 84, AC, C_INK, b);
  }
  for (int i = 0; i < 7; i++) { char c[2] = {DAYS[i][0], 0}; text(FY, 13, gx + i * (cell + 4) + cell / 2, y + 112, AC, C_MUTE, c); }
  for (int d = 1; d <= days; d++) {
    int k = first + d - 1, n = day_no(cal.y, cal.m, d) - day_no(T.y, T.m, T.d);
    const DayRec *r = day_rec(cal.y, cal.m, d);
    float bx = gx + k % 7 * (cell + 4), by = cy + k / 7 * (ch + 4), g = 0;
    bool fut = n > 0, sel = cal.d == d, win = r && r->stars, tried = r && !win;
    if (sel) ui_first();
    if (!fut && ui_hot(bx, by, cell, ch, &g, NULL) && !sel) { cal.d = d; sfx(S_CLICK); }
    if (sel) soft(bx - 3, by - 3, cell + 6, ch + 6, 13, C_GOLD); else if (!n) soft(bx - 2, by - 2, cell + 4, ch + 4, 12, 0xffffffff);
    gfx_push(0, 0, 1, fut ? .35f : 1);
    Col bg = win ? LIME_D : tried ? 0x3d4a22ff : PANEL2;
    soft(bx, by, cell, ch, 10, lerpc(bg, 0xffffffff, g * .25f));
    emoji(fut ? E_LOCK : DAILY_ICON[sk_daily_index(cal.y, cal.m, d)], bx + cell / 2 + 3, by + ch / 2 - (win || tried ? 2 : 0), ch * .52f, r || fut || !n ? 1 : .45f);
    textf(FX, 13, bx + 5, by + 9, AL, win ? 0xe4ffd0ff : C_MUTE, "%d", d);
    if (win) stars(bx + cell / 2 - 9, by + ch - 6, 10, 10, r->stars, C_GOLD, 0xffffff40); else if (tried) textf(FY, 12, bx + cell / 2, by + ch - 7, AC, 0xffcf3fff, "%d", r->best);
    gfx_pop();
  }
  // the day that's picked
  int di = sk_daily_index(cal.y, cal.m, cal.d), n = day_no(cal.y, cal.m, cal.d) - day_no(T.y, T.m, T.d);
  const SkDaily *c = &sk_daily[di];
  const DayRec *r = day_rec(cal.y, cal.m, cal.d);
  soft(rx, y + 14, rw, h - 96, 16, WELL);
  soft(rx + 14, y + 28, 56, 56, 16, PANEL2); emoji(DAILY_ICON[di], rx + 42, y + 56, 40, 1);
  if (n) snprintf(b, sizeof b, "%s, %.3s %d%s", DAYS[weekday(cal.y, cal.m, cal.d)], MONTHS[cal.m], cal.d, r ? "" : " · missed"); else strcpy(b, "Today");
  for (char *q = b; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
  text_fit(FY, 13, rx + 82, y + 40, rw - 92, AL, LIME, b);
  text_fit(FX, 26, rx + 82, y + 64, rw - 92, AL, C_INK, c->name);
  float yy = y + 106;
  yy += 19 * text_wrap(FY, 15, rx + 14, yy, rw - 28, 19, 3, C_INK, c->about) + 10;
  yy = chips(rx + 14, yy, rw - 28, c->rules, PANEL3) + 25;
  float cx = rx + 14;
  sprintf(b, "%s board", SIZES[c->size].n); cx += chip(cx, yy, PANEL3, -1, b) + 6;
  sprintf(b, "%s speed", SPEEDS[c->speed].n); cx += chip(cx, yy, PANEL3, -1, b) + 6;
  if (cx + 54 > rx + rw) { cx = rx + 14; yy += 24; }
  sprintf(b, "%d fruit", FRUITS[c->fruit]); cx += chip(cx, yy, PANEL3, -1, b) + 6;
  if (c->time) { if (cx + 62 > rx + rw) { cx = rx + 14; yy += 24; } sprintf(b, "%d s", c->time); chip(cx, yy, PANEL3, E_TIME, b); }
  yy += 22;
  for (int i = 0; i < 3; i++) {
    float gww = (rw - 28 - 12) / 3, bx = rx + 14 + i * (gww + 6);
    bool on = r && r->best >= c->goal[i];
    if (on) soft(bx, yy + 3, gww, 44, 12, GOLD_D);
    soft(bx, yy, gww, 44, 12, on ? C_GOLD : PANEL2);
    for (int j = 0; j <= i; j++) star(bx + gww / 2 + (j - i * .5f) * 15, yy + 14, 14, on ? ON_GOLD : C_MUTE);
    textf(FX, 17, bx + gww / 2, yy + 32, AC, on ? ON_GOLD : C_INK, "%d pts", c->goal[i]);
  }
  if (r) snprintf(b, sizeof b, "Your best: %d · %d %s", r->best, r->tries, r->tries == 1 ? "try" : "tries"); else strcpy(b, "Not played yet.");
  text(FY, 15, rx + 16, yy + 66, AL, r ? C_INK : C_MUTE, b);
  if (cbtn(rx, y + h - 66, rw * .32f - 5, 46, "BACK", ST_GRAY, -1, true)) { scr = HOME; return; }
  if (cbtn(rx + rw * .32f + 5, y + h - 66, rw * .68f - 5, 46, !n ? "PLAY TODAY'S" : r && r->stars ? "PLAY AGAIN" : "CATCH UP", ST_GOLD, -1, true)) { start_daily(cal); return; }
  back(HOME);
}
static void versus(void) {
  static const char *const who[4] = {"Just me", "2", "3", "4"}, *const num_[6] = {"0", "1", "2", "3", "4", "5"}, *const sk[3] = {"Easy", "Normal", "Hard"}, *const ma[2] = {"Last snake standing", "Score attack · 2 min"};
  float x, w = gW > 700 ? 720 : 608, y = page("Versus", "You against bots, or together with a Wii Remote each.", w, 436, &x), hw = (w - 56) / 2;
  int v, on = controllers(NULL), lo, hi;
  if (K.vs.who > (on < 1 ? 1 : on)) K.vs.who = on < 1 ? 1 : on;
  hi = SK_MAX - K.vs.who; lo = K.vs.who == 1;
  if (K.vs.bots < lo) K.vs.bots = lo;
  if (K.vs.bots > hi) K.vs.bots = hi;
  u32 off = 0, moff = 0;
  for (int i = on < 1 ? 1 : on; i < 4; i++) off |= 1u << i;
  for (int i = 0; i < 6; i++) if (i < lo || i > hi) moff |= 1u << i;
  label(x + 24, y + 4, "PLAYERS"); label(x + 36 + hw, y + 4, "BOTS");
  if ((v = seg(x + 22, y + 15, hw, 40, who, NULL, 4, K.vs.who - 1, off, false)) >= 0) { K.vs.who = v + 1; keep(); }
  if ((v = seg(x + 34 + hw, y + 15, hw, 40, num_, NULL, 6, K.vs.bots, moff, false)) >= 0) { K.vs.bots = v; keep(); }
  text_fit(FY, 13, x + 24, y + 68, w - 48, AL, C_GOLD, on < 2 ? "Turn on another Wii Remote to add a player." : on < 4 ? "Everyone plays with their own remote. Turn on another to add a player." : "Everyone plays with their own remote.");
  label(x + 24, y + 92, "MATCH"); label(x + 36 + hw, y + 92, "BOT SKILL");
  if ((v = seg(x + 22, y + 103, hw, 40, ma, NULL, 2, K.vs.score, 0, false)) >= 0) { K.vs.score = v; keep(); }
  if ((v = seg(x + 34 + hw, y + 103, hw, 40, sk, NULL, 3, K.vs.skill, 0, false)) >= 0) { K.vs.skill = v; keep(); }
  label(x + 24, y + 162, "MODE");
  const char *nm[9]; u8 ic[9];
  for (int i = 0; i < 9; i++) { nm[i] = MODES[i].n; ic[i] = MODES[i].icon; }
  for (int r = 0; r < 3; r++) if ((v = seg(x + 22, y + 173 + r * 46, w - 44, 42, nm + r * 3, ic + r * 3, 3, K.vs.mode - r * 3, 0, false)) >= 0) { K.vs.mode = r * 3 + v; keep(); }
  if (cbtn(x + 22, 236 + 218 - 62, w * .36f - 26, 46, "BACK", ST_GRAY, -1, true)) { scr = HOME; return; }
  ui_first();
  if (cbtn(x + w * .36f + 4, 236 + 218 - 62, w * .64f - 26, 46, "PLAY", ST_RED, I_PLAY, true)) { start_versus(); return; }
  back(HOME);
}
static void online(void) {
  static bool typing;
  if (typing) {
    char c[204];
    int k = kb_frame(c);
    if (k) typing = false;
    if (k == 1) { if (strlen(c) == 4) try_(TRY_JOIN, c); else strcpy(online_msg, "Room codes have 4 letters."); }
    return;
  }
  bool ok = signed_in() && !N.trying;
  float x, w = 500, y = page("Online", NULL, w, 360, &x);
  y += 18 * text_wrap(FY, 15, x + 22, y + 6, w - 44, 18, 4, C_MUTE, signed_in() ? "Up to 6 snakes on one board, with players on the website and on other Wiis. Quick match finds a public room; or make a private room and share its code." : "Playing online takes an Arcade account. Sign in from The Arcade's Settings first.") + 14;
  ui_first();
  if (cbtn(x + 22, y, w - 44, 48, "QUICK MATCH", ST_BLUE, I_QUICK, ok)) try_(TRY_QUICK, NULL);
  if (cbtn(x + 22, y + 60, w / 2 - 27, 46, "PRIVATE ROOM", ST_GRAY, -1, ok)) try_(TRY_MAKE, NULL);
  if (cbtn(x + w / 2 + 5, y + 60, w / 2 - 27, 46, "JOIN WITH A CODE", ST_GOLD, -1, ok)) { typing = true; kb_open("Room code", "", 4, KB_CODE); }
  if (N.trying) { ui_spinner(x + 40, y + 132, 11, LIME); text(FY, 15, x + 60, y + 132, AL, C_GOLD, "Connecting…"); } else text_fit(FY, 15, x + 24, y + 132, w - 48, AL, C_GOLD, online_msg);
  if (cbtn(x + 22, 236 + 180 - 58, w - 44, 42, N.trying ? "CANCEL" : "BACK", ST_GRAY, -1, true) || any.down & (B_B | B_HOME)) { if (N.trying) { drop(); N.trying = TRY_NONE; } else scr = HOME; }
}
static void cfg_set(const Cfg *c) { N.cfg = *c; if (N.n) N.m[0].c = *c; track(); }
static void lobby(void) {
  static const char *const ma[2] = {"Last standing", "Score · 2 min"}, *const num_[6] = {"0", "1", "2", "3", "4", "5"}, *const sp[3] = {"Slow", "Normal", "Fast"}, *const sz[3] = {"Normal", "Large", "Huge"};
  const float w = gW > 700 ? 810 : 612, x = gW / 2 - w / 2, y = 16, h = 444, lw = w * .43f, rx = x + lw + 30, rw = w - lw - 50;
  bool H = i_host();
  Cfg c = *room_cfg();
  int bots = room_bots(), ready = players_ready(), v;
  char b[80];
  box(x, y, w, h);
  text(FY, 12.5f, x + 22, y + 20, AL, C_MUTE, N.open ? "PUBLIC ROOM" : "ROOM CODE · SHARE IT");
  if (N.open) snprintf(b, sizeof b, "#%s", N.room + 3); else snprintf(b, sizeof b, "%s", N.room + 2);
  { float xx = x + 22; for (char *q = b; *q; q++) { char o[2] = {*q, 0}; text(FX, 44, xx, y + 50, AL, C_GOLD, o); xx += text_w(FX, 44, o) + 6; } }
  snprintf(b, sizeof b, "%d/%d players", N.n, ROOM_MAX); text(FY, 14, x + lw + 12, y + 50, AR, C_MUTE, b);
  for (int i = 0; i < ROOM_MAX; i++) {
    float yy = y + 82 + i * 45;
    if (i < N.n) {
      const Member *m = &N.m[i];
      bool me = !strcmp(m->id, N.id);
      if (me) soft(x + 18, yy - 2, lw - 2, 42, 13, LIME);
      soft(x + 20, yy, lw - 6, 38, 11, PANEL2); circle(x + 38, yy + 19, 8, SKINS[m->k].a);
      const char *tg = !i ? "HOST" : m->game ? "IN GAME" : NULL;
      float tw = tg ? text_w(FY, 11.5f, tg) + 14 : 0;
      snprintf(b, sizeof b, "%s%s", m->name, me ? " (you)" : ""); text_fit(FX, 18, x + 54, yy + 19, lw - 66 - tw, AL, C_INK, b);
      if (tg) { soft(x + lw + 6 - tw, yy + 10, tw, 18, 7, C_GOLD); text(FY, 11.5f, x + lw + 6 - tw / 2, yy + 19, AC, ON_GOLD, tg); }
    } else if (i - N.n < bots) {
      soft(x + 20, yy, lw - 6, 38, 11, PANEL2); circle(x + 38, yy + 19, 8, 0x6b7280ff); text(FX, 18, x + 54, yy + 19, AL, C_INK, BOTS[i - N.n]);
      soft(x + lw - 30, yy + 10, 36, 18, 7, PANEL3); text(FY, 11.5f, x + lw - 12, yy + 19, AC, C_INK, "BOT");
    } else { soft(x + 20, yy, lw - 6, 38, 11, 0x00000026); text(FY, 14, x + 36, yy + 19, AL, 0xffffff48, "Waiting for a player…"); }
  }
  u32 off = 0;
  for (int i = 0; i < 6; i++) if (i > ROOM_MAX - N.n) off |= 1u << i;
  float yy = y + 14, hw = (rw - 10) / 2;
  text(FY, 13, rx + 2, yy + 6, AL, C_MUTE, "MATCH"); text(FY, 13, rx + rw, yy + 6, AR, C_MUTE, H ? "You're the host: you pick" : "The host picks");
  if ((v = seg(rx, yy + 17, rw, 38, ma, NULL, 2, c.score, 0, !H)) >= 0) { c.score = v; cfg_set(&c); }
  label(rx + 2, yy + 70, "BOTS"); if ((v = seg(rx, yy + 80, rw, 38, num_, NULL, 6, bots, off, !H)) >= 0) { c.bots = v; cfg_set(&c); }
  label(rx + 2, yy + 133, "SPEED"); if ((v = seg(rx, yy + 143, hw, 38, sp, NULL, 3, c.speed, 0, !H)) >= 0) { c.speed = v; cfg_set(&c); }
  label(rx + hw + 12, yy + 133, "BOARD"); if ((v = seg(rx + hw + 10, yy + 143, hw, 38, sz, NULL, 3, c.size - 1, 0, !H)) >= 0) { c.size = v + 1; cfg_set(&c); }
  label(rx + 2, yy + 196, "MODE");
  const char *nm[8]; u8 ic[8]; int cur = 0;
  for (int i = 0; i < 8; i++) { nm[i] = MODES[ONLINE_MODES[i]].n; ic[i] = MODES[ONLINE_MODES[i]].icon; if (ONLINE_MODES[i] == c.mode) cur = i; }
  for (int r = 0; r < 2; r++) if ((v = seg(rx, yy + 206 + r * 42, rw, 38, nm + r * 4, ic + r * 4, 4, cur - r * 4, 0, !H)) >= 0) { c.mode = ONLINE_MODES[r * 4 + v]; cfg_set(&c); }
  *b = 0;
  if (busy()) strcpy(b, "A match is on. You'll play in the next one.");
  else if (ready + bots < 2) strcpy(b, N.open ? "Waiting for another player… (or add a bot)" : "Share the code with friends, or add bots to start now.");
  else if (N.auto_at) sprintf(b, "Starting in %d…", (int)ceil((N.auto_at - now) / 1000));
  else if (!H) snprintf(b, sizeof b, "Waiting for %s to start…", N.n ? N.m[0].name : "the host");
  text_fit(FY, 14, rx + 2, yy + 308, rw, AL, C_GOLD, b);
  if (cbtn(H ? rx : rx, y + h - 88, H ? rw * .36f - 5 : rw, 48, "LEAVE", ST_GRAY, -1, true) || any.down & (B_B | B_HOME)) { drop(); scr = ONLINE; online_msg[0] = 0; return; }
  if (H) { ui_first(); if (cbtn(rx + rw * .36f + 5, y + h - 88, rw * .64f - 5, 48, "START", ST_BLUE, I_PLAY, ready + bots > 1 && !busy())) start_room(); }
}

void snake_scene(void) {
  static bool open;
  static u64 last;
  static int was;
  if (!pack_use(pack_snake_bin)) { rect(0, 0, gW, GH, C_BG); ui_spinner(gW / 2, GH / 2, 26, LIME); open = false; return; }
  u64 t = gettime();
  if (!open) {
    open = true;
    art_load(); keep_load(); today();
    memset(&N, 0, sizeof N); memset(&demo, 0, sizeof demo); memset(&G, 0, sizeof G);
    scr = was = HOME; last = t; stage_w = 0; note_at = -1e9; nconf = conf_want = 0;
  }
  double dt = ticks_to_microsecs(t - last) / 1000.0;
  last = t;
  static u64 base;                                                // counted from a little before the first time: a smaller number, so that what moves with it moves smoothly
  if (!base) base = t - secs_to_ticks(100);
  now = ticks_to_microsecs(t - base) / 1000.0;
  if (dt > 100) dt = 100;
  if (gFrame % 60 == 0) today();
  net_frame();
  if (scr != was) { ui_refocus(); was = scr; }
  background();
  switch (scr) {
    case SKINS_: skins(); break; case SETTINGS: settings(); break; case HOWTO: howto(); break; case BESTS: bests(); break; case DAILY: daily(); break;
    case VERSUS: versus(); break; case ONLINE: online(); break; case LOBBY: lobby(); break; case GAME: game_frame(dt); break; default: home(dt);
  }
  confetti_draw();
  double a = now - note_at;
  if (a < 2400) { float k = a < 200 ? a / 200 : a > 2100 ? (2400 - a) / 300 : 1, w = text_w(FX, 20, note) + 40; soft(gW / 2 - w / 2, 84, w, 40, 15, alpha(WELL, k)); soft(gW / 2 - w / 2, 80, w, 40, 15, alpha(PANEL3, k)); text(FX, 20, gW / 2, 100, AC, alpha(0xffffffff, k), note); }
}
