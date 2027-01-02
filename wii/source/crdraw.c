#include "cr.h"
#include "assets.h"
#include "pic.h"
#include <math.h>
#include <ogc/lwp_watchdog.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Spr crUnit[CR_CARDS + CR_TOKENS], crKing, crPrin, crFly;
static Tex font, body, disc, softt, pic[CR_CARDS], emo, ico, ch[CR_CHESTS][2], isles[CR_ARENAS], tow[2][SKINS + 1][2], field;
static int field_is = -1; static bool up;
const Col crRar[4][2] = {{0xe8f0f8ff, 0x8fa6c0ff}, {0xffd7a0ff, 0xe0782aff}, {0xf0c8ffff, 0x9a40d8ff}, {0xffe57aff, 0xc890ffff}}, crRarTag[4] = {0x3d7ad0ff, 0xe0782aff, 0x9a40d8ff, 0x2ab8b0ff};

double secs(void) { return ticks_to_microsecs(gettime()) / 1e6; }
static u16 be(const u8 *b) { return b[0] << 8 | b[1]; }
static void sheet(Spr *s, const char *n) {
  int len; const u8 *b = pack_data(n, &len); s->ok = false;
  if (!b || memcmp(b, "SPR1", 4)) return;
  const int w = be(b + 4), h = be(b + 6);
  s->n = b[8]; s->ns = b[9]; s->na = b[10]; s->src = b[11]; memcpy(&s->speed, b + 12, 4); s->frames = be(b + 16); s->r = (const s16 (*)[6])(b + 32);
  const u8 *pal = b + ((32 + s->frames * 12 + 31) & ~31);
  for (int k = 0; k < 2; k++) tex_ci8(&s->t[k], pal + 1024, pal + k * 512, w, h);
  s->ok = true;
}
bool cr_art(void) {
  if (!pack_use(pack_cr_bin)) { up = false; return false; }
  if (!up) {
    char n[16];
    pack_tex(&font, "lil"); pack_tex(&body, "body"); pack_tex(&disc, "disc"); pack_tex(&softt, "soft"); pack_tex(&emo, "emoji"); pack_tex(&ico, "icons");
    for (int i = 0; i < CR_CARDS + CR_TOKENS; i++) { snprintf(n, sizeof n, "u%d", i < CR_CARDS ? i : CR_TOKEN0 + i - CR_CARDS); sheet(&crUnit[i], n); }
    for (int i = 0; i < CR_CARDS; i++) { snprintf(n, sizeof n, "c%d", i); pack_tex(&pic[i], n); }
    for (int i = 0; i < CR_ARENAS; i++) { snprintf(n, sizeof n, "isle%d", i); pack_tex(&isles[i], n); }
    for (int i = 0; i < CR_CHESTS; i++) for (int o = 0; o < 2; o++) { snprintf(n, sizeof n, "ch%d%d", i, o); pack_tex(&ch[i][o], n); }
    for (int k = 0; k < 2; k++) { for (int i = 0; i < SKINS; i++) for (int t = 0; t < 2; t++) { snprintf(n, sizeof n, "t%c%d%d", k ? 'k' : 'p', i, t); pack_tex(&tow[k][i][t], n); } pack_tex(&tow[k][SKINS][0], k ? "tkx" : "tpx"); }
    sheet(&crKing, "king"); sheet(&crPrin, "princess"); sheet(&crFly, "fly"); up = true; field_is = -1;
  }
  font_pack(FX, &font, pack_data("lil.g", NULL)); font_pack(FY, &body, pack_data("body.g", NULL));
  return true;
}
void cr_art_free(void) { if (field.w) { GX_DrawDone(); pic_field_free(&field); } field_is = -1; up = false; }
Tex *cr_field(int a) {
  static const char *const T[CR_ARENAS] = {"grass", "grass", "bone", "dry", "magic", "dry", "grass", "snow", "jungle", "lava", "legend"}; static const s8 same[CR_ARENAS] = {0, 0, 2, 3, 4, 3, 0, 7, 8, 9, 10};
  if (a < 0) a = 0; if (a >= CR_ARENAS) a = CR_ARENAS - 1;
  if (field_is != same[a]) { char n[16]; int len; snprintf(n, sizeof n, "bg.%s", T[a]); const u8 *j = pack_data(n, &len); if (j && pic_field(&field, j, len)) field_is = same[a]; }
  return field_is < 0 ? NULL : &field;
}
Tex *cr_tower(bool king, int skin, int team) { return skin < 0 ? &tow[king][SKINS][0] : &tow[king][skin < SKINS ? skin : 0][team]; }

