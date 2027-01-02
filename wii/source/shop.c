// The channel itself: shelves of games, each game's own page, and the account and settings page.
#include "shop.h"
#include "online.h"
#include "live.h"
#include "account.h"
#include "audio.h"
#include "board.h"
#include "catalog.h"
#include "desk.h"
#include "save.h"
#include "update.h"
#include <math.h>
#include <ogcsys.h>
#include <stdio.h>
#include <string.h>

// ---------- the shelves ----------
static float TW = 142, TH = 80;             // a game's picture
#define BOARD 30
#define MAXROWS 24
static Tex thumbs[64];
static struct { int first, n, shelf; float y; } row[MAXROWS];
static int nrows, chosen = -1;
static float scroll, target, bottom;
static struct { float x, y, w, t; } fly;            // the picked game's picture, on its way to its page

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
  for (int i = 0; i < ngames; i++) tex_load(&thumbs[i], unz(games[i].thumb), 256, 144, T_RGB565);
  bottom = y - 340;
}

static int last = -1;                          // the game whose page was open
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
    if (hot && g == last) ui_first();
    if (hot) c = ui_hot(x - 4, y - 8, TW + 8, TH + 8 + BOARD, &glow, NULL);
    vgrad(x - 2, y + TH - 7, TW + 10, 7, 0x40505c00, 0x40505c38);             // its shadow on the board
    float k = 1 + .06f * glow;
    gfx_push(x + TW / 2, ty + TH / 2 - 4 * glow, k, 1);
    ui_tile(-TW / 2, -TH / 2, TW, TH, &thumbs[g], glow, games[g].play ? 0 : 0xedeff07c);
    int on = online_in(games[g].id);
    if (on) { char b[8]; sprintf(b, "%d", on); float pw = text_w(FM, 13, b) + 24; rrect(TW / 2 - pw - 5, -TH / 2 + 5, pw, 19, 9, 0xffffffe8, 0xffffffe8); circle(TW / 2 - pw + 5, -TH / 2 + 14.5f, 4, 0x35c46aff); text(FM, 13, TW / 2 - pw + 13, -TH / 2 + 14.5f, AL, 0x4d5862ff, b); }
    if (!games[g].play) {
      rrect(-46, TH / 2 - 25, 92, 19, 9, 0xffffffe0, 0xffffffe0);
      text(FM, 12.5f, 0, TH / 2 - 15.5f, AC, INK2, "Coming soon");
    }
    gfx_pop();
    if (c) { sfx(S_FOUND); chosen = g; fly.x = x; fly.y = ty; fly.w = TW; fly.t = 0; }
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
    ui_scrolled(s);
    gClip1 = 394;                            // what the bar at the bottom covers can't be pressed
    draw_shelf(r, y, hot && y > 20 && y < 380);
    gClip1 = GH;
  }
  ui_scrolled(0);
  if (s < 90) {
    ui_logo(34, 22 - s, 44);
    text(FL, 34, 92, 45 - s, AL, INK, "The Arcade");
    if (signed_in()) textf(FM, 17, gW - 40, (online_total() > 0 ? 34 : 46) - s, AR, INK2, "Hi, %s!", save.name);
    if (online_total() > 0) online_badge(gW - 40, (signed_in() ? 58 : 46) - s, AR, 16, online_total(), "online");
  }
}

