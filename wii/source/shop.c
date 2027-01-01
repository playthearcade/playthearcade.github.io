// The channel itself: shelves of games, each game's own page, and the account and settings page.
#include "shop.h"
#include "account.h"
#include "audio.h"
#include "board.h"
#include "catalog.h"
#include "save.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// ---------- the shelves ----------
static float TW = 142, TH = 80;             // a game's picture
#define BOARD 30
#define MAXROWS 24
static Tex thumbs[64];
static struct { int first, n, shelf; float y; } row[MAXROWS];
static int nrows, chosen = -1;
static float scroll, target, bottom;
static struct { float x, y, t; } fly;             // the picked game's picture, on its way to its page

static void layout(void) {
  int per = gW > 700 ? 5 : 4;
  if (per == 4) { TW = 126; TH = 71; }
  float y = 84;
  nrows = 0;
  for (int i = 0; i < ngames;) {
    int s = games[i].shelf, n = 0;
    while (n < per && i + n < ngames && games[i + n].shelf == s) n++;
    bool top = !nrows || row[nrows - 1].shelf != s;
    y += top ? 44 : 18;
    row[nrows].first = i; row[nrows].n = n; row[nrows].shelf = top ? s : s; row[nrows].y = y;
    nrows++;
    y += TH + BOARD;
    i += n;
  }
  for (int i = 0; i < ngames; i++) tex_load(&thumbs[i], games[i].thumb, 256, 144, T_RGB565);
  bottom = y - 340;
}

// the Wii Menu's bar: high at both ends, lower in the middle
static float bar_top(float x) {
  float d = fabsf(x - gW / 2) / (gW / 2), t = (d - .42f) / .22f;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  return 418 - 40 * t * t * (3 - 2 * t);
}
static void bar(void) {
  for (float x = 0; x < gW; x += 6) {
    float a = bar_top(x), b = bar_top(x + 6);
    slab(x, x + 6, a - 7, b - 7, 480, 0x40505c00, 0x40505c60);
    slab(x, x + 6, a, b, 480, 0xdfe3e5ff, 0xc6cbceff);
    GX_Flush();
  }
  for (float x = 0; x < gW; x += 6) {
    float a = bar_top(x), b = bar_top(x + 6);
    tri(x, a - 2, x + 6, b - 2, x, a + 2, SKY); tri(x + 6, b - 2, x + 6, b + 2, x, a + 2, SKY);
  }
}
static void clock_face(void) {
  time_t t = time(NULL);
  struct tm *m = localtime(&t);
  char b[48];
  int h = m->tm_hour % 12 ? m->tm_hour % 12 : 12;
  snprintf(b, sizeof b, "%d%c%02d %s", h, t & 1 ? ':' : ' ', m->tm_min, m->tm_hour < 12 ? "AM" : "PM");
  // the colon blinks without the rest moving
  char w[48];
  snprintf(w, sizeof w, "%d:%02d %s", h, m->tm_min, m->tm_hour < 12 ? "AM" : "PM");
  float tw = text_w(FM, 28, w), x = gW / 2 - tw / 2;
  char hh[4];
  snprintf(hh, sizeof hh, "%d", h);
  text(FM, 28, x, 438, AL, 0x8b959bff, hh);
  x += text_w(FM, 28, hh);
  if (t & 1) text(FM, 28, x, 438, AL, 0x8b959bff, ":");
  text(FM, 28, x + text_w(FM, 28, ":"), 438, AL, 0x8b959bff, w + strlen(hh) + 1);
  strftime(b, sizeof b, "%a %d/%m", m);
  text(FM, 17, gW / 2, 463, AC, 0x8b959bff, b);
}
static void bubble(float x, float y, Col c) {       // a speech bubble, for the chat
  rrect(x - 15, y - 13, 30, 21, 7, c, c);
  tri(x - 8, y + 6, x + 2, y + 6, x - 9, y + 15, c);
  for (int i = -1; i <= 1; i++) circle(x + i * 8, y - 2.5f, 2.3f, WHITE);
}

