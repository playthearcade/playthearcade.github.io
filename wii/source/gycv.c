#include "gycv.h"
#include "pack.h"
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PI_ 3.14159265f
enum { F_RUSSO, F_BOLD, F_PLAIN, F_SIGNS, FONTS };

// ---------- the letters, as outlines ----------
// glyphs: for each font u32 where; there: u16 how many, s16 up, s16 down, u16 0, then {u32 letter, u32 where (from the start), u16 wide, u16 0}
// an outline: u16 loops, then for each u16 corners and that many s16 x, y (1000 to an em, y up)
typedef struct { u32 cp, at; u16 adv, pad; } Gly;
static const u8 *glyphs, *emo; static const u32 *emo_cp; static int emo_n, emo_w, emo_h;
static float *acc; static u8 *mask, *soft, *sm;
#define MAXW 512
#define MAXH 512

#define PMAX 6000
static float (*P)[2];
bool cv_setup(void) {
  int n; glyphs = pack_data("glyphs", NULL); emo_cp = pack_data("emojis", &n); emo_n = n / 4;
  Tex t; if (!glyphs || !emo_cp || !pack_tex(&t, "emoji")) return false;
  void *p; u16 w, h; u8 f, a, b, m; GX_GetTexObjAll(&t.obj, &p, &w, &h, &f, &a, &b, &m); emo = MEM_PHYSICAL_TO_K0(p); emo_w = w; emo_h = h;
  if (!acc) acc = calloc((MAXW + 4) * MAXH, 4);
  if (!mask) mask = calloc(MAXW * MAXH, 1);
  if (!soft) soft = calloc(MAXW * MAXH, 1);
  if (!P) P = malloc(PMAX * sizeof *P);
  if (!sm) sm = malloc(MAXW * MAXH);
  return acc && mask && soft && P && sm;
}
u32 utf8(const char **s) {
  const u8 *p = (const u8 *)*s; u32 c = *p; int n = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
  if (!c) return 0;
  c &= n == 0 ? 0x7f : n == 1 ? 0x1f : n == 2 ? 0x0f : 7; p++;
  while (n-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
  *s = (const char *)p; return c;
}
int emoji_at(u32 cp) { for (int i = 0; i < emo_n; i++) if (emo_cp[i] == cp) return i; return -1; }
static const Gly *gly(int *font, u32 cp) {
  for (int k = 0; k < 2; k++) {
    const u8 *f = glyphs + ((const u32 *)glyphs)[k ? F_SIGNS : *font]; const Gly *g = (const Gly *)(f + 8);
    int a = 0, b = *(const u16 *)f - 1;
    while (a <= b) { const int m = (a + b) / 2; if (g[m].cp == cp) { if (k) *font = F_SIGNS; return &g[m]; } if (g[m].cp < cp) a = m + 1; else b = m - 1; }
  }
  return NULL;
}

// ---------- shapes: a list of loops in the page's own pixels ----------
static int np, lp[700], nl; static bool shut[700];
static int bx0, by0, bx1, by1;
void cv_begin(void) { np = nl = 0; }
static void pt(float x, float y) { if (np < PMAX) { P[np][0] = x; P[np][1] = y; np++; } }
static void tr(const Cv *c, float x, float y, float *ox, float *oy) { const float *m = c->s.m; *ox = m[0] * x + m[2] * y + m[4]; *oy = m[1] * x + m[3] * y + m[5]; }
static void open_(void) { if (nl < 699) { shut[nl] = false; lp[nl++] = np; } }
void cv_move(Cv *c, float x, float y) { open_(); tr(c, x, y, &x, &y); pt(x, y); }
void cv_line(Cv *c, float x, float y) { if (!nl) open_(); tr(c, x, y, &x, &y); pt(x, y); }
void cv_close(void) { if (nl) { shut[nl - 1] = true; } }
void cv_arc(Cv *c, float x, float y, float r, float a0, float a1, bool ccw) {
  float d = a1 - a0; const float T = 2 * PI_;
  if (!ccw) { if (d >= T) d = T; else { d = fmodf(d, T); if (d < 0) d += T; } } else { if (d <= -T) d = -T; else { d = fmodf(d, T); if (d > 0) d -= T; } }
  int n = ceilf(fabsf(d) * (2 + sqrtf(r * c->sx) * .9f)); if (n < 2) n = 2; if (n > 96) n = 96;
  if (!nl) open_();
  for (int i = 0; i <= n; i++) { const float a = a0 + d * i / n; cv_line(c, x + cosf(a) * r, y + sinf(a) * r); }
}
void cv_arc_to(Cv *c, float x1, float y1, float x2, float y2, float r) {      // only ever a right angle here
  float ix, iy; const float *m = c->s.m, det = m[0] * m[3] - m[1] * m[2]; const float px = P[np - 1][0] - m[4], py = P[np - 1][1] - m[5];
  ix = (m[3] * px - m[2] * py) / det; iy = (m[0] * py - m[1] * px) / det;
  float ax = ix - x1, ay = iy - y1, bx = x2 - x1, by = y2 - y1; const float la = hypotf(ax, ay), lb = hypotf(bx, by);
  if (la < 1e-4f || lb < 1e-4f) { cv_line(c, x1, y1); return; }
  ax /= la; ay /= la; bx /= lb; by /= lb;
  const float cx = x1 + (ax + bx) * r, cy = y1 + (ay + by) * r; const int n = 2 + sqrtf(r * c->sx);
  for (int i = 0; i <= n; i++) { const float t = PI_ / 2 * i / n; cv_line(c, cx - bx * r * cosf(t) - ax * r * sinf(t), cy - by * r * cosf(t) - ay * r * sinf(t)); }
}

// how much of each pixel a shape covers, a line at a time (the way font-rs does it)
static int W_, H_; static float SX, SY;
static void edge(float x0, float y0, float x1, float y1) {
  x0 *= SX; x1 *= SX; y0 *= SY; y1 *= SY;
  if (y0 == y1) return;
  float dir = 1; if (y0 > y1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; dir = -1; }
  if (y1 <= 0 || y0 >= H_) return;
  const float k = (x1 - x0) / (y1 - y0); float x = x0; if (y0 < 0) { x -= y0 * k; y0 = 0; }
  const int ya = y0, yb = y1 >= H_ ? H_ : (int)ceilf(y1);
  const float lo = x0 < x1 ? x0 : x1, hi = x0 < x1 ? x1 : x0;
  if ((int)lo < bx0) bx0 = lo < 0 ? 0 : lo; if ((int)hi + 2 > bx1) bx1 = hi + 2 > W_ ? W_ : hi + 2; if (ya < by0) by0 = ya; if (yb > by1) by1 = yb;
  for (int y = ya; y < yb; y++) {
    float *a = acc + y * (MAXW + 4); const float dy = fminf(y + 1, y1) - fmaxf(y, y0), xn = x + k * dy, d = dy * dir;
    float xa = x < xn ? x : xn, xb = x < xn ? xn : x; x = xn;
    if (xb <= 0) { a[0] += d; continue; } if (xa >= W_) continue;
    if (xa < 0) xa = 0; if (xb > W_) xb = W_;
    const int i0 = xa, i1 = ceilf(xb); const float f0 = xa - i0;
    if (i1 <= i0 + 1) { const float m = .5f * (xa + xb) - i0; a[i0] += d - d * m; a[i0 + 1] += d * m; }
    else {
      const float s = 1 / (xb - xa), a0 = .5f * s * (1 - f0) * (1 - f0), f1 = xb - i1 + 1, am = .5f * s * f1 * f1;
      a[i0] += d * a0;
      if (i1 == i0 + 2) a[i0 + 1] += d * (1 - a0 - am);
      else { const float a1 = s * (1.5f - f0); a[i0 + 1] += d * (a1 - a0); for (int i = i0 + 2; i < i1 - 1; i++) a[i] += d * s; a[i1 - 1] += d * (1 - (a1 + (i1 - i0 - 3) * s) - am); }
      a[i1] += d * am;
    }
  }
}
static void area(const Cv *c) { W_ = c->pw; H_ = c->ph; SX = c->sx; SY = c->sy; bx0 = W_; by0 = H_; bx1 = by1 = 0; }
static void covered(void) {                       // the sums become a mask
  for (int y = by0; y < by1; y++) {
    float s = 0, *a = acc + y * (MAXW + 4); u8 *m = mask + y * MAXW;
    for (int x = bx0; x < bx1; x++) { s += a[x]; a[x] = 0; const float v = fabsf(s); m[x] = v > .998f ? 255 : (int)(v * 255); }
    for (int x = bx1; x < bx1 + 3; x++) a[x] = 0;
  }
}
static inline void over(u8 *d, int r, int g, int b, int a) {        // all of them already times their own alpha
  const int k = 255 - a; d[0] = r + (d[0] * k + 127) / 255; d[1] = g + (d[1] * k + 127) / 255; d[2] = b + (d[2] * k + 127) / 255; d[3] = a + (d[3] * k + 127) / 255;
}
static u32 grad(const Grad *g, float x, float y) {
  float t;
  if (g->rad) t = (hypotf(x - g->x0, y - g->y0) - g->r0) / (g->r1 - g->r0); else { const float dx = g->x1 - g->x0, dy = g->y1 - g->y0; t = ((x - g->x0) * dx + (y - g->y0) * dy) / (dx * dx + dy * dy); }
  if (t <= g->at[0]) return g->c[0];
  for (int i = 1; i < g->n; i++) if (t <= g->at[i]) { const float k = (t - g->at[i - 1]) / fmaxf(1e-5f, g->at[i] - g->at[i - 1]); u32 o = 0; for (int s = 0; s < 32; s += 8) { const int a = g->c[i - 1] >> s & 255, b = g->c[i] >> s & 255; o |= (u32)(int)(a + (b - a) * k) << s; } return o; }
  return g->c[g->n - 1];
}
static void blurred(Cv *c) {                      // the mask, softened, in its own colour underneath
  const int rx = fmaxf(1, c->s.blur * .5f * c->sx * .95f), ry = fmaxf(1, c->s.blur * .5f * c->sy * .95f);
  int x0 = bx0 - 3 * rx, x1 = bx1 + 3 * rx, y0 = by0 - 3 * ry, y1 = by1 + 3 * ry; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > W_) x1 = W_; if (y1 > H_) y1 = H_;
  static u8 tmp[MAXW > MAXH ? MAXW : MAXH];
  for (int y = y0; y < y1; y++) { memset(soft + y * MAXW + x0, 0, x1 - x0); if (y >= by0 && y < by1) memcpy(soft + y * MAXW + bx0, mask + y * MAXW + bx0, bx1 - bx0); }
  for (int p = 0; p < 3; p++) {
    for (int y = y0; y < y1; y++) { u8 *m = soft + y * MAXW; int s = 0; memcpy(tmp + x0, m + x0, x1 - x0); for (int x = x0; x < x0 + rx && x < x1; x++) s += tmp[x]; for (int x = x0; x < x1; x++) { if (x + rx < x1) s += tmp[x + rx]; m[x] = s / (2 * rx + 1); if (x - rx >= x0) s -= tmp[x - rx]; } }
    for (int x = x0; x < x1; x++) { u8 *m = soft + x; int s = 0; for (int y = y0; y < y1; y++) tmp[y] = m[y * MAXW]; for (int y = y0; y < y0 + ry && y < y1; y++) s += tmp[y]; for (int y = y0; y < y1; y++) { if (y + ry < y1) s += tmp[y + ry]; m[y * MAXW] = s / (2 * ry + 1); if (y - ry >= y0) s -= tmp[y - ry]; } }
  }
  const u32 g = c->s.glow;
  for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { const int a = soft[y * MAXW + x] * (int)(g & 255) / 255; if (a) over(c->px + (y * c->pw + x) * 4, (g >> 24) * a / 255, (g >> 16 & 255) * a / 255, (g >> 8 & 255) * a / 255, a); }
}
static bool ready(Cv *c) {
  c->idle = gFrame;
  if (!c->px) {
    c->px = calloc(c->pw * c->ph, 4); if (!c->px) return false;
    if (c->gx && !c->dirty) { const u16 *o = c->gx;            // what was on it, from the finished picture
      for (int y = 0; y < c->ph; y += 4) for (int x = 0; x < c->pw; x += 4) for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
        const u16 v = *o++; u8 *p = c->px + ((y + j) * c->pw + x + i) * 4;
        if (v & 0x8000) for (int k = 0; k < 3; k++) { const int q = v >> (10 - 5 * k) & 31; p[k] = q << 3 | q >> 2; p[3] = 255; }
        else { for (int k = 0; k < 3; k++) p[k] = (v >> (8 - 4 * k) & 15) * 17; p[3] = (v >> 12 & 7) * 255 / 7; }
      }
    }
  }
  c->dirty = true; return true;
}
static void put(Cv *c, const Paint *p) {
  covered();
  if (!ready(c)) return;
  if (c->s.blur > 0 && c->s.glow & 255) blurred(c);
  const bool g = p->g.lin || p->g.rad; u32 k = p->col; const float ga = c->s.ga;
  for (int y = by0; y < by1; y++) {
    const u8 *m = mask + y * MAXW; u8 *d = c->px + y * c->pw * 4;
    for (int x = bx0; x < bx1; x++) if (m[x]) {
      if (g) k = grad(&p->g, (x + .5f) / c->sx, (y + .5f) / c->sy);
      const int a = (int)((k & 255) * ga) * m[x] / 255; u8 *q = d + x * 4;
      if (c->s.out) { const int i = 255 - a; for (int j = 0; j < 4; j++) q[j] = q[j] * i / 255; }
      else if (a == 255) { q[0] = k >> 24; q[1] = k >> 16; q[2] = k >> 8; q[3] = 255; }
      else over(q, (k >> 24) * a / 255, (k >> 16 & 255) * a / 255, (k >> 8 & 255) * a / 255, a);
    }
  }
}
void cv_fill(Cv *c) {
  area(c);
  for (int l = 0; l < nl; l++) { const int a = lp[l], b = l + 1 < nl ? lp[l + 1] : np; for (int i = a; i < b; i++) { const int j = i + 1 < b ? i + 1 : a; edge(P[i][0], P[i][1], P[j][0], P[j][1]); } }
  put(c, &c->s.fill);
}
static void poly(const float (*q)[2], int n) {    // always the same way round, so they add up
  float s = 0; for (int i = 0; i < n; i++) { const int j = (i + 1) % n; s += q[i][0] * q[j][1] - q[j][0] * q[i][1]; }
  for (int i = 0; i < n; i++) { const int j = (i + 1) % n; if (s > 0) edge(q[i][0], q[i][1], q[j][0], q[j][1]); else edge(q[j][0], q[j][1], q[i][0], q[i][1]); }
}
static void bar(float x0, float y0, float x1, float y1, float h) {
  const float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy); if (l < 1e-5f) return;
  const float nx = -dy / l * h, ny = dx / l * h; const float q[4][2] = {{x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x1 - nx, y1 - ny}, {x0 - nx, y0 - ny}}; poly(q, 4);
}
static void thick(Cv *c, int a, int b, bool close, float h) {
  const float *D = c->s.dash; float run = 0;
  const int n = b - a + (close && b - a > 2 ? 1 : 0);
  for (int i = 0; i + 1 < n; i++) {
    const float *p = P[a + i], *q = P[a + (i + 1) % (b - a)];
    if (D[0] > 0) { const float l = hypotf(q[0] - p[0], q[1] - p[1]); for (float t = -fmodf(run, D[0] + D[1]); t < l; t += D[0] + D[1]) { const float u = fmaxf(t, 0) / l, v = fminf(t + D[0], l) / l; if (v > u) bar(p[0] + (q[0] - p[0]) * u, p[1] + (q[1] - p[1]) * u, p[0] + (q[0] - p[0]) * v, p[1] + (q[1] - p[1]) * v, h); } run += l; }
    else bar(p[0], p[1], q[0], q[1], h);
    if (D[0] <= 0 && i + 2 < n + (n > b - a)) {        // the corner, if it's one you'd see
      const float *r = P[a + (i + 2) % (b - a)]; const float ax = q[0] - p[0], ay = q[1] - p[1], bx = r[0] - q[0], by = r[1] - q[1], la = hypotf(ax, ay), lb = hypotf(bx, by);
      if (la > 1e-5f && lb > 1e-5f) { const float cr = (ax * by - ay * bx) / la / lb, s = cr > 0 ? -1 : 1; if (fabsf(cr) > .02f) { const float q3[3][2] = {{q[0], q[1]}, {q[0] - ay / la * h * s, q[1] + ax / la * h * s}, {q[0] - by / lb * h * s, q[1] + bx / lb * h * s}}; poly(q3, 3); } }
    }
  }
}
static float zoom(const Cv *c) { const float *m = c->s.m; return sqrtf(fabsf(m[0] * m[3] - m[1] * m[2])); }
void cv_stroke(Cv *c) { area(c); for (int l = 0; l < nl; l++) thick(c, lp[l], l + 1 < nl ? lp[l + 1] : np, shut[l], c->s.lw * zoom(c) / 2); put(c, &c->s.line); }
void cv_rect(Cv *c, float x, float y, float w, float h) {
  const float *m = c->s.m; const Paint *p = &c->s.fill;
  if (!m[1] && !m[2] && !p->g.lin && !p->g.rad && !c->s.out && c->s.blur <= 0) {       // straight: no need to work out any edges
    if (!ready(c)) return;
    float X0 = (x * m[0] + m[4]) * c->sx, X1 = ((x + w) * m[0] + m[4]) * c->sx, Y0 = (y * m[3] + m[5]) * c->sy, Y1 = ((y + h) * m[3] + m[5]) * c->sy;
    int x0 = lroundf(fminf(X0, X1)), x1 = lroundf(fmaxf(X0, X1)), y0 = lroundf(fminf(Y0, Y1)), y1 = lroundf(fmaxf(Y0, Y1));
    if (x1 == x0) x1++; if (y1 == y0) y1++; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > c->pw) x1 = c->pw; if (y1 > c->ph) y1 = c->ph;
    const int a = (p->col & 255) * c->s.ga, r = (p->col >> 24) * a / 255, g = (p->col >> 16 & 255) * a / 255, b = (p->col >> 8 & 255) * a / 255; const u32 k = r << 24 | g << 16 | b << 8 | a;
    for (int j = y0; j < y1; j++) { u8 *q = c->px + (j * c->pw + x0) * 4; if (a == 255) for (int i = x0; i < x1; i++, q += 4) *(u32 *)q = k; else for (int i = x0; i < x1; i++, q += 4) over(q, r, g, b, a); }
    return;
  }
  cv_begin(); cv_move(c, x, y); cv_line(c, x + w, y); cv_line(c, x + w, y + h); cv_line(c, x, y + h); cv_fill(c);
}
void cv_rect_line(Cv *c, float x, float y, float w, float h) {
  const float e = c->s.lw / 2; cv_begin(); cv_move(c, x - e, y - e); cv_line(c, x + w + e, y - e); cv_line(c, x + w + e, y + h + e); cv_line(c, x - e, y + h + e);
  cv_move(c, x + e, y + e); cv_line(c, x + e, y + h - e); cv_line(c, x + w - e, y + h - e); cv_line(c, x + w - e, y + e);
  area(c); for (int l = 0; l < nl; l++) for (int i = 0; i < 4; i++) { const float *p = P[l * 4 + i], *q = P[l * 4 + (i + 1) % 4]; edge(p[0], p[1], q[0], q[1]); } put(c, &c->s.line);
}
void cv_clear(Cv *c, float x, float y, float w, float h) { if (ready(c)) { (void)x; (void)y; (void)w; (void)h; memset(c->px, 0, c->pw * c->ph * 4); } }

