// "Force desktop UI": a simpler version of the website on a computer. The menu is down the left on every page, and the
// Games page is the chosen game's picture and name over a row of all of them.
#include "desk.h"
#include "account.h"
#include "audio.h"
#include "catalog.h"
#include "net.h"
#include "online.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// ---------- the menu ----------
static void sign(int i, float x, float y, Col c, Col bg) {        // the little pictures
  if (i == 0) {                                // a controller
    rrect(x - 13, y - 8, 26, 17, 7, c, c); rrect(x - 11, y - 6, 22, 13, 5, bg, bg);
    rect(x - 8, y - .5f, 7, 2, c); rect(x - 5.5f, y - 3, 2, 7, c); circle(x + 4, y + 2, 1.6f, c); circle(x + 7.5f, y - 1, 1.6f, c);
  } else if (i == 1) {                         // a speech bubble
    circle(x, y, 11, c); tri(x - 11, y + 11, x - 9, y + 1, x - 1, y + 9, c); circle(x, y, 9, bg);
  } else if (i == 2) {                         // two people
    circle(x + 6, y - 4, 4.5f, c); circle(x + 6, y - 4, 2.7f, bg); rrect(x, y + 3, 14, 12, 6, c, c); rrect(x + 1.8f, y + 4.8f, 10.4f, 12, 5, bg, bg);
    circle(x - 4, y - 4, 6.5f, bg); circle(x - 4, y - 4, 5.2f, c); circle(x - 4, y - 4, 3.3f, bg);
    rrect(x - 14, y + 2, 20, 14, 8, bg, bg); rrect(x - 13, y + 3, 18, 13, 7, c, c); rrect(x - 11.2f, y + 4.8f, 14.4f, 13, 6, bg, bg);
    rect(x - 15, y + 10.5f, 31, 9, bg);
  } else if (i == 3) {                         // a play button in a square
    rrect(x - 11, y - 11, 22, 22, 6, c, c); rrect(x - 9, y - 9, 18, 18, 4, bg, bg); tri(x - 3, y - 5, x - 3, y + 5, x + 5, y, c);
  } else if (i == 4) {                         // sliders
    for (int k = 0; k < 3; k++) { float a = y - 7 + k * 7, b = x + (k == 1 ? 5 : -4); rect(x - 11, a - 1, 22, 2, c); circle(b, a, 3.8f, c); circle(b, a, 2, bg); }
  } else {                                     // a way out
    rrect(x - 11, y - 10, 15, 20, 4, c, c); rrect(x - 9, y - 8, 15, 16, 3, bg, bg); rect(x - 1, y - 9, 6, 18, bg); rect(x - 4, y - 1, 12, 2, c); tri(x + 6, y - 5, x + 6, y + 5, x + 12, y, c);
  }
}
void desk_menu(int active, float w) {
  static const char *const names[6] = {"Games", "Chat", "Players", "Social", "Settings", NULL};
  bool modal = ui_modal();
  ui_block(modal); ui_scrolled(0);
  rect(0, 0, w, GH, 0x0b0b0dff);
  rect(w - 1.5f, 0, 1.5f, GH, RULE);
  ui_logo(w / 2 - 17, 14, 34);
  for (int i = 0; i < 6; i++) {
    float y = i < 5 ? 60 + i * 65 : 408, h = 60, g;
    bool hit = ui_hot(5, y, w - 11, h, &g, NULL);
    Col bg = lerpc(0x0b0b0dff, 0x1a1a1fff, i == active ? 1 : g * .7f), c = lerpc(i == active ? 0xf4f4f5ff : 0xa1a1aaff, 0xf4f4f5ff, g);
    if (i == active || g > .02f) rrect(5, y, w - 11, h, 11, bg, bg);
    if (i == active) rrect(0, y + 18, 3, 24, 1.5f, 0xf4f4f5ff, 0xf4f4f5ff);
    sign(i, w / 2, y + 22, c, bg);
    text(FM, w > 70 ? 13 : 11.5f, w / 2, y + 47, AC, c, i < 5 ? names[i] : gIsChannel ? "Wii Menu" : "Leave");
    if (i == 2) social_badge(w / 2 + 17, y + 13);
    if (!hit) continue;
    sfx(S_CLICK);
    if (i == 0 || i == 5) { music(save.music); scene_go(shop_home); if (i == 5) shop_leave(); }
    if (i == 1) scene_go(chat_scene);
    if (i == 2 || i == 3) { social_open(i == 2); if (active != 2 && active != 3) scene_go(social_scene); }
    if (i == 4) account_scene_from(shop_home);
  }
  if (modal) rect(0, 0, w, GH, 0x000000b0);
}