static void draw_shelf(int r, float y, bool hot) {
  int per = gW > 700 ? 5 : 4;
  float x0 = 32, x1 = gW - 32, cell = (x1 - x0 - 24) / per;
  // the alcove behind the games, then the board they stand on
  vgrad(x0, y - 16, x1 - x0, TH + 16, 0xd3d8dbff, 0xe4e8eaff);
  vgrad(x0, y - 16, x1 - x0, 9, 0x40505c30, 0x40505c00);
  for (int i = 0; i < row[r].n; i++) {
    int g = row[r].first + i;
    float x = x0 + 12 + cell * i + (cell - TW) / 2, glow = 0, ty = y - 4;
    bool c = false;
    if (hot) c = ui_hot(x - 4, y - 8, TW + 8, TH + 8 + BOARD, &glow, NULL);
    vgrad(x - 2, y + TH - 7, TW + 10, 7, 0x40505c00, 0x40505c38);             // its shadow on the board
    float k = 1 + .06f * glow;
    gfx_push(x + TW / 2, ty + TH / 2 - 4 * glow, k, 1);
    ui_tile(-TW / 2, -TH / 2, TW, TH, &thumbs[g], glow, games[g].play ? 0 : 0xedeff07c);
    if (!games[g].play) {
      rrect(-46, TH / 2 - 25, 92, 19, 9, 0xffffffe0, 0xffffffe0);
      text(FM, 12.5f, 0, TH / 2 - 15.5f, AC, INK2, "Coming soon");
    }
    gfx_pop();
    if (c) { sfx(S_FOUND); chosen = g; fly.x = x; fly.y = ty; fly.t = 0; }
  }
  float by = y + TH;
  rect(x0, y - 16, 2, TH + 16, 0xb9c1c6ff); rect(x1 - 2, y - 16, 2, TH + 16, 0xb9c1c6ff);
  vgrad(x0, by, x1 - x0, 4, 0xffffffff, 0xeef1f3ff);
  vgrad(x0 - 14, by + 4, x1 - x0 + 28, BOARD - 6, WHITE, 0xe3e8eaff);
  rect(x0 - 14, by + BOARD - 2, x1 - x0 + 28, 2, 0xaab3b8ff);
  for (int i = 0; i < row[r].n; i++) {
    const char *t = games[row[r].first + i].title;
    float px = 15, w = text_w(FM, px, t);
    if (w > cell - 8) px *= (cell - 8) / w;
    text(FM, px, x0 + 12 + cell * (i + .5f), by + 16, AC, INK, t);
  }
}
static void draw_case(float s, bool hot) {
  ui_background();
  float end = row[nrows - 1].y + TH + BOARD - s;
  // the bookcase itself: one white piece of furniture, with the shelves set back into it
  float top = 82 - s, foot = end + 16;
  if (top < 480) {
    ui_shadow(16, top, gW - 32, (foot > 500 ? 500 : foot) - top, 8);
    rrect(16, top, gW - 32, (foot > 500 ? 500 : foot) - top, 8, 0xb9c1c6ff, 0xb9c1c6ff);
    rrect(18, top + 2, gW - 36, (foot > 500 ? 500 : foot) - top - 4, 7, 0xf8fafbff, 0xf8fafbff);
  }
  for (int r = 0; r < nrows; r++) {
    float y = row[r].y - s;
    if (y > 500 || y < -170) continue;
    if (!r || row[r].shelf != row[r - 1].shelf) text(FM, 19, 42, y - 29, AL, INK, shelf_names[row[r].shelf]);
    draw_shelf(r, y, hot && y > 20 && y < 380);
  }
  if (s < 90) {
    ui_logo(34, 22 - s, 44);
    text(FL, 34, 92, 45 - s, AL, INK, "The Arcade");
    if (signed_in()) textf(FM, 17, gW - 40, 46 - s, AR, INK2, "Hi, %s!", save.name);
  }
}

static void game_scene(void);
void shop_home(void) {
  static bool ready, leave;
  if (!ready) { layout(); ready = true; }
  music(save.music);
  ui_block(leave);
  // the D-pad turns the shelves when the hand reaches the end of the screen
  for (int i = 0; i < 4; i++) {
    Pad *p = &pads[i];
    if (!p->repeat || leave) continue;
    if (p->ir || !p->ptr || !(p->repeat & (B_UP | B_DOWN))) { if (p->ir) { if (p->repeat & B_DOWN) target += 60; if (p->repeat & B_UP) target -= 60; } continue; }
    if (p->repeat & B_DOWN && p->y > 250 && p->y < 372 && target < bottom - 1) { target += TH + BOARD + 18; p->repeat &= ~B_DOWN; }
    if (p->repeat & B_UP && p->y < 190 && target > 1) { target -= TH + BOARD + 18; p->repeat &= ~B_UP; }
  }
  // holding B and moving the hand pulls the shelves
  static int grab = -1;
  static float gy, gs;
  for (int i = 0; i < 4 && !leave; i++) if (pads[i].ir && pads[i].down & B_B) { grab = i; gy = pads[i].y; gs = target; }
  if (grab >= 0) { if (pads[grab].held & B_B && pads[grab].ir) target = gs - (pads[grab].y - gy) * 1.6f; else grab = -1; }
  if (any.repeat & B_PLUS) target += 200;
  if (any.repeat & B_MINUS) target -= 200;
  if (target > bottom) target = bottom;
  if (target < 0) target = 0;
  scroll += (target - scroll) * .22f;

  draw_case(scroll, grab < 0);
  bar();
  clock_face();
  float g;
  if (ui_round(66, 430, 32, &g)) account_scene_from(shop_home);
  ui_logo(46, 410, 40);
  if (ui_round(gW - 66, 430, 32, &g)) scene_go(chat_scene);
  bubble(gW - 66, 431, lerpc(0x8b959bff, SKY, .35f + .65f * g));
  if (target > 1) { if (ui_round(gW - 132, 448, 17, &g)) target -= 2 * (TH + BOARD + 18); tri(gW - 139, 452, gW - 125, 452, gW - 132, 442, lerpc(0x8b959bff, SKY, g)); }
  if (target < bottom - 1) { if (ui_round(132, 448, 17, &g)) target += 2 * (TH + BOARD + 18); tri(125, 444, 139, 444, 132, 454, lerpc(0x8b959bff, SKY, g)); }
  if (chosen >= 0) { scene_go(game_scene); }
  if (any.down & B_HOME) { leave = !leave; sfx(S_CLICK); }
  if (leave) {
    int b = ui_dialog("HOME Menu", gIsChannel ? "Go back to the Wii Menu?" : "Leave The Arcade?", gIsChannel ? "Wii Menu" : "Leave", "Stay here", NULL);
    if (b == 0) gQuit = true;
    if (b == 1) leave = false;
  }
}

