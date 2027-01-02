// Blocktris and 2048: the same rules, colours and boxes as the website's.
#include "board.h"
#include "audio.h"
#include "net.h"
#include "rules.h"
#include "save.h"
#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define P_BG     0x14112bffu
#define P_PANEL  0x1f1a42ffu
#define P_EDGE   0x332e52ffu
#define P_TXT    0xf1effaffu
#define P_MUTED  0xa9a3c9ffu
#define P_ACCENT 0x6c5ce7ffu
#define P_BOARD  0x0b0918ffu
#define P_FRAME  0x342d6cffu

static u32 dice(void) {
  static u32 s;
  if (!s) rand_bytes(&s, 4);
  s ^= s << 13; s ^= s >> 17; s ^= s << 5;
  return s ? s : (s = 1);
}
static bool pbtn(float x, float y, float w, float h, const char *s, bool ghost) {
  float g;
  bool c = ui_hot(x, y, w, h, &g, NULL);
  if (ghost) rrect(x - 1, y - 1, w + 2, h + 2, 11, 0x413c5fff, 0x413c5fff);
  Col f = lerpc(ghost ? P_PANEL : P_ACCENT, 0x8b7dffff, g * .7f);
  rrect(x, y, w, h, 10, f, f);
  text(FM, h > 36 ? 19 : 16, x + w / 2, y + h / 2, AC, WHITE, s);
  if (c) sfx(S_CLICK);
  return c;
}
static void box(float x, float y, float w, float h, const char *t) {
  rrect(x - 1, y - 1, w + 2, h + 2, 11, P_EDGE, P_EDGE);
  rrect(x, y, w, h, 10, P_PANEL, P_PANEL);
  text(FM, 12.5f, x + 11, y + 16, AL, P_MUTED, t);
}
static void leave_to_shop(void) { input_sideways(false); ui_nav(true); save_write(); scene_go(shop_home); }

// ---------- Blocktris ----------
enum { COLS = 10, ROWS = 20 };
static const Col TC[8] = {0, 0x3ec7ffff, 0xffd23fff, 0xb56cffff, 0x5be37aff, 0xff5d73ff, 0x4d7cffff, 0xff9f43ff};   // I O T S Z J L
static const u8 TN[8] = {0, 4, 2, 3, 3, 3, 3, 3};
static const char *const TS[8] = {0, "....####........", "####", ".#.###...", ".####....", "##..##...", "#..###...", "..####..."};
typedef struct { int t, x, y, n; u8 m[4][4]; } Piece;
static struct {
  u8 grid[ROWS][COLS], bag[7];
  Piece p;
  int nbag, next, hold, score, lines, level;
  bool can_hold, running, paused, over;
  u32 drop_at, flash;
  int cleared;
} T;