// ---------- words ----------
static void emoji(Cv *c, int i, float x, float y, float s) {      // x, y: its top left corner, s: how big
  if (!ready(c)) return;
  const int per = emo_w / 64, ex = i % per * 64, ey = i / per * 64; const float *m = c->s.m, z = zoom(c);
  float cx, cy; tr(c, x + s / 2, y + s / 2, &cx, &cy); const float ca = m[0] / z, sa = m[1] / z, half = s * z / 2, r = half * (fabsf(ca) + fabsf(sa));
  int x0 = (cx - r) * c->sx, x1 = (cx + r) * c->sx + 1, y0 = (cy - r) * c->sy, y1 = (cy + r) * c->sy + 1; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > c->pw) x1 = c->pw; if (y1 > c->ph) y1 = c->ph;
  const int sub = fmaxf(1, fminf(4, 64 / (half * 2 * c->sx) + .5f));
  for (int py = y0; py < y1; py++) for (int px = x0; px < x1; px++) {
    int R = 0, G = 0, B = 0, A = 0;
    for (int k = 0; k < sub * sub; k++) {
      const float dx = (px + (k % sub + .5f) / sub) / c->sx - cx, dy = (py + (k / sub + .5f) / sub) / c->sy - cy; const int u = ((dx * ca + dy * sa) / half + 1) * 32, v = ((dy * ca - dx * sa) / half + 1) * 32;
      if (u < 0 || v < 0 || u > 63 || v > 63) continue;
      const int tx = ex + u, ty = ey + v; const u8 *t = emo + ((ty >> 2) * (emo_w >> 2) + (tx >> 2)) * 64 + ((ty & 3) * 4 + (tx & 3)) * 2; const int a = t[0];
      A += a; R += t[1] * a / 255; G += t[32] * a / 255; B += t[33] * a / 255;
    }
    const int q = sub * sub; if (A) over(c->px + (py * c->pw + px) * 4, R / q, G / q, B / q, A / q);
  }
}
#define EMO 1.17f
#define ADV 1.245f
float cv_width(Cv *c, const char *t) {
  float w = 0; u32 cp;
  while ((cp = utf8(&t))) { int f = c->s.font; if (cp == 0xfe0f || cp == 0x20e3) continue; const Gly *g = gly(&f, cp); if (g) w += g->adv * c->s.px / 1000; else if (emoji_at(cp) >= 0) w += ADV * c->s.px; }
  return w;
}
void cv_text(Cv *c, const char *t, float x, float y, bool line) {
  const float px = c->s.px, k = px / 1000; u32 cp; const s16 *me = (const s16 *)(glyphs + ((const u32 *)glyphs)[c->s.font]);
  if (c->s.al) x -= cv_width(c, t) * (c->s.al == 1 ? .5f : 1);
  const float mid = (me[1] + me[2]) * .5f * k;
  if (c->s.base) y += mid;
  cv_begin();
  while ((cp = utf8(&t))) {
    int f = c->s.font; if (cp == 0xfe0f || cp == 0x20e3) continue;
    const Gly *g = gly(&f, cp);
    if (!g) { const int e = emoji_at(cp); if (e >= 0) { emoji(c, e, x + (ADV - EMO) / 2 * px, y - .95f * px, EMO * px); x += ADV * px; } continue; }
    const s16 *o = (const s16 *)(glyphs + g->at); int n = *o++;
    while (n--) { int q = *o++; for (int i = 0; i < q; i++, o += 2) { if (i) cv_line(c, x + o[0] * k, y - o[1] * k); else cv_move(c, x + o[0] * k, y - o[1] * k); } cv_close(); }
    x += g->adv * k;
  }
  if (nl) { if (line) cv_stroke(c); else cv_fill(c); }
}
void cv_font(Cv *c, const char *s) {              // "700 54px 'Barlow', Arial"
  const char *p = strstr(s, "px"); int w = atoi(s); float px = 16;
  if (p) { const char *q = p; while (q > s && ((q[-1] >= '0' && q[-1] <= '9') || q[-1] == '.')) q--; px = strtof(q, NULL); if (q == s) w = 400; }
  c->s.px = px; c->s.font = strstr(s, "Russo") ? F_RUSSO : w >= 600 || strstr(s, "Arial") == NULL ? F_BOLD : strstr(s, "Barlow") ? F_PLAIN : F_SIGNS;
}
u32 css_col(const char *s) {
  if (*s == '#') {
    const u32 v = strtoul(s + 1, NULL, 16); const int n = strlen(s + 1);
    if (n <= 4) { const u32 r = v >> (n == 4 ? 12 : 8) & 15, g = v >> (n == 4 ? 8 : 4) & 15, b = v >> (n == 4 ? 4 : 0) & 15, a = n == 4 ? v & 15 : 15; return r * 17u << 24 | g * 17 << 16 | b * 17 << 8 | a * 17; }
    return n >= 8 ? v : v << 8 | 255;
  }
  const char *p = strchr(s, '('); if (!p) return !strcmp(s, "white") ? 0xffffffff : 0xff;
  float v[4] = {0, 0, 0, 1}; char *e = (char *)p + 1; for (int i = 0; i < 4 && *e && *e != ')'; i++) { v[i] = strtof(e, &e); while (*e == ',' || *e == ' ' || *e == '/') e++; }
  return (u32)v[0] << 24 | (u32)v[1] << 16 | (u32)v[2] << 8 | (u32)lroundf(v[3] * 255);
}
void cv_shift(Cv *c, float x, float y) { float *m = c->s.m; m[4] += m[0] * x + m[2] * y; m[5] += m[1] * x + m[3] * y; }
void cv_turn(Cv *c, float a) { float *m = c->s.m, s = sinf(a), k = cosf(a), a0 = m[0], a1 = m[1]; m[0] = a0 * k + m[2] * s; m[1] = a1 * k + m[3] * s; m[2] = m[2] * k - a0 * s; m[3] = m[3] * k - a1 * s; }
void cv_scale(Cv *c, float x, float y) { float *m = c->s.m; m[0] *= x; m[1] *= x; m[2] *= y; m[3] *= y; }
void cv_save(Cv *c) { if (c->sp < 6) c->old[c->sp++] = c->s; }
void cv_back(Cv *c) { if (c->sp) c->s = c->old[--c->sp]; }