// ---------- a game's page ----------
static void arrow(float x, float y, bool up, bool on, float *pos, float step) {
  float g = 0;
  gfx_push(0, 0, 1, on ? 1 : .35f);
  if (on) { ui_round(x, y, 17, &g); int m = ui_over(x - 17, y - 17, 34, 34); for (int i = 0; i < 4; i++) if (m >> i & 1 && pads[i].held & B_A) *pos += up ? -step : step; }
  else { circle(x, y, 17, LINE); circle(x, y, 14, WHITE); }
  if (up) tri(x - 7, y + 4, x + 7, y + 4, x, y - 6, lerpc(0x8b959bff, SKY, g)); else tri(x - 7, y - 4, x + 7, y - 4, x, y + 6, lerpc(0x8b959bff, SKY, g));
  gfx_pop();
}
static void game_scene(void) {
  static int shown = -1, tab;
  static float pos, max;
  if (chosen >= 0 && chosen != shown) { shown = chosen; tab = 0; pos = max = 0; }
  else if (chosen >= 0) { tab = 0; pos = max = 0; }
  chosen = -1;
  const GameInfo *g = &games[shown];
  ui_background();
  float cw = gW > 700 ? 330 : 236, ch = cw * 9 / 16, cx = 44, cy = 92;
  float px = cx + cw + 34, pw = gW - 40 - px;
  text(FL, 32, 44, 42, AL, INK, g->title);
  rect(40, 68, gW - 80, 2, 0xc9d0d4ff);

  // about, controls, updates
  static const char *const names[3] = {"About", "Controls", "Updates"};
  int order[3] = {0, 2, 1}, n = g->keys[0].key ? 3 : 2;
  float bw = (pw - 10 * (n - 1)) / n;
  for (int i = 0; i < n; i++) if (ui_button(px + i * (bw + 10), 86, bw, 36, names[order[i]], tab == order[i] ? BT_BLUE : BT_WHITE)) { tab = order[i]; pos = 0; }
  float y0 = 136, y1 = 378;
  ui_panel(px, y0, pw, y1 - y0, 14);
  gfx_clip(y0 + 6, y1 - 6);
  float x = px + 18, w = pw - 62, y = y0 + 26 - pos;
  if (tab == 0) {
    y += 24 * text_wrap(FS, 18, x, y, w, 24, 30, INK, g->about);
    if (!g->play) { y += 12; y += 22 * text_wrap(FS, 16, x, y, w, 22, 4, INK2, "This one isn't on the Wii yet. You can play it on The Arcade's website."); }
  } else if (tab == 1) {
    for (int i = 0; i < 6 && g->keys[i].key; i++) { text(FM, 18, x, y, AL, INK, g->keys[i].key); y += 27 * text_wrap(FS, 17, x + 92, y, w - 92, 22, 3, INK, g->keys[i].does); y += 6; }
  } else for (int i = 0; i < g->nnews; i++) {
    const News *u = &news[g->news + i];
    if (i) { rect(x, y - 8, w, 1, 0xd5dadeff); y += 12; }
    text(FS, 14, x, y, AL, INK2, u->date); y += 22;
    y += 23 * text_wrap(FM, 18, x, y, w, 23, 4, INK, u->title);
    y += 2;
    y += 21 * text_wrap(FS, 16, x, y, w, 21, 40, INK, u->text) + 12;
  }
  if (!g->nnews && tab == 2) text(FS, 17, x, y, AL, INK2, "No updates yet.");
  gfx_clip(0, GH);
  max = y + pos - y1 + 6;
  if (max < 0) max = 0;
  float want = pos;
  if (max > 0) { arrow(px + pw - 24, y0 + 28, true, pos > 0, &want, 7); arrow(px + pw - 24, y1 - 28, false, pos < max, &want, 7); }
  for (int i = 0; i < 4; i++) if (pads[i].ir) { if (pads[i].held & B_DOWN) want += 7; if (pads[i].held & B_UP) want -= 7; }
  if (any.repeat & B_PLUS) want += 120;
  if (any.repeat & B_MINUS) want -= 120;
  pos = want < 0 ? 0 : want > max ? max : want;

  // its picture flies over from the shelf
  if (fly.t < 1) fly.t += .07f;
  float t = fly.t > 1 ? 1 : fly.t;
  t = 1 - (1 - t) * (1 - t) * (1 - t);
  ui_tile(fly.x + (cx - fly.x) * t, fly.y + (cy - fly.y) * t, TW + (cw - TW) * t, TH + (ch - TH) * t, &thumbs[shown], 0, 0);
  textf(FS, 17, cx + 2, cy + ch + 28, AL, INK2, "%s", g->category);
  if (g->play == chess_scene && elo.known) textf(FM, 17, cx + cw, cy + ch + 28, AR, INK, "Your Elo: %d", (int)(elo.r + .5));

  ui_footer();
  if (ui_button(gW / 2 - 254, 414, 236, 48, "Back", BT_WHITE) || any.down & B_B) { sfx(S_BACK); scene_go(shop_home); }
  if (ui_button(gW / 2 + 18, 414, 236, 48, g->play ? "Play" : "Coming soon", g->play ? BT_WHITE : BT_OFF)) { music(false); scene_go(g->play); }
}

