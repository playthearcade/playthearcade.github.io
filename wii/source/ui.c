#include "ui.h"
#include "audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

// ---------- what's under each hand ----------
static struct { u32 id; float t; int seen; } hot[48];
static u32 under[4], was_under[4];
static struct { float x, y, w, h; } area[96];
static int nareas, first;
static bool nav = true, blocked, refocus, padded[4], again[4];      // padded: this hand was put where it is by the D-pad; again: it was hidden when its button was pressed, which counts now
static float scrolled, left;
static u32 modal;

void ui_frame(float x) { left = x; }
bool ui_modal(void) { return modal == gFrame; }
float ui_big(float px) { return save.big ? px * 1.25f : px; }
void ui_scrolled(float dy) { scrolled = dy; }
void ui_nav(bool on) { nav = on; }
void ui_first(void) { if (!blocked) first = nareas; }
void ui_refocus(void) { refocus = true; }
void ui_block(bool on) { blocked = on; }

void ui_begin(void) {
  memcpy(was_under, under, sizeof under);
  memset(under, 0, sizeof under);
  for (int i = 0; i < 4; i++) if (again[i]) { again[i] = false; pads[i].down |= pads[i].remote ? B_2 : B_A; }
  nareas = 0; first = -1; blocked = false; scrolled = left = 0;
  for (int i = 0; i < 48; i++) if (hot[i].id && hot[i].seen < (int)gFrame - 2) hot[i].id = 0;
}
int ui_over(float x, float y, float w, float h) {
  int m = 0;
  for (int i = 0; i < 4; i++) if (pads[i].ptr && pads[i].x >= x + left && pads[i].x < x + left + w && pads[i].y >= y && pads[i].y < y + h && pads[i].y >= gClip0 && pads[i].y < gClip1) m |= 1 << i;
  return m;
}
void ui_area(float x, float y, float w, float h) {
  if (!blocked && nareas < 96) { area[nareas].x = x + left; area[nareas].y = y; area[nareas].w = w; area[nareas].h = h; nareas++; }
}
bool ui_hot(float x, float y, float w, float h, float *grow, bool *hover) {
  u32 id = ((u32)(s32)((x + left) * 7) * 31 + (u32)(s32)((y + scrolled) * 7 + .5f)) * 31 + (u32)(w * 7) * 3 + (u32)h + 1;
  int m = blocked ? 0 : ui_over(x, y, w, h);
  bool click = false;
  ui_area(x, y, w, h);
  for (int i = 0; i < 4; i++) if (m >> i & 1) {
    under[i] = id;
    if (was_under[i] != id) { sfx(S_HOVER); rumble(i, 2); }
    if (pads[i].down & (B_A | (pads[i].ir ? 0 : B_2))) click = true;
  }
  int f = -1;
  for (int i = 0; i < 48; i++) if (hot[i].id == id) f = i;
  for (int i = 0; f < 0 && i < 48; i++) if (!hot[i].id) { f = i; hot[i].id = id; hot[i].t = 0; }
  float t = 0;
  if (f >= 0) { hot[f].seen = gFrame; t = hot[f].t += ((m ? 1 : 0) - hot[f].t) * (save.still ? 1 : 0.3f); }
  if (grow) *grow = t;
  if (hover) *hover = m != 0;
  return click;
}
void ui_end(void) {
  if (!nav) { refocus = false; return; }
  if (first >= nareas) first = -1;
  for (int i = 0; i < 4; i++) {
    Pad *p = &pads[i];
    if (p->ir || (p->stick && p->ptr && (p->sx || p->sy) && !(p->held & (B_UP | B_DOWN | B_LEFT | B_RIGHT)))) padded[i] = false;
    if (refocus && nareas && padded[i] && p->ptr) { int k = first < 0 ? 0 : first; input_warp(i, area[k].x + area[k].w / 2, area[k].y + area[k].h / 2); continue; }
    int on = -1;
    if (padded[i]) for (int k = 0; k < nareas && on < 0; k++) if (p->x >= area[k].x && p->x < area[k].x + area[k].w && p->y >= area[k].y && p->y < area[k].y + area[k].h) on = k;
    if (!p->ptr && nareas && p->down & (p->remote ? B_2 : B_A | B_2)) {             // a press brings a hidden hand back; if it was on a button, that's pressed too
      again[i] = on >= 0; if (on < 0) { on = first < 0 ? 0 : first; p->x = area[on].x + area[on].w / 2; p->y = area[on].y + area[on].h / 2; }
      padded[i] = true; input_warp(i, p->x, p->y); continue;
    }
    u32 d = p->repeat & (B_UP | B_DOWN | B_LEFT | B_RIGHT);
    if (!d || p->ir || !nareas) continue;
    float dx = d & B_RIGHT ? 1 : d & B_LEFT ? -1 : 0, dy = d & B_DOWN ? 1 : d & B_UP ? -1 : 0, best = 1e9f;
    int to = -1;
    for (int k = 0; k < nareas; k++) {
      float cx = area[k].x + area[k].w / 2 - p->x, cy = area[k].y + area[k].h / 2 - p->y;
      float along = cx * dx + cy * dy, side = fabsf(cx * dy) + fabsf(cy * dx);
      if (!p->ptr && on < 0) { along = 1; side = k == first ? -1 : k; }               // the first press picks the button to start on
      else if (along < 6 || (p->x >= area[k].x && p->x < area[k].x + area[k].w && p->y >= area[k].y && p->y < area[k].y + area[k].h)) continue;
      float s = along + side * 2.2f;
      if (s < best) { best = s; to = k; }
    }
    if (to >= 0) { padded[i] = true; input_warp(i, area[to].x + area[to].w / 2, area[to].y + area[to].h / 2); }
  }
  if (nareas) refocus = false;
}

