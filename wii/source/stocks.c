// The Stocks Game, as on the website: the market, the trading desk, the back room and the daily challenge, laid out for a TV.
// The rules are in stockgame.c.
#include "assets.h"
#include "audio.h"
#include "board.h"
#include "net.h"
#include "pack.h"
#include "save.h"
#include "shop.h"
#include "stockgame.h"
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define C_BG    0x0b0f17ffu
#define C_BG2   0x0f1522ffu
#define C_PANEL 0x141b2affu
#define C_PAN2  0x1a2334ffu
#define C_LINE  0xffffff12u
#define C_LINE2 0xffffff21u
#define C_TEXT  0xeef2f8ffu
#define C_MUTE  0x8b96adffu
#define C_DIM   0x6c7792ffu
#define C_UP    0x22c57affu
#define C_DOWN  0xff5c6cffu
#define C_GOLD  0xf5c451ffu
#define C_BLUE  0x4f8cffffu
#define C_LILAC 0xc4b5fdffu
#define C_PURP  0xa78bfaffu
enum { E_CHART, E_SPY, E_CUP, E_CASE, E_LOCK, E_EAR, E_HORN, E_SHARK, E_BULL, E_BEAR, E_SEED, E_WINGS };
enum { M_NONE, M_INTRO, M_BACK, M_GOALS, M_MENU, M_REPORT, M_PRISON, M_RESET };
#define PF -1

// ---------- what's kept ----------
#define F_MAGIC 0x53544b31u    // STK1
typedef struct { u32 magic; double rep, best; char best_day[12]; } Extra;
static SGame career, daily;
static Extra X;
static bool dirty;
static float since;
static void keep(void) {
  if (!SG) return;
  if (SG->st.best > X.rep) X.rep = SG->st.best;
  file_write(SG == &daily ? "stockday" : "stocks", SG, sizeof *SG);
  file_write("stockset", &X, sizeof X);
  dirty = false; since = 0;
}

// ---------- state ----------
static int sel, side, range_ = 252, modal, tab, view, preset;
static double qty;
static bool paused;
static float scroll_[3], most[3];                                 // the three lists on the right: shares, news, activity
static Tex t_emoji, t_disp, t_body;
static double now;
typedef struct { char t[96], s[174]; int kind, until, climb; float left; } Toast;
static Toast toasts[4];
static int ntoasts;

static void toast_add(const char *t, int kind, const char *s, int until, int climb) {
  if (ntoasts == 4) { int k = 3; while (k && toasts[k].until >= 0) k--; memmove(&toasts[k], &toasts[k + 1], (3 - k) * sizeof(Toast)); ntoasts--; }
  memmove(&toasts[1], &toasts[0], ntoasts * sizeof(Toast)); ntoasts++;
  Toast *o = &toasts[0];
  snprintf(o->t, sizeof o->t, "%s", t); snprintf(o->s, sizeof o->s, "%s", s ? s : "");
  o->kind = kind; o->until = until; o->climb = climb; o->left = 4.5f;
}
static void say(const char *t, int kind, const char *s) { toast_add(t, kind, s, -1, -1); }
static void sound(int k) { static const char *const n[] = {"buy", "sell", "news", "alarm", "win"}; pack_sfx(n[k], k == SND_NEWS ? 150 : 200); }
static double dice(void) { u32 r[2]; rand_bytes(r, 8); return (r[0] >> 5) * 67108864.0 / 9007199254740992.0 + (r[1] >> 6) / 9007199254740992.0; }

// ---------- pieces ----------
static void soft(float x, float y, float w, float h, float r, Col c) { rrect(x, y, w, h, r, c, c); }
static void emoji(int e, float x, float y, float s) { float a = e % 8 / 8.0f, b = e / 8 / 2.0f, h = s / 2, p[4][2] = {{x - h, y - h}, {x + h, y - h}, {x + h, y + h}, {x - h, y + h}}; tex_part(&t_emoji, p, a, b, a + .125f, b + .5f, 0xffffffff); }
static Col tint(double v) { return v > 0.00005 ? C_UP : v < -0.00005 ? C_DOWN : C_MUTE; }
static void card(float x, float y, float w, float h) { soft(x, y, w, h, 12, 0x252c3aff); soft(x + 1, y + 1, w - 2, h - 2, 11, C_PANEL); }
static void line_h(float x, float y, float w) { rect(x, y, w, 1, C_LINE); }
static char *slot(void) { static char b[24][48]; static int k; return b[k = (k + 1) % 24]; }
static const char *D(double v, int d) { char *b = slot(); sg_money(b, v, d); return b; }
static const char *DS(double v) { char *b = slot(); sg_money_short(b, v); return b; }
static const char *DP(double v) { char *b = slot(); b[0] = '+'; sg_money(b + (v >= 0), v, 2); return b; }      // with its sign
static const char *P(double v) { char *b = slot(); sg_pct(b, v, true); return b; }
static const char *N(double v) { char *b = slot(); sg_num(b, v); return b; }
static const char *DT(int day, bool year) { char *b = slot(); sg_date(day, b, year); return b; }
// bright letters between \1 marks
static void rich(float px, float x, float y, float w, const char *s) {
  char b[80];
  snprintf(b, sizeof b, "%s", s);
  float tw = 0;
  for (int pass = 0; pass < 2; pass++) {
    char c[80]; strcpy(c, b);
    float at = x; bool on = false;
    for (char *p = c, *q; p; p = q) { q = strchr(p, 1); if (q) *q++ = 0; if (pass) text(FY, px, at, y, AL, on ? C_TEXT : C_MUTE, p); at += text_w(FY, px, p); on = !on; }
    if (!pass) { tw = at - x; if (tw > w) px *= w / tw; }
  }
}
static bool button(float x, float y, float w, float h, const char *s, Col a, Col ink, bool on) {
  float g = 0, r = h * .3f;
  bool hit = on && ui_hot(x, y, w, h, &g, NULL);
  if (g > .01f) soft(x - 2 * g, y - 2 * g, w + 4 * g, h + 4 * g, r + 2 * g, alpha(0xffffffff, g * .85f));
  soft(x, y, w, h, r, on ? lerpc(a, 0xffffffff, g * .15f) : lerpc(a, C_PANEL, .62f));
  float px = h > 30 ? 16 : 14;
  text_fit(FX, px, x + w / 2, y + h / 2, w - 12, AC, on ? ink : lerpc(ink, C_MUTE, .6f), s);
  if (hit) pack_sfx("click", 200);
  return hit;
}
#define quiet(x, y, w, h, s, on) button(x, y, w, h, s, 0x2a3448ff, C_TEXT, on)
static bool square(float x, float y, float s, int e, Col edge) {
  float g = 0;
  bool hit = ui_hot(x, y, s, s, &g, NULL);
  soft(x, y, s, s, 9, lerpc(edge, 0xffffffff, g * .8f)); soft(x + 1.2f, y + 1.2f, s - 2.4f, s - 2.4f, 8, lerpc(C_PANEL, C_PAN2, g));
  if (e >= 0) emoji(e, x + s / 2, y + s / 2, s * .62f);
  if (hit) pack_sfx("click", 200);
  return hit;
}
static int seg(float x, float y, float w, float h, const char *const *n, int cnt, int cur, const Col (*look_)[2]) {
  float cw = (w - 6) / cnt;
  int got = -1;
  soft(x, y, w, h, 9, C_BG2);
  for (int i = 0; i < cnt; i++) {
    float g = 0, bx = x + 3 + i * cw;
    if (ui_hot(bx, y + 2, cw, h - 4, &g, NULL) && i != cur) got = i;
    if (i == cur) soft(bx, y + 3, cw, h - 6, 7, look_ ? look_[i][0] : C_PAN2); else if (g > .02f) soft(bx, y + 3, cw, h - 6, 7, alpha(0xffffffff, g * .14f));
    text_fit(FY, 14, bx + cw / 2, y + h / 2, cw - 6, AC, i == cur ? (look_ ? look_[i][1] : C_TEXT) : lerpc(C_MUTE, 0xffffffff, g), n[i]);
  }
  if (got >= 0) pack_sfx("click", 200);
  return got;
}
static void pill(float x, float y, double v) {                    // ends at x
  const char *s = P(v);
  float w = text_w(FY, 13, s) + 14;
  Col c = tint(v);
  soft(x - w, y - 10, w, 20, 10, alpha(c, .16f)); text(FY, 13, x - w / 2, y, AC, c, s);
}