// ---------- account and settings ----------
static Scene back_to = shop_home;
static void account_scene(void) {
  static int step;                       // 1 typing the name, 2 the password, 3 waiting
  static char name[204];
  char pw[204];
  if (step == 1 || step == 2) {
    int k = kb_frame(step == 1 ? name : pw);
    if (k < 0) step = 0;
    else if (k > 0 && step == 1) { step = 2; kb_open("Your password", "", 60, KB_SECRET); }
    else if (k > 0) { account_login(name, pw); memset(pw, 0, sizeof pw); step = 3; }
    return;
  }
  ui_background();
  ui_header("Account and settings");
  float x = gW / 2 - 290, w = 580;
  bool busy = step == 3 && acc_state == AC_BUSY;
  ui_block(step == 3);
  ui_panel(x, 90, w, 118, 14);
  text(FM, 20, x + 22, 116, AL, INK, "Arcade account");
  if (signed_in()) {
    textf(FS, 18, x + 22, 148, AL, INK, "Signed in as %s", save.name);
    text(FS, 15, x + 22, 178, AL, INK2, "The same account as on the website.");
    if (ui_button(x + w - 178, 128, 156, 44, "Sign out", BT_WHITE)) account_logout();
  } else {
    text_wrap(FS, 17, x + 22, 146, w - 230, 23, 2, INK, "Sign in with your Arcade username and password to play online and chat.");
    if (ui_button(x + w - 178, 128, 156, 44, "Sign in", BT_WHITE)) { step = 1; name[0] = 0; kb_open("Your Arcade username", "", 16, KB_NAME); }
  }
  ui_panel(x, 226, w, 132, 14);
  text(FM, 20, x + 22, 260, AL, INK, "Music");
  text(FM, 20, x + 22, 322, AL, INK, "Sound effects");
  rect(x + 20, 291, w - 40, 1, 0xd5dadeff);
  if (ui_button(x + w - 138, 238, 116, 42, save.music ? "On" : "Off", save.music ? BT_BLUE : BT_WHITE)) { save.music = !save.music; music(save.music); save_write(); }
  if (ui_button(x + w - 138, 301, 116, 42, save.sound ? "On" : "Off", save.sound ? BT_BLUE : BT_WHITE)) { save.sound = !save.sound; save_write(); }
  ui_footer();
  if (ui_button(gW / 2 - 118, 414, 236, 48, "Back", BT_WHITE) || (step != 3 && any.down & B_B)) { sfx(S_BACK); scene_go(back_to); }
  if (busy) { ui_dialog("Signing in", "", NULL, NULL, NULL); ui_spinner(gW / 2, GH / 2 + 32, 24, SKY); }
  else if (step == 3) {
    if (acc_state == AC_OK) { sfx(S_WIN); step = 0; if (back_to != shop_home) scene_go(back_to); }
    else if (ui_dialog("Couldn't sign in", acc_error, "OK", NULL, NULL) == 0) step = 0;
  }
}
void account_scene_from(Scene b) { back_to = b; scene_go(account_scene); }