static void game_scene(void);
static bool leave;
void shop_leave(void) { leave = true; }
static void leaving(void) {                    // the HOME Menu, or news of an update
  if (!leave) { update_window(); return; }
  int b = ui_dialog("HOME Menu", gIsChannel ? "Go back to the Wii Menu?" : "Leave The Arcade?", gIsChannel ? "Wii Menu" : "Leave", "Stay here", NULL);
  if (b == 0) gQuit = true;
  if (b == 1) leave = false;
}
void shop_home(void) {
  static float ready;
  if (ready != gW) { layout(); ready = gW; }
  music(save.music);
  bool upd = update_showing();
  if (gDesk) {
    fly.w = 0;
    int g = desk_home(thumbs, leave || upd, &fly.x, &fly.y, &fly.w);
    if (g >= 0) { chosen = g; fly.t = 0; scene_go(game_scene); }
    if (!upd && any.down & B_HOME) { leave = !leave; sfx(S_CLICK); }
    leaving();
    return;
  }
  ui_block(leave || upd);
  // the D-pad turns the shelves when the hand reaches the end of the screen
  for (int i = 0; i < 4; i++) {
    Pad *p = &pads[i];
    if (!p->repeat || leave || upd) continue;
    if (p->ir || !p->ptr || !(p->repeat & (B_UP | B_DOWN))) { if (p->ir) { if (p->repeat & B_DOWN) target += 60; if (p->repeat & B_UP) target -= 60; } continue; }
    if (p->repeat & B_DOWN && p->y > 250 && p->y < 372 && target < bottom - 1) { target += TH + BOARD + 18; p->repeat &= ~B_DOWN; }
    if (p->repeat & B_UP && p->y < 190 && target > 1) { target -= TH + BOARD + 18; p->repeat &= ~B_UP; }
  }
  // holding B and moving the hand pulls the shelves
  static int grab = -1;
  static float gy, gs;
  for (int i = 0; i < 4 && !leave && !upd; i++) if (pads[i].ir && pads[i].down & B_B) { grab = i; gy = pads[i].y; gs = target; }
  if (grab >= 0) { if (pads[grab].held & B_B && pads[grab].ir) target = gs - (pads[grab].y - gy) * 1.6f; else grab = -1; }
  if (any.repeat & B_PLUS) target += 200;
  if (any.repeat & B_MINUS) target -= 200;
  if (target > bottom) target = bottom;
  if (target < 0) target = 0;
  scroll += (target - scroll) * (save.still ? 1 : .22f);

  draw_case(scroll, grab < 0);
  ui_footer();
  ui_up_down(36, 438, true, target > 1, &target, 9);
  ui_up_down(gW - 36, 438, false, target < bottom - 1, &target, 9);
  static const char *const names[4] = {NULL, "Settings", "Social", "Chat"};
  float bw = (gW - 132 - 30) / 4;
  int hit = -1;
  for (int i = 0; i < 4; i++) if (ui_button(66 + i * (bw + 10), 415, bw, 46, i ? names[i] : gIsChannel ? "Wii Menu" : "Leave", BT_WHITE)) hit = i;
  if (hit == 1) account_scene_from(shop_home);
  if (hit == 2) scene_go(social_scene);
  if (hit == 3) scene_go(chat_scene);
  social_badge(66 + 2 * (bw + 10) + bw - 6, 419);
  if (chosen >= 0) { scene_go(game_scene); }
  if (!upd && (any.down & B_HOME || hit == 0)) { leave = !leave; sfx(S_CLICK); }
  leaving();
}