// ---------- what the player does ----------
static bool options_(void) { return sg_unlocked(100000); }
static void set_side(int s) { side = s; }
static void pick(int i) {
  if (i < PF) i = PF;
  if (i >= SG_N) i = SG_N - 1;
  if (sg_locked(i)) i = PF;
  sel = i;
  if (side >= T_CALL && !options_()) set_side(T_BUY);
}
static void set_qty(double q) { qty = q < 0 ? 0 : floor(q); }
static double biggest(void) { return sel == PF ? 0 : sg_max(sel, side); }
static void next_preset(void) { preset = (preset + 1) % 4; set_qty(preset == 3 ? biggest() : preset == 2 ? 100 : preset ? 10 : 1); pack_sfx("click", 200); }
static void go(void) {
  if (sel == PF) return;
  if (sg_trade(sel, qty, side, false)) { dirty = true; return; }
  say(side == T_BUY || side >= T_CALL ? "Not enough cash." : side == T_SHORT ? "Not enough collateral." : side == T_COVER ? "You are not short that many." : "You do not own that many.", K_DOWN, "");
  sfx(S_BACK);
}
static void show(int m) { modal = m; ui_refocus(); }
static void begin(SGame *g) {                                      // g is ready to play
  SG = g; ntoasts = 0; sel = 0; side = T_BUY; qty = 10; preset = 1; modal = M_NONE; paused = false; view = 0;
  memset(scroll_, 0, sizeof scroll_);
  sg_start_day();
  sg_events = 0;
  if (g->done) sg_final();
}
static void today(char *o) { time_t t = net_now() / 1000; struct tm *g = gmtime(&t); sprintf(o, "%04d-%02d-%02d", (g->tm_year + 1900) % 10000, (g->tm_mon + 1) % 100, g->tm_mday % 100); }
static bool good(const SGame *g) { return g->v == 1 && g->day >= 0 && g->npend >= 0 && g->npend <= SG_PEND && g->nopt >= 0 && g->nopt <= SG_OPT && g->nnews >= 0 && g->nnews <= SG_NEWS && g->nlog >= 0 && g->nlog <= SG_LOG; }
static void to_daily(void) {
  char d[12];
  today(d); keep();
  if (daily.v == 1 && !strcmp(daily.daily, d)) { begin(&daily); return; }
  sg_new(&daily, d); begin(&daily); keep();
  say("Daily challenge", K_GOLD, "One year on the clock. Your score is your net worth at the end.");
}
static void to_career(void) { keep(); begin(&career); }

// ---------- the top ----------
static void header(void) {
  const bool wide = gW > 700;
  const float m = wide ? 18 : 12;
  vgrad(0, 0, gW, 56, C_BG2, C_BG); line_h(0, 56, gW);
  float x = m, r = gW - m;
  rrect(x, 15, 28, 28, 8, 0x22c57aff, 0x159a55ff); emoji(E_CHART, x + 14, 29, 19); x += 36;
  if (wide) { text(FX, 17, x, 29, AL, C_TEXT, "STOCKS GAME"); x += text_w(FX, 17, "STOCKS GAME") + 16; }
  // the date, and how long until prices move
  char b[64];
  if (SG->daily[0]) sprintf(b, "Day %d of 252", SG->day < 251 ? SG->day + 1 : 252); else sprintf(b, "Day %d · Year %d", SG->day + 1, SG->day / 252 + 1);
  text(FX, 14, x, 20, AL, SG->daily[0] ? C_GOLD : C_TEXT, DT(SG->day, true)); text(FY, 12.5f, x, 35, AL, C_MUTE, b);
  float done = (SG->day - sg_next_move() + SG_TICK - 1 + sg_frac) / SG_TICK;
  soft(x, 45, 104, 4, 2, C_PAN2); if (done > .03f) soft(x, 45, 104 * (done > 1 ? 1 : done), 4, 2, C_BLUE);
  x += 114;
  float g = 0;
  if (ui_hot(x, 12, 34, 34, &g, NULL)) { paused = !paused; pack_sfx("click", 200); }
  soft(x, 12, 34, 34, 9, lerpc(0x252c3aff, 0xffffffff, g * .8f)); soft(x + 1.2f, 13.2f, 31.6f, 31.6f, 8, C_PAN2);
  if (paused) tri(x + 12, 20, x + 25, 29, x + 12, 38, C_GOLD); else { rect(x + 11, 21, 4.5f, 16, C_TEXT); rect(x + 18.5f, 21, 4.5f, 16, C_TEXT); }
  x += 42;
  // from the right: the three buttons, cash, what's owed, net worth
  r -= 34; if (square(r, 12, 34, -1, 0x252c3aff)) show(M_MENU);
  for (int i = 0; i < 3; i++) rect(r + 10, 22 + i * 6, 14, 2, C_MUTE);
  r -= 39; if (square(r, 12, 34, E_CUP, 0x252c3aff)) show(M_GOALS);
  r -= 39; if (square(r, 12, 34, E_SPY, SG->heat ? 0xa78bfaaa : 0x252c3aff)) show(M_BACK);
  r -= 12;
  const double w = sg_worth(), ch = w / SG->tickWorth - 1;
  const struct { const char *n, *v; Col c; float px; } s[3] = {{"CASH", DS(SG->cash), C_TEXT, 16}, {"OWED", DS(SG->debt), C_DOWN, 16}, {"NET WORTH", DS(w), C_TEXT, !wide && SG->debt > 0 ? 17 : 21}};
  for (int i = 0; i < 3; i++) {
    if (i == 1 && SG->debt <= 0) continue;
    float a = text_w(FX, s[i].px, s[i].v), n = text_w(FY, 12, s[i].n);
    text(FX, s[i].px, r, 35, AR, s[i].c, s[i].v); text(FY, 12, r, 18, AR, i == 1 ? C_DOWN : C_MUTE, s[i].n);
    if (i == 2 && r - a - 76 > x) pill(r - a - 8, 34, ch);
    r -= (a > n ? a : n) + 12;
    if (i < 2) { rect(r, 16, 1, 28, C_LINE2); r -= 11; }
  }
}

// ---------- the market ----------
static void spark(int i, float x, float y, float w, float h) {
  const int L = sg_len(), n = 150 / SG_TICK + 1;
  double v[12], lo = 1e18, hi = 0;
  float p[12][2];
  for (int k = 0; k < n; k++) { int at = L - 1 - (n - 1 - k) * SG_TICK; v[k] = k == n - 1 ? sg_price(i) : sg_close(i, at < 0 ? 0 : at); if (v[k] < lo) lo = v[k]; if (v[k] > hi) hi = v[k]; }
  for (int k = 0; k < n; k++) { p[k][0] = x + w * k / (n - 1); p[k][1] = y + h - (hi > lo ? (v[k] - lo) / (hi - lo) : .5f) * h; }
  stroke((const float (*)[2])p, n, 1.8f, v[n - 1] >= v[0] ? C_UP : C_DOWN, NULL);
}
static float flash[SG_N]; static double shown[SG_N]; static bool flash_up[SG_N];
static void market(float x, float y, float w, float h) {
  const bool wide = gW > 700;
  card(x, y, w, h);
  text(FX, 12.5f, x + 12, y + 14, AL, C_MUTE, "MARKET");
  { const bool bull = SG->mkt > 0.4, bear = SG->mkt < -0.4; const char *s = bull ? "Bull market" : bear ? "Bear market" : "Mixed"; text(FY, 13, x + w - 12, y + 14, AR, C_DIM, s); if (bull || bear) emoji(bull ? E_BULL : E_BEAR, x + w - 24 - text_w(FY, 13, s), y + 13, 16); }
  float rh = (h - 26 - (wide ? 4 : 36)) / (SG_N + 1);
  for (int i = PF; i < SG_N; i++) {
    float yy = y + 26 + (i + 1) * rh, g = 0, cy = yy + rh / 2;
    bool hit = ui_hot(x + 2, yy, w - 4, rh, &g, NULL);
    if (i == PF) grad4(x + 2, yy, w - 4, rh, 0xf5c45118, 0xf5c45100, 0xf5c45100, 0xf5c45118); else line_h(x + 2, yy, w - 4);
    if (g > .02f) rect(x + 2, yy + 1, w - 4, rh - 1, alpha(C_PAN2, g));
    if (i >= 0) {
      double p = sg_price(i);
      if (shown[i] != p) { if (shown[i] && fabs(p - shown[i]) > .005 * p) { flash[i] = 1; flash_up[i] = p > shown[i]; } shown[i] = p; }
      if (flash[i] > 0) { rect(x + 2, yy + 1, w - 4, rh - 1, alpha(flash_up[i] ? C_UP : C_DOWN, flash[i] * .22f)); flash[i] -= .03f; }
    }
    if (i == sel) { rect(x + 2, yy + 1, w - 4, rh - 1, 0x4f8cff30); rect(x + 2, yy + 1, 3, rh - 1, C_BLUE); }
    if (i == PF) {
      double wo = sg_worth(), ch = wo / SG_START - 1;
      emoji(E_CASE, x + 18, cy, 16); text(FX, 13.5f, x + 29, cy, AL, C_GOLD, "Portfolio");
      text(FY, 13, x + w - 9, cy, AR, tint(ch), P(ch)); { float e = text_w(FY, 13, P(ch)) + 17; if (e < 71) e = 71; text_fit(FX, 13.5f, x + w - e, cy, w - e - 98, AR, C_TEXT, fabs(wo) >= 1e6 ? DS(wo) : D(wo, 0)); }
    } else if (sg_locked(i)) {
      text(FX, 14, x + 12, cy, AL, C_DIM, sg_co[i].t); emoji(E_LOCK, x + w - 76, cy, 15); text(FY, 13, x + w - 9, cy, AR, C_MUTE, D(sg_co[i].unlock, 0));
    } else {
      double p = sg_price(i), ch = p / sg_prev(i) - 1;
      bool tip = false;
      for (int k = 0; k < SG->npend; k++) if (SG->pend[k].tip && SG->pend[k].i == i) tip = true;
      text(FX, 14, x + 12, cy, AL, C_TEXT, sg_co[i].t);
      float tx = x + 15 + text_w(FX, 14, sg_co[i].t);
      if (SG->hold[i].qty > 0 || SG->sh[i].qty > 0) { circle(tx + 4, cy, 3.2f, SG->hold[i].qty > 0 ? C_GOLD : C_PURP); tx += 9; }
      if (tip) emoji(E_SPY, tx + 7, cy, 14);
      spark(i, x + 68, yy + 5, 30, rh - 10);
      text(FY, 13, x + w - 9, cy, AR, tint(ch), P(ch)); text_fit(FX, 13.5f, x + w - 71, cy, w - 71 - 102, AR, C_TEXT, D(p, 2));
    }
    if (hit) {
      if (sg_locked(i)) { char a[64]; sprintf(a, "%s unlocks at %s", sg_co[i].n, D(sg_co[i].unlock, 0)); say(a, K_GOLD, "Reach that net worth once and it stays unlocked"); sfx(S_BACK); }
      else { pick(i); view = 0; pack_sfx("click", 200); }
    }
  }
  if (!wide && quiet(x + 8, y + h - 33, w - 16, 27, view ? "Back to trading" : "Portfolio & news", true)) { view ^= 1; }
}