void spr(const Spr *s, int f, int team, float x, float y, float k, bool flip, Col c) {
  if (!s->ok || f < 0 || f >= s->frames) return;
  const s16 *r = s->r[f]; const float m = k / 18, W = s->t[team].w, H = s->t[team].h; float x0 = x + r[4] * m, y0 = y + r[5] * m, x1 = x0 + r[2] * m, y1 = y0 + r[3] * m;
  if (flip) { x0 = x - r[4] * m; x1 = x0 - r[2] * m; }
  float p[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  tex_part((Tex *)&s->t[team], p, r[0] / W, r[1] / H, (r[0] + r[2]) / W, (r[1] + r[3]) / H, c);
}
void spr_turn(const Spr *s, int f, float x, float y, float k, float a, Col c) {
  if (!s->ok || f < 0 || f >= s->frames) return;
  const s16 *r = s->r[f]; const float m = k / 18, W = s->t[0].w, H = s->t[0].h, co = cosf(a), si = sinf(a); float p[4][2];
  for (int i = 0; i < 4; i++) { const float u = (i == 1 || i == 2 ? r[4] + r[2] : r[4]) * m, v = ((i > 1 ? r[5] + r[3] : r[5]) + 27) * m; p[i][0] = x + u * co - v * si; p[i][1] = y + u * si + v * co; }
  tex_part((Tex *)&s->t[0], p, r[0] / W, r[1] / H, (r[0] + r[2]) / W, (r[1] + r[3]) / H, c);
}
void ell(float x, float y, float rx, float ry, Col c) { mask_draw(&disc, x - rx, y - ry, rx * 2, ry * 2, c); }
void soft(float x, float y, float rx, float ry, float a) { if (rx < .5f || ry < .5f) return; mask_draw(&softt, x - rx, y - ry, rx * 2, ry * 2, 0x0f190a00 | (u32)(a * 255)); }
void ring(float x, float y, float rx, float ry, float w, Col c, float a0, float a1) {
  float p[33][2]; const int n = (int)ceilf(fabsf(a1 - a0) / 6.2832f * 32); if (n < 1) return;
  gfx_once(true); for (int i = 0; i <= n; i++) { const float a = a0 + (a1 - a0) * i / n; p[i][0] = x + cosf(a) * rx; p[i][1] = y + sinf(a) * ry; } stroke((const float (*)[2])p, n + 1, w, c, NULL); gfx_once(false);
}
void ln(float x0, float y0, float x1, float y1, float w, Col c) { const float p[2][2] = {{x0, y0}, {x1, y1}}; stroke(p, 2, w, c, NULL); }

void lt(float px, float x, float y, Align a, Col c, const char *s) {
  const float o = fmaxf(1, px * .055f); const Col d = (CINK & ~255u) | (c & 255);
  static const s8 D[6][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, 2}, {0, -1}};
  for (int i = px < 13 ? 2 : 0; i < (px < 13 ? 5 : 6); i++) text(FX, px, x + D[i][0] * o, y + D[i][1] * o, a, d, s);
  text(FX, px, x, y, a, c, s);
}
void ltf(float px, float x, float y, Align a, Col c, const char *f, ...) { char b[160]; va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v); lt(px, x, y, a, c, b); }
void lt_fit(float px, float x, float y, float w, Align a, Col c, const char *s) { const float t = text_w(FX, px, s); lt(t > w ? px * w / t : px, x, y, a, c, s); }
int lt_wrap(float px, float x, float y, float w, float line, int max, Col c, const char *s, bool mid) {
  int n = 0; const float o = fmaxf(1, px * .055f); const Col d = (CINK & ~255u) | (c & 255);
  for (int k = 0; k < 3; k++) { const float dx = k == 0 ? -o : k == 1 ? o : 0, dy = k == 2 ? 2 * o : k ? 0 : 0; if (mid) text_wrap_mid(FX, px, x + dx, y + dy, w, line, max, d, s); else text_wrap(FX, px, x + dx, y + dy, w, line, max, d, s); }
  n = mid ? text_wrap_mid(FX, px, x, y, w, line, max, c, s) : text_wrap(FX, px, x, y, w, line, max, c, s); return n;
}