// ---------- drawing ----------
void ui_shadow(float x, float y, float w, float h, float r) {
  if (gDesk) return;
  for (int i = 3; i >= 1; i--) rrect(x - i, y - i + 2, w + 2 * i, h + 2 * i, r + i, 0x40505c0c, 0x40505c16);
}
void ui_panel(float x, float y, float w, float h, float r) {
  float b = gDesk ? 1.5f : 3;
  rrect(x - b, y - b, w + 2 * b, h + 2 * b, r + b, LINE, LINE);
  rrect(x, y, w, h, r, PAPER, PAPER);
}
// the blue light round the thing being pointed at
static void glow_box(float x, float y, float w, float h, float r, float g) {
  if (g < .02f || gDesk) return;
  for (int i = 3; i >= 1; i--) rrect(x - i * 3, y - i * 3, w + i * 6, h + i * 6, r + i * 3, alpha(SKY, g * .16f), alpha(SKY, g * .16f));
}
bool ui_button(float x, float y, float w, float h, const char *s, BtnStyle st) {
  float g = 0;
  bool click = st != BT_OFF && ui_hot(x, y, w, h, &g, NULL);
  float r = gDesk ? 10 : h / 2 > 24 ? 24 : h > 36 && w < 70 ? 10 : h / 2, b = gDesk ? 1.5f : 3;
  gfx_push(x + w / 2, y + h / 2, 1 + (gDesk ? .02f : .04f) * g, st == BT_OFF ? .45f : 1);
  x = -w / 2; y = -h / 2;
  glow_box(x, y, w, h, r, g);
  Col edge = lerpc(st == BT_OFF ? LINE : st == BT_BLUE ? SKY : look(0x8fd6eeff, 0x34343cff), SKY, g), ink = INK;
  rrect(x, y, w, h, r, edge, edge);
  if (gDesk) { Col c = st == BT_BLUE ? 0xf4f4f5ff : lerpc(0x1a1a1fff, 0x2a2a31ff, g); rrect(x + b, y + b, w - 2 * b, h - 2 * b, r - b, c, c); if (st == BT_BLUE) ink = 0x0b0b0dff; }
  else if (st == BT_BLUE) rrect(x + 3, y + 3, w - 6, h - 6, r - 3, 0xd9f4fdff, 0xa9e2f7ff);
  else rrect(x + 3, y + 3, w - 6, h - 6, r - 3, WHITE, 0xe6eaecff);
  float px = (h > 50 ? 25 : h > 38 ? 21 : 17) * (gDesk ? .86f : 1), tw = text_w(FM, px, s);
  if (tw > w - 20) px *= (w - 20) / tw;
  text(FM, px, 0, 0, AC, ink, s);
  gfx_pop();
  if (click) sfx(S_CLICK);
  return click;
}
bool ui_round(float x, float y, float r, float *glow) {
  float g = 0;
  bool click = ui_hot(x - r, y - r, r * 2, r * 2, &g, NULL);
  float k = r * (1 + .05f * g);
  glow_box(x - k, y - k, k * 2, k * 2, k, g);
  float b = gDesk ? 1.5f : 4;
  if (!gDesk) circle(x, y + 2, k + 2, 0x40505c28);
  circle(x, y, k, lerpc(look(0x8fd6eeff, 0x34343cff), SKY, g));
  rrect(x - k + b, y - k + b, k * 2 - 2 * b, k * 2 - 2 * b, k - b, look(WHITE, 0x1a1a1fff), look(0xdfe4e7ff, 0x1a1a1fff));
  if (glow) *glow = g;
  if (click) sfx(S_CLICK);
  return click;
}
void ui_tile(float x, float y, float w, float h, Tex *t, float g, Col wash) {
  // rounded corners: the frame is drawn over the picture's square ones
  const float r = 11;
  glow_box(x - 4, y - 4, w + 8, h + 8, r + 4, g);
  Col c = lerpc(look(0xa9b1b6ff, 0x2b2b32ff), SKY, g);
  rrect(x - 4, y - 4, w + 8, h + 8, r + 4, c, c);
  tex_cover(t, x, y, w, h, WHITE);
  if (wash) rect(x, y, w, h, wash);
  for (int i = 0; i < 4; i++) {
    float cx = i & 1 ? x + w : x, cy = i & 2 ? y + h : y, dx = i & 1 ? -1 : 1, dy = i & 2 ? -1 : 1, px = cx + dx * r, py = cy;
    for (int k = 1; k <= 6; k++) {
      float a = k * 1.5708f / 6, nx = cx + dx * r * (1 - sinf(a)), ny = cy + dy * r * (1 - cosf(a));
      tri(cx, cy, px, py, nx, ny, c);
      px = nx; py = ny;
    }
  }
}
void ui_background(void) {
  if (gDesk) { rect(0, 0, gW, GH, DARK); return; }
  rect(0, 0, gW, GH, 0xedeff0ff);
  for (float y = 0; y < GH; y += 4) rect(0, y, gW, 2, 0xf4f6f7ff);      // the faint lines behind the Wii Menu
}
bool ui_card(float x, float y, float w, float h) {
  float g;
  bool click = ui_hot(x, y, w, h, &g, NULL);
  glow_box(x, y, w, h, 12, g);
  ui_shadow(x, y, w, h, 12);
  Col c = lerpc(LINE, SKY, g);
  rrect(x, y, w, h, 12, c, c);
  rrect(x + 2, y + 2, w - 4, h - 4, 10, PAPER, look(0xf3f5f6ff, 0x121215ff));
  if (click) sfx(S_CLICK);
  return click;
}
void ui_heart(float x, float y, float s, Col c) {
  float r = s * .27f, d = r * .7071f, a = x - s * .25f, b = x + s * .25f, t = y - s * .12f;
  tri(a - d, t + d, b + d, t + d, x, y + s * .5f, c);
  tri(a - d, t + d, b + d, t + d, x, t - d, c);
  circle(a, t, r, c); circle(b, t, r, c);
}
void ui_up_down(float x, float y, bool up, bool on, float *pos, float step) {
  float g = 0;
  gfx_push(0, 0, 1, on ? 1 : .35f);
  if (on) { ui_round(x, y, 17, &g); int m = ui_over(x - 17, y - 17, 34, 34); for (int i = 0; i < 4; i++) if (m >> i & 1 && pads[i].held & B_A) *pos += up ? -step : step; }
  else { circle(x, y, 17, LINE); circle(x, y, 14, look(WHITE, 0x1a1a1fff)); }
  if (up) tri(x - 7, y + 4, x + 7, y + 4, x, y - 6, lerpc(MARK, SKY, g)); else tri(x - 7, y - 4, x + 7, y - 4, x, y + 6, lerpc(MARK, SKY, g));
  gfx_pop();
}
// "Filter swear words": the website's own list. A word that starts with one of these keeps only its first letter.
static void censor(char *s) {
  static const char *const any[] = {"fuck", "fuk", "shit", "bitch", "cunt", "niga"};      // also with letters repeated, "shiiit"
  static const char *const bad[] = {"bastard", "slut", "whore", "nigg", "fag", "retard", "twat", "wank", "porn", "penis", "vagina", "rape"};
  while (*s) {
    int n = 0, k = 0;
    while ((s[n] | 32) >= 'a' && (s[n] | 32) <= 'z') n++;
    if (!n) { s++; continue; }
    char w[24];                                 // small letters, each run of the same one as one
    for (int i = 0; i < n && k < 23; i++) { char c = s[i] | 32; if (!k || w[k - 1] != c) w[k++] = c; }
    w[k] = 0;
    bool hit = !strcmp(w, "dick") || (!strcmp(w, "dicks") && (s[n - 2] | 32) != 's');
    const char *ss = s + strcspn(s, "sS");
    hit |= (!strncmp(w, "pusy", 4) || !strncmp(w, "ashole", 6)) && (ss[1] | 32) == 's';
    for (unsigned i = 0; i < sizeof any / sizeof *any; i++) hit |= !strncmp(w, any[i], strlen(any[i]));
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) hit |= !strncasecmp(s, bad[i], strlen(bad[i]));
    if (hit) memset(s + 1, '*', n - 1);
    s += n;
  }
}
// what the Wii's font has: emoji and other alphabets are left out
char *ui_readable(const char *s) {
  const char *from = s;
  char *o = malloc(strlen(s) * 3 + 32), *w = o;
  // the website writes an answer as "↪[re:Name|what they said] text", and a voice note as "Voice note [vn:id:seconds]"
  const char *bar, *end;
  if (!strncmp(s, "↪[re:", 7) && (bar = strchr(s, '|')) && (end = strchr(bar, ']'))) { w += sprintf(w, "@%.*s ", (int)(bar - s - 7 > 20 ? 20 : bar - s - 7), s + 7); s = end + 1; while (*s == ' ') s++; }
  while (*s) {
    u8 c = *s;
    if (c == '[' && !strncmp(s, "[vn:", 4) && (bar = strchr(s + 4, ':')) && (end = strchr(bar, ']'))) { int n = atoi(bar + 1) % 1000; w += sprintf(w, "(%d:%02d, plays on the website)", n / 60, n % 60); s = end + 1; continue; }
    if ((c >= 32 && c < 127) || c == '\n') { *w++ = *s++; continue; }
    int k = c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 1, i = 1;
    while (i < k && (s[i] & 0xc0) == 0x80) i++;
    static const char *const ok[] = {"’", "‘", "“", "”", "–", "—", "…", "×", "•", "·", "é"};
    bool have = false;
    for (unsigned j = 0; j < sizeof ok / sizeof *ok; j++) if (i == (int)strlen(ok[j]) && !memcmp(s, ok[j], i)) have = true;
    if (have) { memcpy(w, s, i); w += i; }
    s += i;
    if (!have && (w == o || w[-1] == ' ')) while (*s == ' ') s++;      // no double gap where it was
  }
  *w = 0;
  if (w == o && s > from) { free(o); return strdup("(emoji)"); }
  if (save.filter) censor(o);
  return o;
}
void ui_logo(float x, float y, float s) {
  float k = s / 64;
  rrect(x, y, s, s, 15 * k, 0xff5a2cff, 0xff5a2cff);
  rrect(x + 14 * k, y + 42 * k, 36 * k, 9 * k, 4.5f * k, 0x1a0700ff, 0x1a0700ff);
  rrect(x + 29.5f * k, y + 24 * k, 5 * k, 20 * k, 2.5f * k, 0x1a0700ff, 0x1a0700ff);
  circle(x + 32 * k, y + 20.5f * k, 8 * k, 0x1a0700ff);
  circle(x + 29.2f * k, y + 17.8f * k, 2.4f * k, 0xff5a2c8c);
}
void ui_header(const char *t) {
  text(FM, 27, 44, 44, AL, INK, t);
  rect(40, 68, gW - 80, 2, RULE);
}
void ui_footer(void) {
  if (gDesk) { rect(0, 396, gW, 84, DARK); rect(0, 397, gW, 1.5f, RULE); return; }
  rect(0, 396, gW, 3, SKY);
  vgrad(0, 399, gW, 81, 0xdfe3e5ff, 0xc9ced1ff);
}
void ui_spinner(float x, float y, float r, Col c) {
  for (int i = 0; i < 8; i++) {
    float a = i * .7854f, k = (float)((gFrame / 5 + 8 - i) % 8) / 8;
    circle(x + cosf(a) * r, y + sinf(a) * r, r * .2f * (1.15f - k * .5f), alpha(c, 1 - k * .8f));
  }
}
int ui_dialog(const char *title, const char *body, const char *b0, const char *b1, const char *b2) {
  const char *b[3] = {b0, b1, b2};
  int n = b2 ? 3 : b1 ? 2 : b0 ? 1 : 0, hit = -1;
  float w = 470, h = n ? 250 : 180, x = (gW - w) / 2, y = (GH - h) / 2;
  blocked = false; nareas = 0; first = -1;
  if (modal + 1 < gFrame) refocus = true;
  modal = gFrame;
  rect(0, 0, gW, GH, look(0x20282e80, 0x000000b0));
  ui_panel(x, y, w, h, 20);
  rect(x + 24, y + 58, w - 48, 2, RULE);
  text(FM, 25, gW / 2, y + 34, AC, INK, title);
  text_wrap(FS, 19, x + 34, y + 88, w - 68, 26, 3, INK, body);
  float bw = n == 3 ? 134 : 180, gap = 14, bx = gW / 2 - (n * bw + (n - 1) * gap) / 2;
  bool careful = b0 && (!strcmp(b0, "Delete") || !strcmp(b0, "Report") || !strcmp(b0, "Yes"));     // don't start on those
  for (int i = 0; i < n; i++) { if (i == (careful ? n - 1 : 0)) ui_first(); if (ui_button(bx + i * (bw + gap), y + h - 68, bw, 44, b[i], i == 0 ? BT_BLUE : BT_WHITE)) hit = i; }
  if (hit < 0 && n && any.down & B_B) { hit = n - 1; sfx(S_BACK); }
  return hit;
}