// ---------- the chart ----------
static double value_at(int k) { return sel == PF ? sg_worth_at(k) : sg_close(sel, k); }
static void dashed(float x, float y, float w, Col c) { for (float a = 0; a < w; a += 9) rect(x + a, y, a + 5 > w ? w - a : 5, 1.4f, c); }
static void chart(float x, float y, float w, float h) {
  const int L = sg_len(), n = range_ && range_ < L ? range_ : L, first = L - n;       // and the price now, at the end
  const float pr = 58, pb = 17, iw = w - pr, ih = h - pb;
  const double last = sel == PF ? sg_worth() : sg_price(sel);
  static float p[1400][2];
  double lo = last, hi = last;
  for (int k = first; k < L; k++) { double v = value_at(k); if (v < lo) lo = v; if (v > hi) hi = v; }
  const SPos *own = sel == PF ? NULL : &SG->hold[sel], *sh = sel == PF ? NULL : &SG->sh[sel];
  if (own && own->qty > 0) { if (own->cost < lo) lo = own->cost; if (own->cost > hi) hi = own->cost; }
  if (sh && sh->qty > 0) { if (sh->cost < lo) lo = sh->cost; if (sh->cost > hi) hi = sh->cost; }
  double pad = (hi - lo) * .08; if (!pad) pad = fabs(lo) * .05; if (!pad) pad = 1;
  lo -= pad; hi += pad;
#define CX(k) (x + (float)(k) / n * iw)
#define CY(v) (y + (float)(1 - ((v) - lo) / (hi - lo)) * ih)
  const double start = value_at(first);
  const Col c = sel == PF ? C_GOLD : last >= start ? C_UP : C_DOWN;
  for (int i = 0; i <= 4; i++) { double v = lo + (hi - lo) * i / 4; float yy = CY(v); rect(x, yy, iw, 1, 0xffffff0f); if (fabsf(yy - CY(last)) > 13) text_fit(FY, 12, x + iw + 7, yy, pr - 7, AL, C_DIM, D(v, v >= 1000 ? 0 : 2)); }
  int every = lround(n / floorf(iw / 78)); if (every < 1) every = 1;
  for (int k = 0; k <= n; k += every) { float cx = CX(k); if (n - k < every * .4f && k != n) continue; if (cx < x + 20) cx = x + 20; if (cx > x + iw - 20) cx = x + iw - 20; text(FY, 12, cx, y + ih + 10, AC, C_DIM, DT(SG->day - n + k, false)); }
  // only where it turns: most days are flat
  int m = 0;
  double a = start;
  for (int k = 0; k <= n; k++) {
    double v = k == n ? last : value_at(first + k), nx = k + 1 > n ? v : k + 1 == n ? last : value_at(first + k + 1);
    if (!k || k == n || v != a || v != nx) { p[m][0] = CX(k); p[m][1] = CY(v); m++; }
    a = v;
  }
  for (int i = 0; i + 1 < m; i++) if (p[i + 1][0] - p[i][0] > .01f) slab(p[i][0], p[i + 1][0], p[i][1], p[i + 1][1], y + ih, alpha(c, .3f * (y + ih - (p[i][1] + p[i + 1][1]) / 2) / ih), alpha(c, 0));
  stroke((const float (*)[2])p, m, 2.2f, c, NULL);
  if (own && own->qty > 0) { float yy = CY(own->cost); char t[40]; sprintf(t, "Your avg %s", D(own->cost, 2)); dashed(x, yy, iw, alpha(C_GOLD, .7f)); text(FY, 12, x + 4, yy - 8, AL, C_GOLD, t); }
  if (sh && sh->qty > 0) { float yy = CY(sh->cost); char t[40]; sprintf(t, "Short at %s", D(sh->cost, 2)); dashed(x, yy, iw, alpha(C_LILAC, .7f)); text(FY, 12, x + 4, yy - 8, AL, C_LILAC, t); }
  float ly = CY(last);
  circle(x + iw, ly, 4, c); soft(x + iw + 5, ly - 9.5f, pr - 5, 19, 5, c); text_fit(FX, 12.5f, x + iw + 5 + (pr - 5) / 2, ly, pr - 11, AC, 0x0b0f17ff, D(last, last >= 1000 ? 0 : 2));
  for (int i = 0; i < 4; i++) if (!modal && pads[i].ptr && pads[i].x > x && pads[i].x < x + iw && pads[i].y > y - 4 && pads[i].y < y + ih) {       // what it was on the day pointed at
    int k = lround((pads[i].x - x) / iw * n); if (k > n) k = n;
    double v = k == n ? last : value_at(first + k);
    float cx = CX(k), cy = CY(v), bw = 118, bx = cx + 12 + bw > x + w ? cx - 12 - bw : cx + 12;
    for (float yy = y; yy < y + ih; yy += 6) rect(cx - .5f, yy, 1, 3, 0xffffff50);
    circle(cx, cy, 4.5f, 0xffffffff); circle(cx, cy, 2.8f, c);
    soft(bx, y + 2, bw, 36, 7, 0x2b3446ff); soft(bx + 1, y + 3, bw - 2, 34, 6, 0x0a0e16ff);
    text(FX, 13, bx + 8, y + 13, AL, C_TEXT, D(v, 2)); text(FY, 12, bx + bw - 7, y + 13, AR, tint(v / start - 1), P(v / start - 1)); text(FY, 12, bx + 8, y + 28, AL, C_MUTE, k == n ? "Now" : DT(SG->day - n + k, true));
    break;
  }
}
static void fact(float x, float y, float w, const char *n, Col c, const char *v) { text(FY, 12, x, y, AL, C_DIM, n); text_fit(FX, 13, x, y + 15, w - 5, AL, c, v); }
static void desk_top(float x, float y, float w, float h) {
  card(x, y, w, h);
  char b[96], o[64];
  const int L = sg_len();
  const float fw = (w - 24) / 5, fy = y + 55;
  double p, was, ch, yr;
  if (sel == PF) {
    p = sg_worth(); was = SG->tickWorth; yr = p / (sg_worth_at(L > 252 ? L - 252 : 0) ? sg_worth_at(L > 252 ? L - 252 : 0) : SG_START) - 1;
    sprintf(b, "Started with %s on %s", D(SG_START, 0), DT(0, true));
  } else {
    p = sg_price(sel); was = sg_prev(sel); yr = p / sg_close(sel, L > 252 ? L - 252 : 0) - 1;
    const Company *c = &sg_co[sel];
    if (c->div) sprintf(b, "%s · pays %.1f%% a year in dividends", sg_sector[c->s], c->div * 100); else sprintf(b, "%s · no dividend", sg_sector[c->s]);
  }
  ch = p / was - 1;
  const float pw = text_w(FX, 24, D(p, 2));
  text(FX, 24, x + w - 12, y + 19, AR, C_TEXT, D(p, 2));
  if (sel == PF) strcpy(o, "Your portfolio"); else sprintf(o, "%s (%s)", sg_co[sel].n, sg_co[sel].t);
  text_fit(FX, 18, x + 12, y + 18, w - pw - 34, AL, C_TEXT, o);
  sprintf(o, "%s (%s)", DP(p - was), P(ch));
  const float ow = text_w(FY, 13, o);
  text(FY, 13, x + w - 12, y + 38, AR, tint(ch), o); text_fit(FY, 13, x + 12, y + 38, w - ow - 34, AL, C_MUTE, b);
  if (sel == PF) {
    fact(x + 12, fy, fw, "Before", C_TEXT, D(was, 0)); fact(x + 12 + fw, fy, fw, "1 year", tint(yr), P(yr)); fact(x + 12 + 2 * fw, fy, fw, "Dividends", C_TEXT, D(SG->st.dividends, 0));
    fact(x + 12 + 3 * fw, fy, fw, "Trades", C_TEXT, N(SG->st.trades)); fact(x + 12 + 4 * fw, fy, fw, "Return", tint(p / SG_START - 1), P(p / SG_START - 1));
  } else {
    const Company *c = &sg_co[sel];
    int u = sg_days_to_report(sel);
    fact(x + 12, fy, fw, "Before", C_TEXT, D(was, 2)); fact(x + 12 + fw, fy, fw, "1 year", tint(yr), P(yr));
    if (c->div) sprintf(b, "%.1f%%", c->div * 100); else strcpy(b, "–");
    fact(x + 12 + 2 * fw, fy, fw, "Dividend", C_TEXT, b);
    if (c->s == S_CRYPTO) strcpy(b, "–"); else if (!u) strcpy(b, "Today"); else if (u == 1) strcpy(b, "Tomorrow"); else sprintf(b, "in %dd", u);
    fact(x + 12 + 3 * fw, fy, fw, "Earnings", C_TEXT, b);
    const SPos *ho = &SG->hold[sel], *sh = &SG->sh[sel];
    if (ho->qty > 0) { sprintf(b, "%s sh", N(ho->qty)); fact(x + 12 + 4 * fw, fy, fw, "You own", C_GOLD, b); }
    else if (sh->qty > 0) { sprintf(b, "short %s", N(sh->qty)); fact(x + 12 + 4 * fw, fy, fw, "You own", C_LILAC, b); }
    else fact(x + 12 + 4 * fw, fy, fw, "You own", C_TEXT, "–");
  }
  static const char *const rn[4] = {"3M", "1Y", "3Y", "All"}; static const int rd[4] = {63, 252, 756, 0};
  int cur = 0; for (int i = 0; i < 4; i++) if (rd[i] == range_) cur = i;
  int v = seg(x + 9, y + 82, 168, 25, rn, 4, cur, NULL);
  if (v >= 0) range_ = rd[v];
  double left = sg_secs(sg_next_move());
  bool soon = !paused && left < 5;
  if (paused) strcpy(b, "Paused"); else sprintf(b, "Next move in %ds", (int)ceil(left));
  float bw = text_w(FY, 13, b) + 18;
  soft(x + w - 10 - bw, y + 84, bw, 21, 10.5f, soon ? 0xf5c45126 : C_PAN2); text(FY, 13, x + w - 10 - bw / 2, y + 94.5f, AC, soon || paused ? C_GOLD : C_MUTE, b);
  chart(x + 11, y + 116, w - 19, h - 122);
}