static bool hits(const Piece *p, int dx, int dy) {
  for (int y = 0; y < p->n; y++) for (int x = 0; x < p->n; x++) if (p->m[y][x]) {
    int gx = p->x + x + dx, gy = p->y + y + dy;
    if (gx < 0 || gx >= COLS || gy >= ROWS || (gy >= 0 && T.grid[gy][gx])) return true;
  }
  return false;
}
static int take(void) {
  if (!T.nbag) {
    for (int i = 0; i < 7; i++) T.bag[i] = i + 1;
    for (int i = 6; i > 0; i--) { int j = dice() % (i + 1); u8 t = T.bag[i]; T.bag[i] = T.bag[j]; T.bag[j] = t; }
    T.nbag = 7;
  }
  return T.bag[--T.nbag];
}
static void shape(int t, u8 m[4][4]) { int n = TN[t]; memset(m, 0, 16); for (int i = 0; i < n * n; i++) m[i / n][i % n] = TS[t][i] == '#'; }
static void tris_over(void) { T.running = false; T.over = true; sfx(S_LOSE); save_write(); }
static void spawn(int t) {
  T.p.t = t; T.p.n = TN[t];
  shape(t, T.p.m);
  T.p.x = (COLS - T.p.n) / 2; T.p.y = t == 1 ? -1 : 0;
  if (hits(&T.p, 0, 0)) tris_over();
}
static void points(int n) { T.score += n; if (T.score > save.tris_best) save.tris_best = T.score; }
static void turn(int dir) {
  static const s8 kick[6][2] = {{0, 0}, {-1, 0}, {1, 0}, {-2, 0}, {2, 0}, {0, -1}};
  if (T.p.t == 2) return;
  Piece r = T.p;
  int n = r.n;
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) r.m[y][x] = dir > 0 ? T.p.m[n - 1 - x][y] : T.p.m[x][n - 1 - y];
  for (int i = 0; i < 6; i++) if (!hits(&r, kick[i][0], kick[i][1])) { r.x += kick[i][0]; r.y += kick[i][1]; T.p = r; sfx(S_TURN); return; }
}
static void lock(void) {
  for (int y = 0; y < T.p.n; y++) for (int x = 0; x < T.p.n; x++) if (T.p.m[y][x]) {
    if (T.p.y + y < 0) { tris_over(); return; }
    T.grid[T.p.y + y][T.p.x + x] = T.p.t;
  }
  static const int pts[5] = {0, 100, 300, 500, 800};
  int c = 0;
  for (int y = ROWS - 1; y >= 0; y--) {
    bool full = true;
    for (int x = 0; x < COLS; x++) full &= T.grid[y][x] != 0;
    if (!full) continue;
    memmove(T.grid[1], T.grid[0], y * COLS);
    memset(T.grid[0], 0, COLS);
    c++; y++;
  }
  if (c) { T.lines += c; points(pts[c] * T.level); T.level = T.lines / 10 + 1; sfx(S_CLEAR); } else sfx(S_DROP);
  T.can_hold = true;
  spawn(T.next);
  T.next = take();
}
static void tris_start(void) {
  memset(&T, 0, sizeof T);
  T.can_hold = T.running = true; T.level = 1;
  spawn(take());
  T.next = take();
  T.drop_at = now_ms();
}
static void cell(float x, float y, float s, Col c, float a) {
  rect(x + .7f, y + .7f, s - 1.4f, s - 1.4f, alpha(c, a));
  rect(x + .7f, y + .7f, s - 1.4f, s * .13f, alpha(0xffffff40, a));
}
static void mini(float cx, float cy, int t, float a) {
  if (!t) return;
  u8 m[4][4];
  int x0 = 4, x1 = 0, y0 = 4, y1 = 0;
  shape(t, m);
  for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (m[y][x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  float s = 20, ox = cx - (x1 - x0 + 1) * s / 2, oy = cy - (y1 - y0 + 1) * s / 2;
  for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (m[y][x]) cell(ox + (x - x0) * s, oy + (y - y0) * s, s, TC[t], a);
}
void tris_scene(void) {
  static bool open;
  if (!open) { memset(&T, 0, sizeof T); T.level = 1; open = true; }
  bool play = T.running && !T.paused;
  input_sideways(play);
  ui_nav(!play);
  if (any.down & B_HOME && T.running) T.paused = true;
  else if (any.down & B_PLUS && T.running) { T.paused = !T.paused; sfx(S_CLICK); }
  else if (play) {
    u32 d = 0, r = 0;
    for (int i = 0; i < 4; i++) {
      Pad *p = &pads[i];
      r |= p->repeat;
      // 2 and 1 turn on a Wii Remote held sideways, and A or B holds; pointing at the TV, and on other controllers, A and B
      // turn, and - (X, Y, L or R on those) holds
      d |= (p->down & (p->side ? B_2 : B_2 | B_A) ? 1 : 0) | (p->down & (p->side ? B_1 : B_1 | B_B) ? 2 : 0) | (p->down & (p->side ? B_A | B_B | B_MINUS : B_MINUS) ? 4 : 0);
    }
    if (r & B_LEFT && !hits(&T.p, -1, 0)) { T.p.x--; sfx(S_TICK); }
    if (r & B_RIGHT && !hits(&T.p, 1, 0)) { T.p.x++; sfx(S_TICK); }
    if (d & 1) turn(1);
    if (d & 2) turn(-1);
    if (d & 4 && T.can_hold) {
      int t = T.p.t;
      if (T.hold) spawn(T.hold); else { spawn(T.next); T.next = take(); }
      T.hold = t; T.can_hold = false; sfx(S_CLICK);
    }
    if (any.down & B_UP && T.running) { int n = 0; while (!hits(&T.p, 0, 1)) { T.p.y++; n++; } points(n * 2); lock(); T.drop_at = now_ms(); }
    else if (any.held & B_DOWN && T.running && (any.down & B_DOWN || gFrame % 3 == 0)) { if (!hits(&T.p, 0, 1)) { T.p.y++; points(1); } else if (any.down & B_DOWN || gFrame % 30 == 0) lock(); T.drop_at = now_ms(); }
    float wait = 800 * powf(.85f, T.level - 1);
    if (T.running && now_ms() - T.drop_at > (wait < 60 ? 60 : wait)) { T.drop_at = now_ms(); if (!hits(&T.p, 0, 1)) T.p.y++; else lock(); }
  } else T.drop_at = now_ms();

  rect(0, 0, gW, GH, P_BG);
  const float s = 21;
  float bx = gW / 2 - 5 * s, by = 30, sw = 122, lx = bx - 16 - sw, rx = bx + 10 * s + 16;
  rrect(bx - 2, by - 2, 10 * s + 4, 20 * s + 4, 6, P_FRAME, P_FRAME);
  rect(bx, by, 10 * s, 20 * s, P_BOARD);
  for (int x = 1; x < COLS; x++) rect(bx + x * s, by, 1, 20 * s, 0xffffff08);
  for (int y = 1; y < ROWS; y++) rect(bx, by + y * s, 10 * s, 1, 0xffffff08);
  for (int y = 0; y < ROWS; y++) for (int x = 0; x < COLS; x++) if (T.grid[y][x]) cell(bx + x * s, by + y * s, s, TC[T.grid[y][x]], 1);
  if (T.p.t) {
    int g = 0;
    if (T.running) while (!hits(&T.p, 0, g + 1)) g++;
    for (int y = 0; y < T.p.n; y++) for (int x = 0; x < T.p.n; x++) if (T.p.m[y][x]) {
      float px = bx + (T.p.x + x) * s, py = by + (T.p.y + y) * s;
      if (g && T.p.y + y + g >= 0) cell(px, py + g * s, s, TC[T.p.t], .18f);
      if (T.p.y + y >= 0) cell(px, py, s, TC[T.p.t], 1);
    }
  }
  box(lx, by, sw, 118, "HOLD"); mini(lx + sw / 2, by + 70, T.hold, T.can_hold ? 1 : .35f);
  box(lx, by + 132, sw, 60, "SCORE"); textf(FM, 22, lx + 11, by + 172, AL, P_TXT, "%d", T.score);
  box(lx, by + 206, sw, 60, "BEST"); textf(FM, 22, lx + 11, by + 246, AL, P_TXT, "%d", (int)save.tris_best);
  box(rx, by, sw, 118, "NEXT"); mini(rx + sw / 2, by + 70, T.next, 1);
  box(rx, by + 132, sw, 60, "LEVEL"); textf(FM, 22, rx + 11, by + 172, AL, P_TXT, "%d", T.level);
  box(rx, by + 206, sw, 60, "LINES"); textf(FM, 22, rx + 11, by + 246, AL, P_TXT, "%d", T.lines);
  static const char *const held[2][6][2] = {{{"A", "rotate"}, {"B", "rotate back"}, {"Up", "hard drop"}, {"Down", "soft drop"}, {"-", "hold"}, {"+", "pause"}},
    {{"2", "rotate"}, {"1", "rotate back"}, {"Up", "hard drop"}, {"Down", "soft drop"}, {"A", "hold"}, {"+", "pause"}}};
  bool side = false;
  for (int i = 0; i < 4; i++) side |= pads[i].side;
  const char *const (*keys)[2] = held[side];
  for (int i = 0; i < 6; i++) { text(FM, 14, rx, by + 286 + i * 21, AL, P_TXT, keys[i][0]); text(FS, 14, rx + 8 + text_w(FM, 14, keys[i][0]), by + 286 + i * 21, AL, P_MUTED, keys[i][1]); }
  if (!play) {
    float cx = gW / 2;
    rect(bx, by, 10 * s, 20 * s, 0x0b0918d9);
    text(FL, 30, cx, 150, AC, P_TXT, T.paused ? "Paused" : T.over ? "Game over" : "Blocktris");
    char b[64] = "Hold the remote sideways, or point it at the TV.";
    if (T.over) snprintf(b, sizeof b, "Score %d · %d lines", T.score, T.lines);
    if (T.paused) strcpy(b, "Press + to keep going.");
    char *nl = strchr(b, '\n');
    if (nl) *nl = 0;
    text(FS, 14, cx, 184, AC, P_MUTED, b);
    if (nl) text(FS, 14, cx, 204, AC, P_MUTED, nl + 1);
    if (pbtn(cx - 75, 228, 150, 44, T.paused ? "Resume" : T.over ? "Play again" : "Play", false) || (any.down & (B_2 | B_PLUS) && !T.running)) { if (T.paused) T.paused = false; else tris_start(); T.drop_at = now_ms(); }
    if (pbtn(cx - 75, 284, 150, 44, "Exit", true) || (any.down & B_HOME && !T.running)) { leave_to_shop(); open = false; }
  }
}

// ---------- 2048 ----------
typedef struct { int v; float x, y, fx, fy; float pop, born; bool dying; } Tile;
static Tile tile[32];
static int ntile, at[4][4];                   // which tile is where, or -1
static float slide = 1;
static bool lost_, won_, open2;

static void put(void) {                        // remember the game, so it's there next time
  memset(save.cells, 0, 16);
  for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (at[r][c] >= 0) { int v = tile[at[r][c]].v, k = 0; while (v > 1) { v >>= 1; k++; } save.cells[r * 4 + c] = k; }
}
static void from_save(void) {
  ntile = 0;
  for (int i = 0; i < 16; i++) {
    at[i / 4][i % 4] = -1;
    if (save.cells[i]) { tile[ntile] = (Tile){.v = 1 << save.cells[i], .x = i % 4, .y = i / 4, .fx = i % 4, .fy = i / 4, .pop = 1, .born = 1}; at[i / 4][i % 4] = ntile++; }
  }
  slide = 1;
}
static void add_tile(void) {
  int e[16], n = 0;
  for (int i = 0; i < 16; i++) if (!save.cells[i]) e[n++] = i;
  if (n) save.cells[e[dice() % n]] = dice() % 10 ? 1 : 2;
}
static void new2048(void) {
  memset(save.cells, 0, 16);
  save.score2048 = 0; save.won = save.keep = 0; lost_ = won_ = false;
  add_tile(); add_tile();
  from_save();
}
static bool can_move(void) {
  for (int i = 0; i < 16; i++) {
    if (!save.cells[i]) return true;
    if (i % 4 < 3 && save.cells[i] == save.cells[i + 1]) return true;
    if (i < 12 && save.cells[i] == save.cells[i + 4]) return true;
  }
  return false;
}
static void settle(void) {                     // the slide is done: merged tiles pop, a new one appears
  u8 was[16];
  put();
  memcpy(was, save.cells, 16);
  bool pop[16];
  for (int i = 0; i < 16; i++) { int k = at[i / 4][i % 4]; pop[i] = k >= 0 && tile[k].pop == 0; }
  add_tile();
  from_save();
  for (int i = 0; i < 16; i++) { int k = at[i / 4][i % 4]; if (k < 0) continue; if (pop[i]) { tile[k].pop = 0; if (tile[k].v == 2048 && !save.won) { save.won = 1; won_ = true; sfx(S_WIN); } } if (!was[i]) tile[k].born = 0; }
  if (!can_move()) { lost_ = true; sfx(S_LOSE); save_write(); }
}
static void shove(int dr, int dc) {
  if (slide < 1) { slide = 1; settle(); }
  bool moved = false, merged[4][4] = {{0}};
  int gained = 0;
  for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) {
    int r = dr == 1 ? 3 - a : a, c = dc == 1 ? 3 - b : b, k = at[r][c];
    if (k < 0) continue;
    int pr = r, pc = c;
    while (pr + dr >= 0 && pr + dr < 4 && pc + dc >= 0 && pc + dc < 4 && at[pr + dr][pc + dc] < 0) { pr += dr; pc += dc; }
    int nr = pr + dr, nc = pc + dc;
    bool in = nr >= 0 && nr < 4 && nc >= 0 && nc < 4;
    at[r][c] = -1;
    if (in && !merged[nr][nc] && tile[at[nr][nc]].v == tile[k].v) {
      merged[nr][nc] = true; tile[k].dying = true; pr = nr; pc = nc; moved = true;
    } else { at[pr][pc] = k; if (pr != r || pc != c) moved = true; }
    tile[k].fx = c; tile[k].fy = r; tile[k].x = pc; tile[k].y = pr;
  }
  if (!moved) return;
  for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (merged[r][c]) { Tile *t = &tile[at[r][c]]; t->v *= 2; t->pop = 0; gained += t->v; }
  save.score2048 += gained;
  if (save.score2048 > save.best2048) save.best2048 = save.score2048;
  sfx(gained ? S_MERGE : S_TICK);
  slide = 0;
}
static void tile_look(int v, Col *bg, Col *fg, float *f) {
  static const Col c[12] = {0, 0xd9d3ffff, 0xbfb5ffff, 0x9f8cffff, 0x7f6bffff, 0x5b8cffff, 0x3ec7ffff, 0x5be37aff, 0xb8e34aff, 0xffd23fff, 0xff9f43ff, 0xff5d73ff};
  static const float fs[7] = {0, .5f, .48f, .4f, .32f, .26f, .22f};
  int k = 0, d = 1;
  for (int x = v; x > 1; x >>= 1) k++;
  for (int x = v; x > 9; x /= 10) d++;
  *bg = k < 12 ? c[k] : 0xc56cffff;
  *fg = (k >= 3 && k <= 5) || k >= 11 ? WHITE : 0x1a1205ff;
  *f = fs[d > 6 ? 6 : d];
}
void g2048_scene(void) {
  if (!open2) {
    open2 = true; lost_ = won_ = false;
    bool some = false;
    for (int i = 0; i < 16; i++) some |= save.cells[i] != 0;
    if (some) { from_save(); lost_ = !can_move(); won_ = save.won && !save.keep && !lost_; } else new2048();
  }
  bool play = !lost_ && !won_;
  ui_nav(!play);
  if (play) {
    u32 d = any.down;
    // or hold A and flick
    static int grab = -1;
    static float gx, gy;
    for (int i = 0; i < 4; i++) if (pads[i].ptr && pads[i].down & B_A) { grab = i; gx = pads[i].x; gy = pads[i].y; }
    if (grab >= 0) {
      float dx = pads[grab].x - gx, dy = pads[grab].y - gy;
      if (!(pads[grab].held & B_A)) grab = -1;
      else if (fabsf(dx) > 55 || fabsf(dy) > 55) { d |= fabsf(dx) > fabsf(dy) ? (dx > 0 ? B_RIGHT : B_LEFT) : dy > 0 ? B_DOWN : B_UP; grab = -1; }
    }
    if (d & B_LEFT) shove(0, -1); else if (d & B_RIGHT) shove(0, 1); else if (d & B_UP) shove(-1, 0); else if (d & B_DOWN) shove(1, 0);
  }
  if (slide < 1 && (slide += 1 / 6.6f) >= 1) { slide = 1; settle(); }

  rect(0, 0, gW, GH, P_BG);
  const float B = 352, gap = B * .028f, s = (B - gap * 5) / 4;
  float bx = gW / 2 - B / 2, by = 104;
  text(FL, 42, bx, 46, AL, P_TXT, "2048");
  for (int i = 0; i < 2; i++) {
    float x = bx + B - 84 - (1 - i) * 92;
    rrect(x - 1, 21, 86, 50, 11, P_EDGE, P_EDGE); rrect(x, 22, 84, 48, 10, P_PANEL, P_PANEL);
    text(FM, 11.5f, x + 42, 35, AC, P_MUTED, i ? "BEST" : "SCORE");
    textf(FM, 20, x + 42, 54, AC, P_TXT, "%d", (int)(i ? save.best2048 : save.score2048));
  }
  text(FS, 14.5f, bx, 88, AL, P_MUTED, "Join the numbers to reach 2048.");
  rrect(bx - 2, by - 2, B + 4, B + 4, 13, P_FRAME, P_FRAME);
  rrect(bx, by, B, B, 12, P_BOARD, P_BOARD);
  for (int i = 0; i < 16; i++) rrect(bx + gap + (i % 4) * (s + gap), by + gap + (i / 4) * (s + gap), s, s, 8, 0x171525ff, 0x171525ff);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < ntile; i++) {
    Tile *t = &tile[i];
    if (t->dying != !pass) continue;             // the ones about to go slide underneath
    float e = slide < .5f ? 2 * slide * slide : 1 - 2 * (1 - slide) * (1 - slide);
    float x = bx + gap + (t->fx + (t->x - t->fx) * e) * (s + gap) + s / 2, y = by + gap + (t->fy + (t->y - t->fy) * e) * (s + gap) + s / 2;
    Col bg, fg;
    float f, k = 1;
    int v = slide < 1 && t->pop == 0 ? t->v / 2 : t->v;
    if (slide >= 1) {
      if (t->born < 1) { k = t->born; t->born += .1f; }
      else if (t->pop < 1) { k = 1 + .18f * sinf(t->pop * 3.1416f); t->pop += .1f; }
    }
    tile_look(v, &bg, &fg, &f);
    gfx_push(x, y, k, 1);
    rrect(-s / 2, -s / 2, s, s, 8, bg, bg);
    textf(FL, s * f * 1.12f, 0, -1, AC, fg, "%d", v);
    gfx_pop();
  }
  float sx = bx + B + 26;
  if (pbtn(sx, by, 130, 40, "New game", false)) new2048();
  if (pbtn(sx, by + 52, 130, 40, "Exit", true) || any.down & B_HOME) { leave_to_shop(); open2 = false; }
  text(FS, 14, gW / 2, 467, AC, P_MUTED, "+Control Pad to slide, or hold A and flick");
  if (!play) {
    float cx = gW / 2, cy = by + B / 2;
    rrect(bx, by, B, B, 10, 0x0b0918d9, 0x0b0918d9);
    text(FL, 32, cx, cy - 56, AC, P_TXT, won_ ? "You made 2048!" : "Game over");
    if (won_) text(FS, 16, cx, cy - 18, AC, P_MUTED, "Keep going for a bigger tile, or start fresh."); else textf(FS, 16, cx, cy - 18, AC, P_MUTED, "You scored %d.", (int)save.score2048);
    if (won_) {
      if (pbtn(cx - 146, cy + 8, 140, 44, "Keep going", true)) { won_ = false; save.keep = 1; }
      if (pbtn(cx + 6, cy + 8, 140, 44, "New game", false)) new2048();
    } else if (pbtn(cx - 70, cy + 8, 140, 44, "Try again", false)) new2048();
  }
}