void box2(float x, float y, float w, float h, float r, Col edge, Col top, Col bot) { rrect(x, y, w, h, r, edge, edge); rrect(x + 2, y + 2, w - 4, h - 4, fmaxf(1, r - 2), top, bot); }
void panel_(float x, float y, float w, float h) { rrect(x, y + 4, w, h, 10, 0x0a0a1470, 0x0a0a1470); box2(x, y, w, h, 10, 0x0a2a4aff, 0x2a6aa8ff, 0x1d4f82ff); rect(x + 9, y + 2, w - 18, 2, 0xffffff38); }
void backdrop(void) {
  rect(0, 0, gW, GH, 0x1b5a98ff); ell(gW / 2, 190, gW * .75f, 420, 0x2a78c430); ell(gW / 2, 170, gW * .5f, 280, 0x2f80cc40);
  for (int j = -1; j < 9; j++) for (int i = -1; i < 16; i++) { const float x = i * 60 + (j & 1) * 30, y = j * 60; tri(x + 30, y, x + 60, y + 30, x + 30, y + 60, 0xffffff09); tri(x + 30, y, x + 30, y + 60, x, y + 30, 0xffffff09); }
}
void dim(float a) { rect(0, 0, gW, GH, 0x050c1900 | (u32)(a * 255)); }
static const Col BC[5][3] = {{0xffe36aff, 0xf09a10ff, 0xffb92eff}, {0x6fc0ffff, 0x2a7ad8ff, 0x4a9ae8ff}, {0x8ef06aff, 0x3cae2aff, 0x62cc48ff}, {0xff8a7aff, 0xd8302aff, 0xec5a4eff}, {0xc8ccd2ff, 0x8a9098ff, 0xa8aeb6ff}};
bool cbtn(float x, float y, float w, float h, CBtn st, bool on, const char *s) {
  float g = 0; const bool hit = on && ui_hot(x, y, w, h, &g, NULL); const Col *c = BC[on ? st : CB_GREY]; const float r = fminf(13, h * .3f), a = on ? 1 : .62f;
  gfx_push(x + w / 2, y + h / 2, 1 + .03f * g, a); x = -w / 2; y = -h / 2;
  if (g > .05f) rrect(x - 3, y - 3, w + 6, h + 10, r + 3, 0xfff6c000 | (u32)(g * 200), 0xfff6c000 | (u32)(g * 200));
  rrect(x, y + 4, w, h, r, CINK, CINK); rrect(x, y, w, h, r, CINK, CINK); rrect(x + 2.5f, y + 2.5f, w - 5, h - 5, r - 2, c[0], c[1]);
  rect(x + r, y + 3, w - 2 * r, 2.5f, 0xffffff80); rrect(x + 4, y + 4, w - 8, h * .36f, r * .6f, 0xffffff2c, 0xffffff18); rect(x + r, y + h - 6, w - 2 * r, 3, 0x00000038);
  lt_fit(h > 46 ? h * .5f : h > 34 ? 20 : 16, 0, 0, w - 16, AC, WHITE, s); gfx_pop(); if (hit) snd("click"); return hit;
}
bool cicon(float x, float y, float s, int e, bool on) {
  float g = 0; const bool hit = on && ui_hot(x, y, s, s, &g, NULL); gfx_push(x + s / 2, y + s / 2, 1 + .05f * g, on ? 1 : .5f); x = y = -s / 2;
  if (g > .05f) rrect(x - 3, y - 3, s + 6, s + 10, 12, 0xfff6c000 | (u32)(g * 200), 0xfff6c000 | (u32)(g * 200));
  rrect(x, y + 4, s, s, 10, CINK, CINK); box2(x, y, s, s, 10, CINK, 0x3a86d0ff, 0x1d5aa0ff); rrect(x + 4, y + 4, s - 8, s * .34f, 5, 0xffffff30, 0xffffff18); emoji(e, 0, 0, s * .66f, 1); gfx_pop(); if (hit) snd("click"); return hit;
}
bool cclose(float x, float y) {
  float g = 0; const float s = 34; const bool hit = ui_hot(x, y, s, s, &g, NULL); if (g > .05f) rrect(x - 3, y - 3, s + 6, s + 9, 11, 0xfff6c000 | (u32)(g * 200), 0xfff6c000 | (u32)(g * 200));
  rrect(x, y + 3, s, s, 9, CINK, CINK); box2(x, y, s, s, 9, CINK, 0xff8a7aff, 0xd8302aff); const float c = s / 2; ln(x + c - 6, y + c - 6, x + c + 6, y + c + 6, 4.5f, WHITE); ln(x + c + 6, y + c - 6, x + c - 6, y + c + 6, 4.5f, WHITE); if (hit) snd("click"); return hit;
}
void emoji(int i, float x, float y, float s, float a) { if (i < 0) return; const float W = emo.w, H = emo.h, u = (i % 8) * 56, v = i / 8 * 56; float p[4][2] = {{x - s / 2, y - s / 2}, {x + s / 2, y - s / 2}, {x + s / 2, y + s / 2}, {x - s / 2, y + s / 2}}; tex_part(&emo, p, u / W, v / H, (u + 56) / W, (v + 56) / H, 0xffffff00 | (u32)(a * 255)); }
void icon_(int i, float x, float y, float s, Col c) { float p[4][2] = {{x - s / 2, y - s / 2}, {x + s / 2, y - s / 2}, {x + s / 2, y + s / 2}, {x - s / 2, y + s / 2}}; tex_part(&ico, p, i / 7.f, 0, (i + 1) / 7.f, 1, c); }
void chest(int t, bool o, float x, float y, float w, float a) { const float h = w * .9f; if (t >= 0 && t < CR_CHESTS) tex_draw(&ch[t][o], x - w / 2, y - h / 2, w, h, 0xffffff00 | (u32)(a * 255)); }
void isle(int a, float x, float y, float w, float k) { const float h = w * .76f; if (a >= 0 && a < CR_ARENAS) tex_draw(&isles[a], x - w / 2, y - h / 2, w, h, 0xffffff00 | (u32)(k * 255)); }
void bar_(float x, float y, float w, float h, float f, Col top, Col bot, const char *s) {
  rrect(x, y, w, h, h * .35f, 0x050c16ff, 0x050c16ff); rrect(x + 2, y + 2, w - 4, h - 4, h * .25f, 0x16263aff, 0x16263aff); f = f < 0 ? 0 : f > 1 ? 1 : f; if (f * (w - 4) > 4) rrect(x + 2, y + 2, (w - 4) * f, h - 4, h * .25f, top, bot);
  if (s) lt_fit(h * .78f, x + w / 2, y + h / 2, w - 8, AC, WHITE, s);
}
void lvl_star(float x, float y, float s, int n) {
  const float r = s / 2; for (int k = 0; k < 2; k++) for (int i = 0; i < 9; i++) { const float a = i * .6981f - 1.5708f, b = a + .35f, c = a - .35f, R = k ? r - 1.5f : r, q = R * .8f; tri(x, y, x + cosf(c) * q, y + sinf(c) * q, x + cosf(a) * R, y + sinf(a) * R, k ? 0x3a8ce0ff : 0x062040ff); tri(x, y, x + cosf(a) * R, y + sinf(a) * R, x + cosf(b) * q, y + sinf(b) * q, k ? 0x4fa8f4ff : 0x062040ff); }
  ltf(n > 99 ? s * .34f : s * .44f, x, y, AC, WHITE, "%d", n);
}
static void rar_edge(int r, float x, float y, float w, float h, float rad) {
  rrect(x, y, w, h, rad, crRar[r][0], crRar[r][1]);
  if (r == 3) { grad4(x, y + rad, w, h - 2 * rad, 0xffe57aff, 0x7af0d8ff, 0xffa0c8ff, 0xc890ffff); grad4(x + rad, y, w - 2 * rad, h, 0xffe57aff, 0x7af0d8ff, 0xffa0c8ff, 0xc890ffff); }
}
float card_(int ix, float x, float y, float w, int fl) {
  const float pad = w > 70 ? 3 : 2, ph = (w - 2 * pad) / .83f, h = ph + 2 * pad; if (ix < 0 || ix >= CR_CARDS) return h;
  const CrDef *d = cr_def(ix); const Col tint = fl & CF_GREY ? 0x585c68ff : fl & CF_PALE ? 0xb8b8c4ff : WHITE;
  if (fl & CF_SEL) rrect(x - 4, y - 4, w + 8, h + 8, 11, GOLDY, GOLDY); else rrect(x, y + 3, w, h, 8, 0x0a0a1490, 0x0a0a1490);
  rar_edge(d->rar, x, y, w, h, 7); rrect(x + pad, y + pad, w - 2 * pad, ph, 5, 0x1b1b26ff, 0x1b1b26ff);
  tex_draw(&pic[ix], x + pad + 1.5f, y + pad + 1.5f, w - 2 * pad - 3, ph - 3, tint);
  if (fl & CF_NAME) { const float nh = fminf(18, w * .2f); vgrad(x + pad + 1.5f, y + h - pad - nh - 6, w - 2 * pad - 3, nh + 4.5f, 0x0a0a1400, 0x0a0a14d0); lt_fit(fminf(14, w * .17f), x + w / 2, y + h - pad - nh / 2 - 1, w - 2 * pad - 4, AC, WHITE, d->name); }
  if (fl & CF_COST) { const float s = fminf(28, w * .32f), cx = x + s * .36f, cy = y + s * .34f; ell(cx, cy, s * .54f, s * .58f, 0x4a0a5aff); ell(cx, cy, s * .48f, s * .52f, 0xc032ccff); ell(cx - s * .08f, cy - s * .12f, s * .32f, s * .32f, 0xff9cf860); ltf(s * .66f, cx, cy, AC, WHITE, "%d", d->cost); }
  return h;
}
static bool quiet_; static double gate[16]; static const char *gated[16]; static int ngate;
void cr_quiet(bool q) { quiet_ = q; }
void snd(const char *s) { if (!quiet_) pack_sfx(s, 200); }
void snd_gate(const char *s, int ms) { const double n = secs(); int i = 0; while (i < ngate && strcmp(gated[i], s)) i++; if (i == ngate) { if (ngate == 16) return; gated[ngate++] = s; } else if (gate[i] > n) return; gate[i] = n + ms / 1000.0; snd(s); }