// ---------- trading ----------
static const Col SIDE[6][2] = {{C_UP, 0x04150cff}, {C_DOWN, 0x2a060aff}, {C_PURP, 0x1b1040ff}, {C_PURP, 0x1b1040ff}, {C_GOLD, 0x2a1f00ff}, {C_GOLD, 0x2a1f00ff}};
static void desk_trade(float x, float y, float w, float h) {
  static const char *const sn[6] = {"Buy", "Sell", "Short", "Cover", "Call", "Put"};
  card(x, y, w, h);
  if (sel == PF) { text_wrap_mid(FY, 15, x + w / 2, y + h / 2 - 10, w - 40, 20, 3, C_DIM, "Pick a stock on the left to trade it."); return; }
  int v = seg(x + 9, y + 7, w - 18, 27, sn, options_() ? 6 : 4, side, SIDE);
  if (v >= 0) set_side(v);
  const double p = sg_price(sel), total = qty * p, prem = total * SG_PREMIUM;
  const SPos *o = &SG->hold[sel], *s = &SG->sh[sel];
  // how many: held down, − and + go faster and faster
  static int held;
  const float qy = y + 38;
  soft(x + 9, qy, 148, 30, 9, C_BG2);
  int step = 0;
  for (int k = 0; k < 2; k++) {
    float bx = x + 9 + k * 114, g = 0;
    ui_hot(bx, qy, 34, 30, &g, NULL);
    int m = ui_over(bx, qy, 34, 30);
    for (int i = 0; i < 4; i++) if (m >> i & 1 && pads[i].held & B_A && !modal) step = k ? 1 : -1;
    if (g > .02f) soft(bx, qy, 34, 30, 9, alpha(C_PAN2, g));
    rect(bx + 11, qy + 14, 12, 2, C_MUTE); if (k) rect(bx + 16, qy + 9, 2, 12, C_MUTE);
  }
  if (step) { held++; if (held == 1 || (held > 20 && held % 4 == 0)) { double by = held > 220 ? 1000 : held > 140 ? 100 : held > 70 ? 10 : 1; set_qty(by > 1 ? floor(qty / by) * by + step * by : qty + step); } } else held = 0;
  text_fit(FX, 16, x + 83, qy + 15, 76, AC, C_TEXT, N(qty));
  static const char *const pn[4] = {"1", "10", "100", "Max"};
  float pw = (w - 18 - 148 - 8) / 4;
  for (int i = 0; i < 4; i++) { float bx = x + 9 + 156 + i * pw, g = 0; if (ui_hot(bx + 2, qy + 2, pw - 4, 26, &g, NULL)) { preset = i; set_qty(i == 3 ? biggest() : i == 2 ? 100 : i ? 10 : 1); pack_sfx("click", 200); } soft(bx + 2, qy + 2, pw - 4, 26, 8, lerpc(C_PAN2, 0x41506eff, g)); text(FY, 14, bx + pw / 2, qy + 15, AC, lerpc(C_MUTE, 0xffffffff, g), pn[i]); }
  char a[96] = "", b[96] = "", g_[64];
  Col ac = C_MUTE;
  bool ok = qty > 0;
  const char *Q = N(qty), *t = sg_co[sel].t;
  if (side == T_BUY) { sprintf(g_, qty > 0 ? "Buy %s %s" : "Buy", Q, t); ok &= total <= SG->cash + 1e-6; sprintf(a, "Cash after: %s", D(SG->cash - total, 2)); if (total > SG->cash) ac = C_DOWN; }
  else if (side == T_SELL) { double gain = (p - o->cost) * qty; sprintf(g_, qty > 0 ? "Sell %s %s" : "Sell", Q, t); ok &= o->qty > 0 && qty <= o->qty; if (o->qty > 0 && qty > 0) { sprintf(a, "%s: %s", gain >= 0 ? "Profit" : "Loss", D(gain, 2)); ac = tint(gain); } }
  else if (side == T_SHORT) { double c = sg_collateral(); sprintf(g_, qty > 0 ? "Short %s %s" : "Short", Q, t); ok &= total <= c + 1e-6; sprintf(a, "Collateral left: %s", D(c - total, 2)); if (total > c) ac = C_DOWN; }
  else if (side == T_COVER) { double gain = (s->cost - p) * qty; sprintf(g_, qty > 0 ? "Cover %s %s" : "Cover", Q, t); ok &= s->qty > 0 && qty <= s->qty; if (s->qty > 0 && qty > 0) { sprintf(a, "%s: %s", gain >= 0 ? "Profit" : "Loss", D(gain, 2)); ac = tint(gain); } }
  else { const char *k = side == T_CALL ? "call" : "put"; if (qty > 0) sprintf(g_, "Buy %s on %s %s · %s", k, Q, t, D(prem, 2)); else sprintf(g_, "Buy %s", k); ok &= prem <= SG->cash + 1e-6; sprintf(a, "Premium %s · %d days", D(prem, 2), SG_OPT_DAYS); if (prem > SG->cash) ac = C_DOWN; }
  if (side >= T_CALL) sprintf(b, side == T_CALL ? "Pays (price − %s) per share if it rises in %d days" : "Pays (%s − price) per share if it falls in %d days", D(p, 2), SG_OPT_DAYS);
  else if (side == T_SHORT) sprintf(b, "Max: %s (cash is your collateral)", N(sg_max(sel, T_SHORT)));
  else if (side == T_COVER) { if (s->qty > 0) sprintf(b, "Short %s at %s", N(s->qty), D(s->cost, 2)); else strcpy(b, "No short position"); }
  else if (o->qty > 0) sprintf(b, "You own %s · avg %s", N(o->qty), D(o->cost, 2)); else sprintf(b, "Max affordable: %s", N(sg_max(sel, T_BUY)));
  text(FY, 13, x + 12, y + 79, AL, C_MUTE, "Total"); text(FX, 15, x + 50, y + 79, AL, C_TEXT, D(total, 2));
  float tw = text_w(FX, 15, D(total, 2));
  text_fit(FY, 13, x + w - 12, y + 79, w - 74 - tw, AR, ac, a); text_fit(FY, 13, x + 12, y + 96, w - 24, AL, C_DIM, b);
  if (button(x + 9, y + h - 42, w - 18, 34, g_, SIDE[side][0], SIDE[side][1], ok)) go();
}