// ---------- the Games page ----------
int desk_home(Tex *pics, bool behind, float *fx, float *fy, float *fw) {
  static int sel, over = -1;
  static float at, to, dwell, art = 1;
  const float tw = gW > 700 ? 168 : 146, th = tw * 9 / 16, step = tw + 14, x0 = 32, y0 = 470 - th - 8;
  int open = -1;
  ui_background();
  // the chosen game's picture fills the page from the right, and fades into the dark
  const GameInfo *g = &games[sel];
  float ax = gW * .3f, ah = y0 - 30;
  if (art < 1) art += save.still ? 1 : .08f;
  tex_cover(&pics[sel], ax, 0, gW - ax, ah, alpha(WHITE, .62f * (art > 1 ? 1 : art)));
  grad4(ax - 1, 0, (gW - ax) * .8f, ah, DARK, DARK & ~255u, DARK & ~255u, DARK);
  grad4(ax - 1, ah * .45f, gW - ax + 1, ah * .55f + 1, DARK & ~255u, DARK & ~255u, DARK, DARK);
  time_t now = time(NULL);
  int h = localtime(&now)->tm_hour;
  const char *hi = h < 5 ? "Good night" : h < 12 ? "Good morning" : h < 18 ? "Good afternoon" : "Good evening";
  textf(FM, 17, x0, 34, AL, INK, signed_in() ? "%s, %s" : "%s", hi, save.name);
  float gw_ = text_w(FM, 15, "00 games");
  textf(FM, 15, gW - 30, 34, AR, 0xd6d6daff, "%d games", ngames);
  if (online_total() > 0) online_badge(gW - 30 - gw_ - 18, 34, AR, 15, online_total(), "online");
  textf(FS, 14, x0, 76, AL, INK2, g->play ? "%s · On the Wii" : "%s", g->category);
  if (online_in(g->id)) online_badge(x0 + 180, 76, AL, 14, online_in(g->id), "playing now");
  text_fit(FL, 54, x0 - 2, 114, gW - 2 * x0, AL, INK, g->title);
  text_wrap(FS, ui_big(17), x0, 160, gW > 700 ? 440 : 400, ui_big(24), save.big ? 2 : 3, 0xd6d6daff, g->about);
  ui_block(behind);
  ui_first();
  if (ui_button(x0, 246, 128, 42, g->play ? "Play" : "Coming soon", g->play ? BT_BLUE : BT_OFF)) { music(false); scene_go(g->play); }
  if (ui_button(x0 + 140, 246, 128, 42, "More info", BT_WHITE)) open = sel;
  // all of them, in a row
  float most = ngames * step - 14 - (gW - 2 * x0), ty = y0 - 24;
  text(FM, 17, x0, ty, AL, INK, "All games");
  if (to > 1) { float gl; if (ui_round(gW - 78, ty - 2, 16, &gl)) to -= step * 3; tri(gW - 75, ty - 7, gW - 75, ty + 3, gW - 82, ty - 2, INK); }
  if (to < most - 1) { float gl; if (ui_round(gW - 40, ty - 2, 16, &gl)) to += step * 3; tri(gW - 43, ty - 7, gW - 43, ty + 3, gW - 36, ty - 2, INK); }
  for (int i = 0; i < 4 && !behind; i++) {
    Pad *p = &pads[i];
    int d = p->repeat & B_RIGHT ? 1 : p->repeat & B_LEFT ? -1 : 0;
    if (!d) continue;
    if (p->ir) to += d * step;                 // pointing: just move the row
    else if (p->ptr && p->y > y0 && p->x > menu_width(shop_home) + 10 && sel + d >= 0 && sel + d < ngames) {       // not pointing: go to the next one and bring it along
      float x = x0 + (sel + d) * step - to;
      if (x + tw > gW - x0) to += x + tw - (gW - x0);
      if (x < x0) to -= x0 - x;
      sel += d; art = 0; dwell = 0;
      p->repeat &= ~(B_LEFT | B_RIGHT);
      p->x = menu_width(shop_home) + x0 + sel * step - (to < 0 ? 0 : to > most ? most : to) + tw / 2;
      input_warp(i, p->x, p->y);
    }
  }
  if (!behind && any.repeat & B_PLUS) to += step * 3;
  if (!behind && any.repeat & B_MINUS) to -= step * 3;
  if (to > most) to = most;
  if (to < 0) to = 0;
  at += (to - at) * (save.still ? 1 : .2f);
  int hov = -1;
  for (int i = 0; i < ngames; i++) {
    float x = x0 + i * step - at, gl = 0;
    if (x > gW || x + tw < 0) continue;
    bool hv = false;
    ui_scrolled(0);
    if (x > -tw * .6f && ui_hot(x, y0, tw, th, &gl, &hv)) { open = i; sfx(S_FOUND); *fx = x; *fy = y0; *fw = tw; }
    if (hv) hov = i;
    float k = 1 + .03f * (i == sel);
    gfx_push(x + tw / 2, y0 + th / 2, k, 1);
    ui_tile(-tw / 2, -th / 2, tw, th, &pics[i], i == sel ? 1 : 0, games[i].play ? 0 : 0x05050690);
    if (!games[i].play) text(FM, 12.5f, 0, th / 2 - 13, AC, 0xd6d6daff, "Coming soon");
    gfx_pop();
  }
  // resting on a game for a moment shows it above, so going past others on the way to Play changes nothing
  dwell = hov >= 0 && hov == over ? dwell + 1 : 0;
  over = hov;
  if (hov >= 0 && hov != sel && dwell > 7) { sel = hov; art = 0; }
  if (open >= 0) { if (sel != open) { sel = open; art = 1; } if (*fw == 0) { *fx = ax; *fy = 0; *fw = gW - ax; } }
  return open;
}