// ---------- the keyboard ----------
static struct { char title[48], s[204]; int max, page; KbMode m;   u32 at; } kb;

void kb_open(const char *t, const char *init, int max, KbMode m) {
  memset(&kb, 0, sizeof kb);
  snprintf(kb.title, sizeof kb.title, "%s", t);
  snprintf(kb.s, sizeof kb.s, "%s", init);
  kb.at = gFrame; kb.max = max; kb.m = m; kb.page = m == KB_CODE ? 1 : 0;
}
int kb_frame(char *out) {
  if (kb.at == gFrame) { for (int i = 0; i < 4; i++) pads[i].down = pads[i].repeat = 0; any.down = any.repeat = 0; }      // the press that opened it isn't for its keys
  static const char *const rows[3][4] = {
    {"1234567890", "qwertyuiop", "asdfghjkl_", "zxcvbnm.-'"},
    {"1234567890", "QWERTYUIOP", "ASDFGHJKL_", "ZXCVBNM.-'"},
    {"!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/?", "`~ 0123456"}};
  modal = gFrame;
  int len = strlen(kb.s), ret = 0;
  float kw = 50, kh = 42, x0 = gW / 2 - 5 * (kw + 4) + 2, y0 = 176;
  ui_background();
  ui_header(kb.title);
  ui_panel(x0, 104, 10 * (kw + 4) - 4, 52, 12);
  char show[204];
  snprintf(show, sizeof show, "%s", kb.s);
  if (kb.m == KB_SECRET) { show[0] = 0; for (int i = 0; i < len; i++) strcat(show, "•"); }
  const char *tail = show;                                // a long message shows its end
  while (kb.m == KB_TEXT && *tail && text_w(FM, 26, tail) > 500) tail++;
  float tw = text_w(FM, 26, tail);
  text(FM, 26, gW / 2, 130, AC, INK, tail);
  if (gFrame / 25 & 1) rect(gW / 2 + tw / 2 + 3, 114, 2, 32, SKY);
  for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) {
    char k[2] = {rows[kb.page][r][c], 0};
    bool code = kb.m != KB_CODE || (strchr("ABCDEFGHJKLMNPQRSTUVWXYZ23456789", k[0]) && k[0]);
    if (ui_button(x0 + c * (kw + 4), y0 + r * (kh + 5), kw, kh, k[0] == ' ' ? "" : k, code ? BT_WHITE : BT_OFF) && len < kb.max) { kb.s[len] = k[0]; kb.s[len + 1] = 0; }
  }
  float y = y0 + 4 * (kh + 5) + 3;
  if (kb.m != KB_CODE) {
    if (ui_button(x0, y, 104, kh, "Shift", kb.page == 1 ? BT_BLUE : BT_WHITE)) kb.page = kb.page == 1 ? 0 : 1;
    if (ui_button(x0 + 108, y, 104, kh, "!@#", kb.page == 2 ? BT_BLUE : BT_WHITE)) kb.page = kb.page == 2 ? 0 : 2;
  }
  if (kb.m == KB_TEXT && ui_button(x0 + 216, y, 158, kh, "Space", BT_WHITE) && len && len < kb.max) { kb.s[len] = ' '; kb.s[len + 1] = 0; }
  bool del = ui_button(x0 + 378, y, 158, kh, "Delete", BT_WHITE);
  if ((del || any.down & B_B) && len) { kb.s[len - 1] = 0; if (!del) sfx(S_BACK); }
  else if (any.down & B_B) { ret = -1; sfx(S_BACK); }       // B with nothing left to delete: close it
  if (ui_button(gW / 2 - 200, 424, 190, 40, "Cancel", BT_WHITE)) ret = -1;
  if (ui_button(gW / 2 + 10, 424, 190, 40, "OK", kb.s[0] ? BT_BLUE : BT_OFF) || (any.down & B_PLUS && kb.s[0])) ret = 1;
  if (ret == 1) strcpy(out, kb.s);
  return ret;
}