// ---------- the right side ----------
static Col color_of(int i) { static const Col c[12] = {0x4f8cffff, 0x22c57aff, 0xf5c451ff, 0xff5c6cff, 0xa78bfaff, 0x38bdf8ff, 0xfb923cff, 0x34d399ff, 0xf472b6ff, 0xfacc15ff, 0x60a5faff, 0xc084fcff}; return c[i % 12]; }
static void arrows(float x, float y, int k) {                     // two small ones that scroll a list while they're held
  for (int d = 0; d < 2; d++) {
    float bx = x + d * 27, g = 0;
    bool on = d ? scroll_[k] < most[k] - .5f : scroll_[k] > .5f;
    if (on) ui_hot(bx, y, 25, 20, &g, NULL);
    int m = on ? ui_over(bx, y, 25, 20) : 0;
    for (int i = 0; i < 4; i++) if (m >> i & 1 && pads[i].held & (B_A | (pads[i].ir ? 0 : B_2)) && !modal) { scroll_[k] += d ? 5 : -5; break; }
    soft(bx, y, 25, 20, 6, lerpc(C_PAN2, 0x41506eff, g));
    Col c = on ? C_TEXT : 0xffffff22; float cx = bx + 12.5f, cy = y + 10;
    if (d) tri(cx - 5, cy - 3, cx + 5, cy - 3, cx, cy + 4, c); else tri(cx - 5, cy + 3, cx + 5, cy + 3, cx, cy - 4, c);
  }
}
static bool list_in(int k, float x, float y, float w, float h) {     // the D-pad and a held B scroll it, for a hand that's over it
  for (int i = 0; i < 4; i++) if (!modal && pads[i].ptr && pads[i].x > x && pads[i].x < x + w && pads[i].y > y && pads[i].y < y + h) {
    if (pads[i].held & B_UP) scroll_[k] -= 6;
    if (pads[i].held & B_DOWN) scroll_[k] += 6;
    if (pads[i].held & (B_UP | B_DOWN)) return true;
  }
  return false;
}
static bool over_list;
static void clamp_scroll(int k, float content, float h) { most[k] = content > h ? content - h : 0; if (scroll_[k] > most[k]) scroll_[k] = most[k]; if (scroll_[k] < 0) scroll_[k] = 0; }
static bool row_hot(float x, float y, float w, float h, float top, float bot, float *g) { *g = 0; if (y + h / 2 < top || y + h / 2 > bot) return false; ui_scrolled(0); return ui_hot(x, y < top ? top : y, w, h, g, NULL); }
static void portfolio(float x, float y, float w, float h) {
  card(x, y, w, h);
  const double hv = sg_holdings(), wo = sg_worth(), ret = wo / SG_START - 1, mv = wo - SG->tickWorth;
  text(FX, 12.5f, x + 12, y + 14, AL, C_MUTE, "PORTFOLIO"); arrows(x + w - 60, y + 4, 0);
  const struct { const char *n, *v; Col c; } k[4] = {{"Holdings", DS(hv), C_TEXT}, {"Total return", P(ret), tint(ret)}, {"Last update", DP(mv), tint(mv)}, {"Realised", DP(SG->st.realised), tint(SG->st.realised)}};
  line_h(x + 1, y + 28, w - 2); line_h(x + 1, y + 65, w - 2); line_h(x + 1, y + 102, w - 2); rect(x + w / 2, y + 28, 1, 74, C_LINE);
  for (int i = 0; i < 4; i++) { float bx = x + 12 + i % 2 * (w / 2), by = y + 29 + i / 2 * 37; text(FY, 12, bx, by + 10, AL, C_DIM, k[i].n); text_fit(FX, 14.5f, bx, by + 25, w / 2 - 18, AL, k[i].c, k[i].v); }
  // what it's made of: cash in grey, each share in its own colour
  int o[SG_N], n = 0;
  for (int i = 0; i < SG_N; i++) if (SG->hold[i].qty > 0) { int a = n++; double v = SG->hold[i].qty * sg_price(i); for (; a && SG->hold[o[a - 1]].qty * sg_price(o[a - 1]) < v; a--) o[a] = o[a - 1]; o[a] = i; }
  float ax = x + 12, aw = w - 24, used = 0; const double all = wo > 1 ? wo : 1;
  soft(ax, y + 109, aw, 6, 3, C_BG2);
  for (int i = -1; i < n; i++) { float part = (i < 0 ? SG->cash : SG->hold[o[i]].qty * sg_price(o[i])) / all * aw; if (part < 0) part = 0; if (used + part > aw) part = aw - used; if (part > 1) rect(ax + used, y + 109, part, 6, i < 0 ? 0x3a4760ff : color_of(o[i])); used += part; }
  const float top = y + 120, bot = y + h - 3;
  over_list |= list_in(0, x, top, w, bot - top);
  float yy = top - scroll_[0];
  const float from = yy;
  char a[96], b[96];
  gfx_clip(top, bot);
#define ROW(stock_, side_, name_, c_, tag_, l1, v_, l2, pl_, plp_) do { \
    float g; bool hit = row_hot(x + 2, yy, w - 4, 37, top, bot, &g); \
    if (g > .02f) { rect(x + 2, yy, w - 4, 37, alpha(C_PAN2, g)); } line_h(x + 2, yy, w - 4); \
    text(FX, 13.5f, x + 12, yy + 11, AL, c_, name_); float tx_ = x + 17 + text_w(FX, 13.5f, name_); const char *tg = tag_; \
    if (tg) { float q = text_w(FX, 11, tg) + 9; soft(tx_, yy + 4, q, 15, 4, alpha(c_, .2f)); text(FX, 11, tx_ + q / 2, yy + 11.5f, AC, c_, tg); tx_ += q + 5; } \
    const char *vv = v_; float vw = text_w(FX, 13, vv); text(FX, 13, x + w - 10, yy + 11, AR, C_TEXT, vv); text_fit(FY, 12, tx_, yy + 11.5f, x + w - 16 - vw - tx_, AL, C_MUTE, l1); \
    const char *pp = pl_; text_fit(FY, 12, x + w - 10, yy + 27, w * .55f, AR, tint(plp_), pp); text_fit(FY, 12, x + 12, yy + 27, w * .42f, AL, C_DIM, l2); \
    if (hit) { pick(stock_); set_side(side_); view = 0; pack_sfx("click", 200); } yy += 37; } while (0)
  for (int i = 0; i < SG->nopt; i++) { const SOpt *q = &SG->opt[i]; double v = sg_opt_value(q), d = v - q->premium; int e = q->expiry - SG->day; sprintf(a, "%s at %s", N(q->qty), D(q->strike, 2)); sprintf(b, "%d day%s left", e, e == 1 ? "" : "s"); ROW(q->i, side, sg_co[q->i].t, C_GOLD, q->put ? "PUT" : "CALL", a, D(v, 2), b, DP(d), d); }
  for (int i = 0; i < SG_N; i++) if (SG->sh[i].qty > 0) { const SPos *q = &SG->sh[i]; double p = sg_price(i), d = (q->cost - p) * q->qty; char c[64]; sprintf(a, "%s at %s", N(q->qty), D(q->cost, 2)); sprintf(b, "closes over %s", D(q->cost * 1.5, 2)); sprintf(c, "%s (%s)", DP(d), P((q->cost - p) / q->cost)); ROW(i, T_COVER, sg_co[i].t, C_LILAC, "SHORT", a, D(q->qty * p, 2), b, c, d); }
  for (int k_ = 0; k_ < n; k_++) { const int i = o[k_]; const SPos *q = &SG->hold[i]; double p = sg_price(i), v = q->qty * p, d = (p - q->cost) * q->qty; char c[64]; sprintf(a, "%s · avg %s", N(q->qty), D(q->cost, 2)); sprintf(b, "%.1f%%", v / all * 100); sprintf(c, "%s (%s)", DP(d), P(p / q->cost - 1)); ROW(i, side, sg_co[i].t, color_of(i), NULL, a, D(v, 2), b, c, d); }
  if (yy == from) text_wrap_mid(FY, 13, x + w / 2, top + 22, w - 30, 17, 2, C_DIM, "No shares yet. Pick a stock and press Buy.");
  gfx_clip(0, GH);
  clamp_scroll(0, yy - from, bot - top);
}
static void papers(float x, float y, float w, float h) {
  static const char *const n[2] = {"News", "Activity"};
  card(x, y, w, h);
  int v = seg(x + 7, y + 4, w - 74, 22, n, 2, tab, NULL);
  if (v >= 0) tab = v;
  const int k = 1 + tab;
  arrows(x + w - 60, y + 5, k);
  const float top = y + 29, bot = y + h - 3;
  over_list |= list_in(k, x, top, w, bot - top);
  float yy = top - scroll_[k];
  const float from = yy;
  gfx_clip(top, bot);
  if (!tab) for (int i = 0; i < SG->nnews; i++) {
    const SNews *q = &SG->news[i];
    static const char *const kn[] = {"", " · Rumour", " · Earnings", "", " · Markets", " · Sector", " · Insider info", " · Trouble"};
    const int e = q->kind == N_RUMOUR ? E_EAR : q->kind == N_TIP ? E_SPY : -1;
    const Col c = q->kind == N_RUMOUR ? C_GOLD : q->kind == N_TIP ? C_LILAC : q->kind == N_BUST ? C_DOWN : C_TEXT;
    const float in = e >= 0 ? 20 : 0, tw = w - 22 - in;
    const int ln = text_lines(FY, 13, tw, q->h);
    const float hh = ln * 16 + 23;
    if (yy + hh > top && yy < bot) {
      float g = 0;
      if (q->stock >= 0 && row_hot(x + 2, yy, w - 4, hh, top, bot, &g)) { if (sg_locked(q->stock)) sfx(S_BACK); else { pick(q->stock); view = 0; pack_sfx("click", 200); } }
      if (g > .02f) rect(x + 2, yy, w - 4, hh, alpha(C_PAN2, g));
      line_h(x + 2, yy, w - 4);
      if (e >= 0) emoji(e, x + 19, yy + 11, 15);
      text_wrap(FY, 13, x + 11 + in, yy + 11, tw, 16, 8, c, q->h);
      text(FY, 12, x + 11, yy + hh - 9, AL, C_DIM, DT(q->day, true)); text(FY, 12, x + 11 + text_w(FY, 12, DT(q->day, true)), yy + hh - 9, AL, C_DIM, kn[q->kind]);
      if (q->fx) text(FX, 12, x + w - 11, yy + hh - 9, AR, tint(q->fx), P(q->fx));
    }
    yy += hh;
  } else for (int i = 0; i < SG->nlog; i++) {
    const SLog *q = &SG->log[i];
    if (yy + 22 > top && yy < bot) { const char *m = DP(q->amt); float mw = text_w(FY, 12.5f, m); line_h(x + 2, yy, w - 4); text(FY, 12.5f, x + w - 10, yy + 11, AR, tint(q->amt), m); rich(12.5f, x + 11, yy + 11, w - 28 - mw, q->h); }
    yy += 22;
  }
  if (tab && !SG->nlog) text_wrap_mid(FY, 13, x + w / 2, top + 22, w - 30, 17, 2, C_DIM, "Your trades and dividends will show here.");
  gfx_clip(0, GH);
  clamp_scroll(k, yy - from, bot - top);
}