// ---------- the canvas itself ----------
static int size_(int w) { return w >= 1000 ? 512 : w >= 400 ? 256 : w >= 200 ? 128 : w >= 90 ? 64 : w >= 45 ? 32 : 16; }
int cv_many; static Cv *all;
Cv *cv_new(int w, int h) {
  Cv *c = calloc(1, sizeof *c); if (!c) return NULL; cv_many++; c->next = all; if (all) all->prev = c; all = c; c->idle = gFrame;
  c->w = w; c->h = h; c->pw = size_(w); c->ph = size_(h); if (w == 256 && h == 356) c->ph = 256; if (w > 1500) c->ph = 128; if (h == 600 || h == 460) c->ph = 256; if (w == 256 && h == 256) c->pw = c->ph = 128;
  c->sx = (float)c->pw / w; c->sy = (float)c->ph / h;
  c->s = (CvSt){{1, 0, 0, 1, 0, 0}, 1, 0, 1, {0, 0}, 10, {0xff}, {0xff}, 0, F_BOLD, 0, 0, false};
  return c;
}
void cv_free(Cv *c) { if (c) { cv_many--; if (c->next) c->next->prev = c->prev; if (c->prev) c->prev->next = c->next; else all = c->next; free(c->px); free(c->gx); free(c); } }
static u16 pack5(const u8 *p) { return p[3] >= 250 ? 0x8000 | p[0] >> 3 << 10 | p[1] >> 3 << 5 | p[2] >> 3 : (p[3] >> 5) << 12 | p[0] >> 4 << 8 | p[1] >> 4 << 4 | p[2] >> 4; }
GXTexObj *cv_tex(Cv *c) {
  if (!c->dirty && c->gx) return &c->obj;
  if (!c->px) return NULL;
  int lods = 0; while ((c->pw >> (lods + 1)) >= 4 && (c->ph >> (lods + 1)) >= 4) lods++;
  const u32 size = GX_GetTexBufferSize(c->pw, c->ph, GX_TF_RGB5A3, GX_TRUE, lods + 1);
  if (!c->gx) { c->gx = memalign(32, size); if (!c->gx) return NULL; }
  const u8 *src = c->px; u16 *o = c->gx; int w = c->pw, h = c->ph; bool solid = true;
  for (int i = 3, n = w * h * 4; i < n; i += 4) if (c->px[i] < 250) { solid = false; break; }
  c->solid = solid;
  for (int l = 0;; l++) {
    for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4) for (int j = 0; j < 4; j++) { const u8 *p = src + ((y + j) * w + x) * 4; *o++ = pack5(p); *o++ = pack5(p + 4); *o++ = pack5(p + 8); *o++ = pack5(p + 12); }
    if (l == lods) break;
    w >>= 1; h >>= 1;                             // half the size (sm is written behind where it's read)
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const u8 *p = src + (y * 2 * w * 2 + x * 2) * 4, *q = p + w * 2 * 4; u8 *d = sm + (y * w + x) * 4; for (int k = 0; k < 4; k++) d[k] = (p[k] + p[k + 4] + q[k] + q[k + 4] + 2) >> 2; }
    src = sm;
  }
  DCFlushRange(c->gx, size); GX_InvalidateTexAll();
  const u8 wr = c->wrap ? GX_REPEAT : GX_CLAMP; GX_InitTexObj(&c->obj, c->gx, c->pw, c->ph, GX_TF_RGB5A3, wr, wr, GX_TRUE);
  GX_InitTexObjLOD(&c->obj, GX_LIN_MIP_LIN, GX_LINEAR, 0, lods, -.6f, GX_FALSE, GX_TRUE, GX_ANISO_1);
  c->dirty = false; return &c->obj;
}
// once a frame: a canvas that hasn't been drawn on for a few seconds keeps only its finished picture, which is a third of the size
void cv_tidy(void) { for (Cv *c = all; c; c = c->next) if (c->px && gFrame - c->idle > 240) { if (c->dirty && !cv_tex(c)) continue; free(c->px); c->px = NULL; return; } }