// ---------- a game's page ----------
static void game_scene(void) {
  static int shown = -1, tab;
  static float pos, max;
  if (chosen >= 0 && chosen != shown) { shown = chosen; tab = 0; pos = max = 0; }
  else if (chosen >= 0) { tab = 0; pos = max = 0; }
  chosen = -1;
  last = shown;
  const GameInfo *g = &games[shown];
  ui_background();
  float cw = gW > 700 ? 330 : 236, ch = cw * 9 / 16, cx = 44, cy = 92;
  float px = cx + cw + 34, pw = gW - 40 - px;
  text(FL, 32, 44, 42, AL, INK, g->title);
  rect(40, 68, gW - 80, 2, RULE);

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
    y += ui_big(24) * text_wrap(FS, ui_big(18), x, y, w, ui_big(24), 30, INK, g->about);
    if (!g->play) { y += 12; y += 22 * text_wrap(FS, 16, x, y, w, 22, 4, INK2, "This one isn't on the Wii yet. You can play it on The Arcade's website."); }
  } else if (tab == 1) {
    for (int i = 0; i < 6 && g->keys[i].key; i++) { text_fit(FM, 18, x, y, 86, AL, INK, g->keys[i].key); y += 27 * text_wrap(FS, 17, x + 92, y, w - 92, 22, 3, INK, g->keys[i].does); y += 6; }
  } else for (int i = 0, n = game_nnews(g); i < n; i++) {
    const News now_ = game_news(g, i), *u = &now_;
    if (i) { rect(x, y - 8, w, 1, RULE); y += 12; }
    text(FS, 14, x, y, AL, INK2, u->date); y += 22;
    y += 23 * text_wrap(FM, 18, x, y, w, 23, 4, INK, u->title);
    y += 2;
    y += ui_big(21) * text_wrap(FS, ui_big(16), x, y, w, ui_big(21), 40, INK, u->text) + 12;
  }
  if (!game_nnews(g) && tab == 2) text(FS, 17, x, y, AL, INK2, "No updates yet.");
  gfx_clip(0, GH);
  max = y + pos - y1 + 6;
  if (max < 0) max = 0;
  float want = pos;
  if (max > 0) { ui_up_down(px + pw - 24, y0 + 28, true, pos > 0, &want, 7); ui_up_down(px + pw - 24, y1 - 28, false, pos < max, &want, 7); }
  for (int i = 0; i < 4; i++) if (pads[i].ir) { if (pads[i].held & B_DOWN) want += 7; if (pads[i].held & B_UP) want -= 7; }
  if (any.repeat & B_PLUS) want += 120;
  if (any.repeat & B_MINUS) want -= 120;
  pos = want < 0 ? 0 : want > max ? max : want;

  // its picture flies over from the shelf
  if (fly.t < 1) fly.t += save.still ? 1 : .07f;
  float t = fly.t > 1 ? 1 : fly.t;
  t = 1 - (1 - t) * (1 - t) * (1 - t);
  ui_tile(fly.x + (cx - fly.x) * t, fly.y + (cy - fly.y) * t, fly.w + (cw - fly.w) * t, fly.w * 9 / 16 + (ch - fly.w * 9 / 16) * t, &thumbs[shown], 0, 0);
  textf(FS, 17, cx + 2, cy + ch + 28, AL, INK2, "%s", g->category);
  if (online_in(g->id)) online_badge(cx + 2, cy + ch + 54, AL, 16, online_in(g->id), "playing now");
  if (g->play == chess_scene && elo.known) textf(FM, 17, cx + cw, cy + ch + 28, AR, INK, "Your Elo: %d", (int)(elo.r + .5));

  ui_footer();
  if (ui_button(gW / 2 - 254, 414, 236, 48, "Back", BT_WHITE) || any.down & B_B) { sfx(S_BACK); scene_go(shop_home); }
  if (g->play) ui_first();
  if (ui_button(gW / 2 + 18, 414, 236, 48, g->play ? "Play" : "Coming soon", !g->play ? BT_OFF : gDesk ? BT_BLUE : BT_WHITE)) { music(false); scene_go(g->play); }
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
  ui_header("Settings");
  bool busy = step == 3 && acc_state == AC_BUSY, upd = update_showing();
  static float pos, to;
  static const char *const sizes[3] = {"Normal", "Small", "Big"};
  const struct { const char *name, *what; u8 *v; bool no; } row[] = {      // no: the setting is kept as "off", so 0 means on
    {"Force desktop UI", "The website's desktop look, made simpler for the TV", &save.desk, false},
    {"Music", "The tune in the menus", &save.music, false},
    {"Sound effects", "Clicks, moves and wins", &save.sound, false},
    {"Bigger text", "In chats, comments and descriptions", &save.big, false},
    {"Pointer size", "The hand on the screen", &save.ptr, false},
    {"Animations", "Fading and sliding in the menus", &save.still, true},
    {"Rumble", "A little shake when you point at something", &save.no_rumble, true},
    {"Filter swear words", "Stars them out in the chats and on Social", &save.filter, false},
    {"Look for updates", "Each time The Arcade starts", &save.no_updates, true}};
  const int n = sizeof row / sizeof *row;
  float x = gW > 700 ? gW / 2 - 320 : 40, w = gW > 700 ? 640 : gW - 92, y0 = 72, y1 = 396, h = 62, top = y0 + 14 - pos;
  ui_block(step == 3 || upd);
  gfx_clip(y0, y1);
  ui_scrolled(pos);
  ui_panel(x, top, w, 78, 14);
  text(FM, 19, x + 20, top + 24, AL, INK, "Arcade account");
  if (signed_in()) textf(FS, 16, x + 20, top + 52, AL, INK2, "Signed in as %s", save.name);
  else text_wrap(FS, 15, x + 20, top + 48, w - 190, 19, 2, INK2, "Sign in to play online, chat and use Social.");
  bool in = top + 40 > y0;
  ui_block(step == 3 || upd || !in);
  if (ui_button(x + w - 148, top + 18, 130, 42, signed_in() ? "Sign out" : "Sign in", signed_in() ? BT_WHITE : BT_BLUE)) {
    if (signed_in()) account_logout(); else { step = 1; name[0] = 0; kb_open("Your Arcade username", "", 16, KB_NAME); }
  }
  top += 94;
  ui_panel(x, top, w, n * h, 14);
  for (int i = 0; i < n; i++) {
    float y = top + i * h;
    bool size = row[i].v == &save.ptr, on = size ? *row[i].v != 0 : (*row[i].v != 0) != row[i].no;
    if (i) rect(x + 18, y, w - 36, 1, RULE);
    text(FM, 18, x + 20, y + 22, AL, INK, row[i].name);
    text_fit(FS, 14.5f, x + 20, y + 44, w - 170, AL, INK2, row[i].what);
    ui_block(step == 3 || upd || y + h / 2 < y0 || y + h / 2 > y1);
    if (ui_button(x + w - 128, y + 11, 110, 40, size ? sizes[save.ptr % 3] : on ? "On" : "Off", on ? BT_BLUE : BT_WHITE)) {
      *row[i].v = size ? (*row[i].v + 1) % 3 : !*row[i].v;
      if (row[i].v == &save.music) music(save.music);
      save_write();
    }
  }
  top += n * h + 16;
  // about
  int ready = 0;
  for (int i = 0; i < ngames; i++) ready += games[i].play != NULL;
  char num[40], con[60];
  snprintf(num, sizeof num, "%d to play, %d coming", ready, ngames - ready);
  snprintf(con, sizeof con, "%s, %s, IOS%d", gIsChannel ? "Wii channel" : "Homebrew app", gW > 700 ? "widescreen" : "4:3", (int)IOS_GetVersion());
  const char *const facts[][2] = {{"Games", num}, {"Online", "Plays with the website and other Wiis"}, {"Running as", con}};
  const float about = 222;
  ui_panel(x, top, w, about, 14);
  ui_logo(x + 20, top + 18, 48);
  text(FM, 21, x + 82, top + 31, AL, INK, "The Arcade for Wii");
  text(FS, 16, x + 82, top + 55, AL, INK2, app_version);
  for (int i = 0; i < 3; i++) {
    float y = top + 82 + i * 30;
    rect(x + 18, y, w - 36, 1, RULE);
    text(FM, 15, x + 20, y + 16, AL, INK, facts[i][0]);
    text_fit(FS, 15, x + 130, y + 16, w - 150, AL, INK2, facts[i][1]);
  }
  rect(x + 18, top + 172, w - 36, 1, RULE);
  text_wrap(FS, 14.5f, x + 20, top + 187, w - 40, 19, 2, INK2, "A free arcade of games you can play anywhere, with the same account, chat and friends on every screen.");
  float max = 14 + 94 + n * h + 16 + about + 14 - (y1 - y0);
  ui_block(step == 3 || upd);
  ui_scrolled(0);
  gfx_clip(0, GH);
  for (int i = 0; i < 4 && step != 3 && !upd; i++) {
    Pad *p = &pads[i];
    if (p->ir) { if (p->held & B_DOWN) to += 9; if (p->held & B_UP) to -= 9; }
    else if (p->ptr && p->y > y0 && p->y < y1) {     // the +Control Pad scrolls once the hand is near the edge
      if (p->repeat & B_DOWN && p->y > 250 && to < max - 1) { to += h; p->repeat &= ~B_DOWN; }
      if (p->repeat & B_UP && p->y < 200 && to > 1) { to -= h; p->repeat &= ~B_UP; }
    }
  }
  if (any.repeat & B_PLUS) to += 200;
  if (any.repeat & B_MINUS) to -= 200;
  ui_up_down(gW - 24, y0 + 24, true, pos > 1, &to, 9); ui_up_down(gW - 24, y1 - 24, false, pos < max - 1, &to, 9);
  to = to > max ? max : to < 0 ? 0 : to;
  pos += (to - pos) * (save.still ? 1 : .25f);
  ui_footer();
  if (ui_button(gW / 2 + 18, 414, 236, 48, "Check for updates", BT_WHITE)) update_check(true);
  if (ui_button(gW / 2 - 254, 414, 236, 48, "Back", BT_WHITE) || (step != 3 && !upd && any.down & B_B)) { sfx(S_BACK); scene_go(back_to); }
  if (upd) update_window();
  else if (busy) { ui_dialog("Signing in", "", NULL, NULL, NULL); ui_spinner(gW / 2, GH / 2 + 32, 24, SKY); }
  else if (step == 3) {
    if (acc_state == AC_OK) { sfx(S_WIN); step = 0; if (back_to != shop_home) scene_go(back_to); }
    else if (ui_dialog("Couldn't sign in", acc_error, "OK", NULL, NULL) == 0) step = 0;
  }
}
void account_scene_from(Scene b) { back_to = b; scene_go(account_scene); }

// ---------- the desktop look's menu ----------
static int page_of(Scene s) { return s == shop_home || s == game_scene ? 0 : s == chat_scene ? 1 : s == social_scene ? social_where() ? 2 : 3 : s == account_scene ? 4 : -1; }
float menu_width(Scene s) { return !gDesk || page_of(s) < 0 ? 0 : gW > 700 ? 84 : 64; }
void menu_draw(Scene now, float w) { desk_menu(page_of(now), w); }