// ---------- windows ----------
static float dlg(float w, float h, const char *title, Col c) {       // returns where its left edge is; the window is centred
  rect(0, 0, gW, GH, 0x04070cc4);
  ui_block(false);
  float x = gW / 2 - w / 2, y = GH / 2 - h / 2;
  soft(x, y, w, h, 16, 0x2b3446ff); soft(x + 1.2f, y + 1.2f, w - 2.4f, h - 2.4f, 15, C_PANEL);
  if (title) text(FX, 24, x + 20, y + 28, AL, c, title);
  return x;
}
static void close_(void) { modal = M_NONE; ui_refocus(); }
static void tell(float x, float *y, float w, const char *b, const char *s) {       // a line of help: its bright first words, then the rest
  const bool wide = gW > 700;
  const float px = wide ? 14 : 13, lh = wide ? 17.5f : 16, bw = text_w(FX, px, b);
  circle(x + 3, *y, 2, C_MUTE);
  text(FX, px, x + 12, *y, AL, C_TEXT, b);
  // the rest starts on the same line
  char one[200]; const char *p = s; float room = w - 12 - bw - 6;
  int cut = 0;
  for (int i = 0; ; i++) if (s[i] == ' ' || !s[i]) { snprintf(one, sizeof one, "%.*s", i, s); if (text_w(FY, px, one) > room) break; cut = i; if (!s[i]) break; }
  snprintf(one, sizeof one, "%.*s", cut, s); text(FY, px, x + 12 + bw + 6, *y, AL, C_MUTE, one);
  p = s + cut; while (*p == ' ') p++;
  *y += lh;
  if (*p) *y += lh * text_wrap(FY, px, x + 12, *y, w - 12, lh, 5, C_MUTE, p);
  *y += wide ? 4 : 3;
}
static void intro(void) {
  const bool wide = gW > 700;
  float w = wide ? 700 : 608, h = 436, x = dlg(w, h, "Welcome to the", C_TEXT), y = GH / 2 - h / 2;
  text(FX, 24, x + 27 + text_w(FX, 24, "Welcome to the"), y + 28, AL, C_UP, "Stocks Game");
  float px = wide ? 14 : 13, lh = wide ? 17.5f : 16, yy = y + 57;
  yy += lh * text_wrap(FY, px, x + 20, yy, w - 40, lh, 5, C_MUTE, "You have $10,000 and a market of companies. Buy low, sell high and build the biggest fortune you can. The calendar runs fast, but prices and news only move every 15 trading days, about every 25 seconds, so you have time to think.") + 5;
  tell(x + 20, &yy, w - 40, "Read the news.", "Headlines move prices. Rumours arrive early and are right more often than not.");
  tell(x + 20, &yy, w - 40, "Earnings", "come twice a year, and some companies pay a dividend with them.");
  tell(x + 20, &yy, w - 40, "Reputation:", "your best net worth unlocks crypto at $25,000, half-price back-room deals at $50,000 and options at $100,000.");
  tell(x + 20, &yy, w - 40, "Short selling:", "bet on a fall, then cover. At 50% against you, the broker closes it for you.");
  tell(x + 20, &yy, w - 40, "The back room:", "tips that always come true, pump and dump, a loan shark and a bribe. Three convictions and it's a year in prison.");
  tell(x + 20, &yy, w - 40, "Daily challenge", "(in the menu): the same market for everyone who plays today, here and on the website. One year, one score.");
  tell(x + 20, &yy, w - 40, "Buttons:", "point and press A. Or + Pad up and down for a stock, left and right for buy or sell, B for how many, 1 for the most you can, 2 to trade, + to pause, − for the back room.");
  ui_first();
  if (button(x + w / 2 - 110, y + h - 46, 220, 34, SG->intro ? "Back to the market" : "Open the market", C_UP, 0x04150cff, true) || any.down & (B_B | B_HOME)) { if (!SG->intro) { SG->intro = true; dirty = true; } close_(); }
}
static bool deal(float x, float *y, float w, int e, const char *t, const char *d, const char *meta, const char *b1, bool on1, const char *b2, bool on2, int *hit) {
  const bool wide = gW > 700;
  const float h = 78, aw = wide ? 128 : 112, tw = w - aw - 34;
  soft(x, *y, w, h, 11, 0x2b3446ff); soft(x + 1, *y + 1, w - 2, h - 2, 10, C_BG2);
  emoji(e, x + 20, *y + 15, 18); text(FX, 15, x + 34, *y + 15, AL, C_TEXT, t);
  text_wrap(FY, 12.5f, x + 12, *y + 32, tw, 15, 3, C_MUTE, d); text_fit(FY, 12.5f, x + 12, *y + h - 11, tw, AL, C_TEXT, meta);
  *hit = 0;
  if (b2) { if (quiet(x + w - aw - 10, *y + 9, aw, 28, b1, on1)) *hit = 1; if (quiet(x + w - aw - 10, *y + h - 37, aw, 28, b2, on2)) *hit = 2; }
  else if (button(x + w - aw - 10, *y + h / 2 - 16, aw, 32, b1, C_UP, 0x04150cff, on1)) *hit = 1;
  *y += h + 6;
  return *hit;
}
static void back_room(void) {
  const bool wide = gW > 700;
  float w = wide ? 640 : 608, h = 452, x = dlg(w, h, "The back room", C_TEXT), y = GH / 2 - h / 2, yy = y + 74;
  char m[120], d[200];
  int k;
  text_fit(FY, 12.5f, x + w - 20, y + 22, 300, AR, C_MUTE, "The market is paused while you're in here.");
  sprintf(m, "Heat %d · convictions %d of 3", SG->heat, SG->busts); text(FX, 13, x + w - 20, y + 39, AR, SG->heat ? C_LILAC : C_DIM, m);
  text_fit(FY, 12.5f, x + 20, y + 58, w - 40, AL, C_MUTE, "Every deal raises your heat, and the chance of being caught. Three convictions and you go to prison.");
  const double tp = sg_tip_price(), pp = sg_pump_price(), bp = sg_bribe_price(), lm = sg_loan_max(), risk = sg_tip_risk();
  ui_first();
  sprintf(m, "Price %s · caught %d%%", D(tp, 0), (int)lround(risk * 100));
  if (deal(x + 14, &yy, w - 28, E_SPY, "Insider info", "A tip about something that is going to happen: a deal, a scandal, a report or a crash. Tips always come true.", m, "Buy a tip", SG->cash >= tp, NULL, false, &k)) {
    int s = -1, dir = 0;
    close_();
    if (sg_buy_tip(&s, &dir) && s >= 0 && !sg_locked(s)) { pick(s); set_side(dir > 0 ? T_BUY : dir < 0 ? (SG->hold[s].qty > 0 ? T_SELL : T_SHORT) : T_BUY); if (dir) set_qty(biggest()); view = 0; }
    dirty = true; return;
  }
  sprintf(d, "Pay a crew to spread fake rumours about %s. It climbs for three market updates, then collapses on the fourth.", sel == PF ? "the selected stock" : sg_co[sel].n);
  sprintf(m, "Price %s · caught %d%%", D(pp, 0), (int)lround((risk + .05 < .7 ? risk + .05 : .7) * 100));
  if (deal(x + 14, &yy, w - 28, E_HORN, "Pump and dump", d, m, sg_pumping() ? "Running" : sel == PF ? "No stock" : "Start the pump", sel != PF && SG->cash >= pp && !sg_pumping(), NULL, false, &k)) {
    close_();
    if (sg_pump(sel)) { set_side(T_BUY); set_qty(biggest()); view = 0; }
    dirty = true; return;
  }
  sprintf(m, "Owed %s · can borrow up to %s", D(SG->debt, 0), D(lm, 0));
  {
    // three buttons here
    const float dh = 78, aw = wide ? 128 : 112, by = yy;
    deal(x + 14, &yy, w - 28, E_SHARK, "Loan shark", "Cash now. 2% interest a week, compounding. Keep it over six months, or sink below what you owe, and he sells everything you own.", m, NULL, false, "", false, &k);
    const float bx = x + 14 + w - 28 - aw - 10, bh = (dh - 14) / 3;
    soft(bx - 2, by + 4, aw + 4, dh - 8, 6, C_BG2);
    for (int i = 0; i < 3; i++) if (quiet(bx, by + 6 + i * (bh + 1), aw, bh - 1, i == 0 ? "Borrow 25%" : i == 1 ? "Borrow 100%" : "Pay him back", i < 2 ? lm >= 500 : SG->debt > 0 && SG->cash > 0)) { close_(); if (i < 2) sg_borrow(i ? 1 : .25); else sg_repay(); dirty = true; return; }
  }
  sprintf(m, "Price %s · leaks 20%% of the time", D(bp, 0));
  if (deal(x + 14, &yy, w - 28, E_CASE, "Bribe the regulator", "Your heat drops to zero, unless the bribe leaks: then it counts as a conviction, and the fine is doubled.", m, "Pay the bribe", SG->cash >= bp && SG->heat, NULL, false, &k)) { close_(); sg_bribe(); dirty = true; return; }
  if (quiet(x + w / 2 - 90, y + h - 39, 180, 29, "Leave", true) || any.down & (B_B | B_HOME | B_MINUS)) close_();
}
static void goals_(void) {
  const bool wide = gW > 700;
  float w = wide ? 680 : 608, h = 356, x = dlg(w, h, "Milestones", C_TEXT), y = GH / 2 - h / 2;
  char b[160];
  sprintf(b, "Net worth %s · best %s · %s trades · %s in dividends", D(sg_worth(), 2), D(SG->st.best, 2), N(SG->st.trades), D(SG->st.dividends, 2));
  text_fit(FY, 14, x + 20, y + 54, w - 40, AL, C_MUTE, b);
  const float cw = (w - 40 - 24) / 4, ch = 104;
  for (int i = 0; i < SG_GOALS; i++) {
    const Goal *g = &sg_goal[i];
    const bool got = SG->goals >> i & 1;
    float bx = x + 20 + i % 4 * (cw + 8), by = y + 74 + i / 4 * (ch + 8);
    soft(bx, by, cw, ch, 10, got ? 0x7d6a3dff : 0x232b39ff); soft(bx + 1, by + 1, cw - 2, ch - 2, 9, C_BG2);
    emoji(got ? E_CUP : E_LOCK, bx + 20, by + 18, 19); text_fit(FX, 14, bx + 10, by + 40, cw - 18, AL, got ? C_GOLD : C_TEXT, g->name); text_fit(FY, 12.5f, bx + 10, by + 57, cw - 18, AL, C_MUTE, g->desc);
    if (g->unlock) text_wrap(FY, 12.5f, bx + 10, by + 75, cw - 18, 15, 2, C_LILAC, g->unlock);
  }
  ui_first();
  if (quiet(x + w / 2 - 90, y + h - 46, 180, 33, "Close", true) || any.down & (B_B | B_HOME)) close_();
}
static void menu(void) {
  float w = 520, h = 386, x = dlg(w, h, "Menu", C_TEXT), y = GH / 2 - h / 2, yy = y + 84;
  char b[200];
  sprintf(b, "%s · day %d · %s trades · realised %s · best net worth %s", SG->daily[0] ? "Daily challenge" : "Career", SG->day + 1, N(SG->st.trades), D(SG->st.realised, 0), D(SG->st.best, 0));
  text_fit(FY, 14, x + 20, y + 54, w - 40, AL, C_MUTE, b);
  const struct { const char *t, *s, *b; } r[5] = {
    {SG->daily[0] ? "Back to your career" : "Daily challenge", NULL, SG->daily[0] ? "Career" : "Play today's"},
    {"How to play", NULL, "Show"}, {"Start over", SG->daily[0] ? "Today's challenge, from day 1" : "Your portfolio, cash and history are wiped", "Restart"},
    {"Leave", "Your game is saved as you play", "Leave"}, {"", NULL, "Back to the market"}};
  for (int i = 0; i < 4; i++) {
    line_h(x + 20, yy - 8, w - 40);
    const char *s = r[i].s;
    if (!i && !SG->daily[0]) { if (X.best_day[0]) sprintf(b, "Same market for everyone today. Your best ever: %s", D(X.best, 0)); else strcpy(b, "Same market for everyone today, one year, one score"); s = b; }
    text(FX, 16, x + 20, yy + (s ? 9 : 18), AL, C_TEXT, r[i].t); if (s) text_fit(FY, 13, x + 20, yy + 28, w - 180, AL, C_MUTE, s);
    if (i == 1) ui_first();
    if (i == 2 ? button(x + w - 146, yy + 2, 126, 33, r[i].b, 0x4a2632ff, C_DOWN, true) : i == 0 ? button(x + w - 146, yy + 2, 126, 33, r[i].b, C_GOLD, 0x2a1f00ff, true) : quiet(x + w - 146, yy + 2, 126, 33, r[i].b, true)) {
      if (i == 0) { if (SG->daily[0]) to_career(); else to_daily(); return; }
      if (i == 1) { show(M_INTRO); return; }
      if (i == 2) { show(M_RESET); return; }
      keep(); scene_go(shop_home); return;
    }
    yy += 56;
  }
  if (button(x + w / 2 - 120, y + h - 47, 240, 34, r[4].b, C_UP, 0x04150cff, true) || any.down & (B_B | B_HOME | B_PLUS)) { any.down &= ~B_PLUS; close_(); }
}
static void reset_(void) {
  float w = 440, h = 180, x = dlg(w, h, NULL, 0), y = GH / 2 - h / 2;
  text(FX, 21, gW / 2, y + 36, AC, C_TEXT, SG->daily[0] ? "Restart today's challenge?" : "Start over?");
  text_wrap_mid(FY, 14, gW / 2, y + 66, w - 50, 19, 3, C_MUTE, SG->daily[0] ? "It begins again from day 1." : "Your portfolio, cash and history will be wiped.");
  ui_first();
  if (quiet(x + 20, y + h - 52, w / 2 - 26, 36, "Keep playing", true) || any.down & (B_B | B_HOME)) { close_(); return; }
  if (button(x + w / 2 + 6, y + h - 52, w / 2 - 26, 36, "Start over", C_DOWN, 0x2a060aff, true)) {
    if (SG == &daily) { char d[12]; today(d); sg_new(&daily, d); begin(&daily); } else { sg_new(&career, NULL); career.intro = true; begin(&career); say("New game. $10,000 in cash.", K_GOLD, ""); }
    keep();
  }
}
static void report_(void) {
  const SReport *r = &sg_rep_year;
  float w = gW > 700 ? 600 : 590, h = r->final ? 400 : 356, x = dlg(w, h, r->title, C_TEXT), y = GH / 2 - h / 2, yy = y + 74;
  char b[96];
  if (r->final) { int Y, M, D_; static const char *const mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}; Y = M = D_ = 1; sscanf(SG->daily, "%d-%d-%d", &Y, &M, &D_); sprintf(b, "Daily challenge · %d %s %d", D_, mon[(M + 11) % 12], Y); }
  else sprintf(b, "%s to %s", DT(r->fromDay, true), DT(r->toDay, true));
  text(FY, 14, x + 20, y + 54, AL, C_MUTE, b);
  if (r->final) {
    int e = r->ret >= 2 ? E_BULL : r->ret >= .75 ? E_SHARK : r->ret >= .2 ? E_CHART : r->ret >= 0 ? E_SEED : E_WINGS;
    const char *s = r->ret >= 2 ? "Wolf of Wall Street" : r->ret >= .75 ? "Shark" : r->ret >= .2 ? "Trader" : r->ret >= 0 ? "Rookie" : "Wiped out";
    float tw = text_w(FX, 24, s); emoji(e, gW / 2 - tw / 2 - 8, yy + 12, 27); text(FX, 24, gW / 2 + 12, yy + 12, AC, C_GOLD, s); yy += 42;
  }
  const double beat = r->ret - r->mkt;
  char bn[48], wn[48];
  sprintf(bn, r->ntrades ? "Best: %s" : "Best trade", r->best.what); sprintf(wn, r->ntrades ? "Worst: %s" : "Worst trade", r->worst.what);
  const struct { const char *v, *n; Col c; } g[9] = {{D(r->worth, 0), "Net worth", C_TEXT}, {P(r->ret), r->final ? "Score" : "Your return", tint(r->ret)}, {P(r->mkt), "The market", tint(r->mkt)}, {P(beat), "Beat the market by", tint(beat)}, {N(r->trades), "Trades", C_TEXT}, {D(r->div, 0), "Dividends", C_TEXT},
    {D(r->fines, 0), "Fines", r->fines ? C_DOWN : C_TEXT}, {r->ntrades ? D(r->best.gain, 0) : "–", bn, r->ntrades ? tint(r->best.gain) : C_TEXT}, {r->ntrades ? D(r->worst.gain, 0) : "–", wn, r->ntrades ? tint(r->worst.gain) : C_TEXT}};
  const float cw = (w - 40 - 16) / 3;
  for (int i = 0; i < 9; i++) { float bx = x + 20 + i % 3 * (cw + 8), by = yy + i / 3 * 70; soft(bx, by, cw, 62, 10, 0x232b39ff); soft(bx + 1, by + 1, cw - 2, 60, 9, C_BG2); text_fit(FX, 19, bx + 12, by + 22, cw - 20, AL, g[i].c, g[i].v); text_fit(FY, 13, bx + 12, by + 44, cw - 20, AL, C_MUTE, g[i].n); }
  ui_first();
  if (button(x + w / 2 - 120, y + h - 48, 240, 35, r->final ? "Back to your career" : "Continue", C_UP, 0x04150cff, true) || any.down & B_B) { if (r->final) to_career(); else { close_(); paused = false; } }
}
static void prison_(void) {
  float w = 480, h = 290, y = GH / 2 - h / 2;
  dlg(w, h, NULL, 0);
  text(FX, 32, gW / 2, y + 44, AC, C_DOWN, "Prison");
  text_wrap_mid(FY, 15, gW / 2, y + 84, w - 60, 20, 4, C_MUTE, "Three convictions. You serve a year. Your shares sit untouched while the market moves on without you.");
  text(FY, 15, gW / 2 - 6, y + 160, AR, C_MUTE, "Net worth going in"); text(FX, 16, gW / 2 + 6, y + 160, AL, C_TEXT, D(sg_prison_in, 0));
  text(FY, 15, gW / 2 - 6, y + 184, AR, C_MUTE, "Net worth coming out"); text(FX, 16, gW / 2 + 6, y + 184, AL, tint(sg_prison_out - sg_prison_in), D(sg_prison_out, 0));
  ui_first();
  if (button(gW / 2 - 110, y + h - 56, 220, 37, "Walk free", C_UP, 0x04150cff, true) || any.down & B_B) { close_(); paused = false; }
}

// ---------- messages ----------
static void messages(float dt) {
  const bool wide = gW > 700;
  const float w = wide ? 222 : 300, x = wide ? gW - 18 - w : gW - 12 - w;
  float y = wide ? 460 : 66;
  for (int i = 0; i < ntoasts; i++) {
    Toast *t = &toasts[i];
    char cd[48] = "";
    if (t->until >= 0) {
      double left = sg_secs(t->until), up = t->climb >= 0 ? sg_secs(t->climb) : 0;
      if (left <= 0) { t->until = -1; t->left = 4.5f; }
      else if (t->climb < 0) sprintf(cd, "Lands in %ds", (int)ceil(left)); else if (up > 0) sprintf(cd, "Climbs in %ds, falls in %ds", (int)ceil(up), (int)ceil(left)); else sprintf(cd, "Collapses in %ds", (int)ceil(left));
      if (!modal && t->left > 0) t->left -= dt;                  // a tip stays until it lands, but makes itself small
      if (t->left < .01f) t->left = .005f;
    } else if (!modal) t->left -= dt;
    if (t->left <= 0) { memmove(t, t + 1, (--ntoasts - i) * sizeof *t); i--; continue; }
    if (i > 2) break;
    if (t->until >= 0 && t->left < .01f) {
      if (wide) y -= 24;
      soft(x, y, w, 24, 8, C_LILAC); soft(x + 4, y, w - 4, 24, 7, 0x1d2338ff); text_fit(FY, 13, x + w - 9, y + 12, w * .62f, AR, C_LILAC, cd); text_fit(FX, 13, x + 13, y + 12, w * .33f, AL, C_TEXT, t->climb >= 0 ? "Pump" : "Tip");
      y += wide ? -6 : 30;
      continue;
    }
    const int ln = text_lines(FX, 13.5f, w - 24, t->t), ls = t->s[0] ? text_lines(FY, 12.5f, w - 24, t->s) : 0;
    const float h = 16 + ln * 17 + ls * 15 + (cd[0] ? 16 : 0);
    const Col c = t->until >= 0 ? C_LILAC : t->kind == K_UP ? C_UP : t->kind == K_DOWN ? C_DOWN : t->kind == K_GOLD ? C_GOLD : C_BLUE;
    if (wide) y -= h;
    if (ui_hot(x, y, w, h, NULL, NULL) && !modal) t->left = t->until >= 0 ? .005f : 0;
    soft(x - 2, y - 2, w + 4, h + 4, 12, 0x05070c88); soft(x, y, w, h, 10, c); soft(x + 4, y, w - 4, h, 9, t->until >= 0 ? 0x1d2338ff : 0x202a3eff);
    float yy = y + 16;
    yy += 17 * text_wrap(FX, 13.5f, x + 14, yy, w - 24, 17, 3, C_TEXT, t->t);
    if (ls) yy += 15 * text_wrap(FY, 12.5f, x + 14, yy, w - 24, 15, 6, C_MUTE, t->s);
    if (cd[0]) text(FX, 12.5f, x + 14, yy, AL, C_LILAC, cd);
    y += wide ? -7 : h + 7;
  }
}

// ---------- the game ----------
static void buttons(void) {                                       // everything without pointing
  const int sides = options_() ? 6 : 4;
  if (!over_list) {
    if (any.repeat & B_UP) { int i = sel; do i--; while (i >= 0 && sg_locked(i)); if (sel > PF) { pick(i); pack_sfx("click", 150); } }
    if (any.repeat & B_DOWN) { int i = sel + 1; while (i < SG_N && sg_locked(i)) i++; if (i < SG_N) { pick(i); pack_sfx("click", 150); } }
    if (any.down & B_LEFT) { set_side((side + sides - 1) % sides); pack_sfx("click", 150); }
    if (any.down & B_RIGHT) { set_side((side + 1) % sides); pack_sfx("click", 150); }
  }
  for (int i = 0; i < 4; i++) if (!pads[i].ptr && pads[i].down & (B_A | B_2)) { go(); break; }
  if (any.down & B_B) next_preset();
  if (any.down & B_1) { preset = 3; set_qty(biggest()); pack_sfx("click", 200); }
  if (any.down & (B_C | B_Z)) view ^= 1;
  if (any.down & B_PLUS) { paused = !paused; pack_sfx("click", 200); }
  if (any.down & B_MINUS) show(M_BACK);
  if (any.down & B_HOME) show(M_MENU);
}
static void run(float dt) {
  since += dt;
  if (modal || paused || SG->done) return;
  sg_frac += dt / SG_DAY_SECS;
#ifdef TRACE
  if (any.held & B_1 && any.down & B_B) SG->cash += 120000;       // for tests: rich
  if (any.held & B_1 && any.held & B_2) sg_frac += .34;           // for tests: fast
#endif
  if (sg_frac < .9999) return;
  sg_close_day();
  if (!SG->done) sg_start_day(); else sg_frac = 0;
  if (sg_next_move() == SG->day || SG->done) dirty = true;        // kept after every move of the market, not every day: memory wears out
}

void stocks_scene(void) {
  static bool open;
  static u64 last;
  if (!pack_use(pack_stocks_bin)) { rect(0, 0, gW, GH, C_BG); ui_spinner(gW / 2, GH / 2, 26, C_UP); open = false; return; }
  const u64 t = gettime();
  if (!open) {
    open = true; last = t;
    pack_tex(&t_emoji, "emoji"); pack_tex(&t_disp, "disp"); pack_tex(&t_body, "body");
    font_pack(FX, &t_disp, pack_data("disp.g", NULL)); font_pack(FY, &t_body, pack_data("body.g", NULL));
    sg_random = dice; sg_toast = toast_add; sg_sound = sound;
    if (file_read("stockset", &X, sizeof X) != sizeof X || X.magic != F_MAGIC) { memset(&X, 0, sizeof X); X.magic = F_MAGIC; }
    if (file_read("stockday", &daily, sizeof daily) != sizeof daily || !good(&daily)) memset(&daily, 0, sizeof daily);
    if (daily.st.best > X.rep) X.rep = daily.st.best;
    sg_rep = X.rep;
#ifdef TRACE
    SYS_Report("STOCKS %d of %d\n", file_read("stocks", &career, sizeof career), sizeof career);
#endif
    if (file_read("stocks", &career, sizeof career) != sizeof career || !good(&career)) sg_new(&career, NULL);
    begin(&career);
    memset(shown, 0, sizeof shown);
    if (!career.intro) show(M_INTRO);
  }
  float dt = ticks_to_microsecs(t - last) / 1e6f;
  last = t; now += dt;
  if (dt > .1f) dt = .1f;
  input_sideways(true); input_sticks(false); ui_nav(modal != M_NONE);
  run(dt);
  if (X.rep > sg_rep) sg_rep = X.rep;
  if (sg_events && !modal) {
    if (sg_events & E_PRISON) show(M_PRISON);
    else if (sg_events & E_FINAL) { if (sg_rep_year.worth > X.best || !X.best_day[0]) { X.best = sg_rep_year.worth; strcpy(X.best_day, SG->daily); } dirty = true; show(M_REPORT); }
    else show(M_REPORT);
    sg_events = 0;
  }
  if (dirty && since > 3) keep();

  rect(0, 0, gW, GH, C_BG);
  const bool wide = gW > 700;
  if (!modal) { const int was = modal; buttons(); if (modal != was) { any.down = 0; for (int i = 0; i < 4; i++) pads[i].down = 0; } }
  const int open_ = modal;                                        // a window opened by a button in this frame is drawn in the next
  ui_block(open_);
  over_list = false;
  header();
  const float y = 64, h = 402;
  if (wide) {
    market(18, y, 222, h);
    const float mx = 249, rw = 222, mw = gW - 18 - rw - 9 - mx;
    desk_top(mx, y, mw, h - 158); desk_trade(mx, y + h - 150, mw, 150);
    portfolio(gW - 18 - rw, y, rw, 236); papers(gW - 18 - rw, y + 244, rw, h - 244);
  } else {
    market(12, y, 212, h);
    const float mx = 232, mw = gW - 12 - mx;
    if (view) { portfolio(mx, y, mw, 222); papers(mx, y + 230, mw, h - 230); } else { desk_top(mx, y, mw, h - 158); desk_trade(mx, y + h - 150, mw, 150); }
  }
  messages(dt);
  if (open_ == modal) switch (modal) {
    case M_INTRO: intro(); break; case M_BACK: back_room(); break; case M_GOALS: goals_(); break; case M_MENU: menu(); break;
    case M_REPORT: report_(); break; case M_PRISON: prison_(); break; case M_RESET: reset_(); break;
  }
  ui_block(false);
}
