#include "gy3d.h"
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PI_ 3.14159265f
#define FMT GX_VTXFMT4
Node *g3_scene, *g3_cam; View g3_view; int g3_drawn, g3_tris;
static Geo *geos; static Mtx view; static Mtx44 proj; static float tanx, tany;

// ---------- shapes ----------
static u8 *buf; static u32 at, room;
static void b8(int v) { if (at < room) buf[at] = v; at++; }
static void b16(int v) { b8(v >> 8); b8(v); }
static void bf(float f) { union { float f; u32 u; } v = {f}; b16(v.u >> 16); b16(v.u & 0xffff); }
static Geo *G; static const float *fit;            // fit: three numbers to stretch a shape by
static void vtx(float x, float y, float z, float nx, float ny, float nz, float u, float v) {
  const char k = G->kind; if (k == 'C') { const float t = y; y = -z; z = t; const float n = ny; ny = -nz; nz = n; }       // a cylinder lying down
  if (fit) { x *= fit[0]; y *= fit[1]; z *= fit[2]; }
  const float r = sqrtf(x * x + y * y + z * z); if (r > G->rad) G->rad = r;
  bf(x); bf(y); bf(z); b8((int)(nx * 63)); b8((int)(ny * 63)); b8((int)(nz * 63)); b16((int)(u * 4096)); b16((int)(v * 4096));
}
#define VSIZE 19
int geo_many;
static void start(int verts, int prims) { room = (verts * VSIZE + prims * 3 + 63) & ~31; buf = memalign(32, room); at = 0; if (!buf) room = 0; }
static void prim(int kind, int n) { b8(kind | FMT); b16(n); }
static void done(void) { while (at & 31) b8(0); Part *p = &G->part[G->parts++]; p->dl = buf; p->len = buf ? at : 0; if (buf) DCFlushRange(buf, at); }
static void cap(float r, float y, int s, int n) {
  start(n + 2, 1); prim(GX_TRIANGLEFAN, n + 2); vtx(0, y, 0, 0, s, 0, .5f, .5f);
  for (int i = 0; i <= n; i++) { const float a = (s > 0 ? -i : i) * 2 * PI_ / n, x = sinf(a), z = cosf(a); vtx(x * r, y, z * r, 0, s, 0, z * .5f + .5f, .5f - x * .5f * s); }
  done();
}
static void face(int ax, int s, float w, float h, float d) {          // one side of a box, three.js's way round
  const float X = w / 2, Y = h / 2, Z = d / 2;
  prim(GX_QUADS, 4);
  for (int i = 0; i < 4; i++) {
    const float u = i == 1 || i == 2, v = i >= 2; const float a = u * 2 - 1, b = 1 - v * 2; float p[3], n[3] = {0, 0, 0};
    if (ax == 0) { p[0] = X * s; p[1] = Y * b; p[2] = -Z * a * s; } else if (ax == 1) { p[0] = X * a; p[1] = Y * s; p[2] = -Z * b * s; } else { p[0] = X * a * s; p[1] = Y * b; p[2] = Z * s; }
    n[ax] = s; vtx(p[0], p[1], p[2], n[0], n[1], n[2], u, v);
  }
}
Geo *geo_get(char kind, const float *p, int n) {
  for (Geo *g = geos; g; g = g->next) if (g->kind == kind && !memcmp(g->p, p, n * 4)) return g;
  G = calloc(1, sizeof *G); if (!G) return NULL; geo_many++;
  G->kind = kind; memcpy(G->p, p, n * 4); G->next = geos; geos = G; fit = NULL;
  if (kind == 'b' || kind == 'B') {                // B: every side has its own material
    if (kind == 'b') { start(24, 6); for (int i = 0; i < 6; i++) face(i / 2, i & 1 ? -1 : 1, p[0], p[1], p[2]); done(); }
    else for (int i = 0; i < 6; i++) { start(4, 1); face(i / 2, i & 1 ? -1 : 1, p[0], p[1], p[2]); done(); }
  } else if (kind == 'c' || kind == 'C') {
    const float rt = p[0], rb = p[1], h = p[2], r = fmaxf(rt, rb); int s = p[3]; const int most = r < .03f ? 6 : r < .12f ? 10 : r < .5f ? 18 : 40; if (s > most) s = most;
    const float sl = (rb - rt) / h, l = sqrtf(1 + sl * sl);
    start((s + 1) * 2, 1); prim(GX_TRIANGLESTRIP, (s + 1) * 2);
    for (int i = 0; i <= s; i++) { const float a = -i * 2 * PI_ / s, x = sinf(a), z = cosf(a); vtx(x * rb, -h / 2, z * rb, x / l, sl / l, z / l, 1 - (float)i / s, 1); vtx(x * rt, h / 2, z * rt, x / l, sl / l, z / l, 1 - (float)i / s, 0); }
    done(); if (rt > 0) cap(rt, h / 2, 1, s); else G->parts++; if (rb > 0) cap(rb, -h / 2, -1, s); else G->parts++;
  } else if (kind == 's') {                         // radius, across, down, how far down it goes
    const float r = p[0]; const int most = r < .05f ? 6 : r < .13f ? 10 : r < .3f ? 14 : 20; int a = p[1], b = p[2]; if (a > most) a = most; if (b > most * 2 / 3) b = most * 2 / 3; const float T = p[3]; if (T < 3) b = b / 2 + 1;
    start((a + 1) * 2 * b, b);
    for (int j = 0; j < b; j++) { prim(GX_TRIANGLESTRIP, (a + 1) * 2); for (int i = 0; i <= a; i++) for (int k = 1; k >= 0; k--) { const float t = (j + k) * T / b, f = i * 2 * PI_ / a, x = -cosf(f) * sinf(t), y = cosf(t), z = sinf(f) * sinf(t); vtx(x * r, y * r, z * r, x, y, z, (float)i / a, (j + k) * T / PI_ / b); } }
    done();
  } else if (kind == 't') {                         // radius, tube, around the tube, around
    fit = p + 4; const int b = p[1] < .03f ? 5 : 8, a = p[3] > 24 ? 24 : p[3];
    start((b + 1) * 2 * a, a);
    for (int i = 0; i < a; i++) { prim(GX_TRIANGLESTRIP, (b + 1) * 2); for (int j = 0; j <= b; j++) for (int k = 0; k < 2; k++) { const float u = (i + k) * 2 * PI_ / a, v = j * 2 * PI_ / b, c = cosf(v), nx = c * cosf(u), ny = c * sinf(u), nz = sinf(v); vtx((p[0] + p[1] * c) * cosf(u), (p[0] + p[1] * c) * sinf(u), p[1] * nz, nx, ny, nz, 0, 0); } }
    done();
  } else if (kind == 'p') {                         // a big one comes in pieces, so the lamps light it in pools
    const int a = p[0] > 10 ? p[0] / 3 : 1, b = p[1] > 10 ? p[1] / 3 : 1;
    start(a * b * 4, 1); prim(GX_QUADS, a * b * 4);
    for (int j = 0; j < b; j++) for (int i = 0; i < a; i++) for (int k = 0; k < 4; k++) { const float u = (i + (k == 1 || k == 2)) / (float)a, v = (j + (k >= 2)) / (float)b; vtx((u - .5f) * p[0], (.5f - v) * p[1], 0, 0, 0, 1, u, v); }
    done();
  } else if (kind == 'd') {
    const int s = p[1] > 40 ? 40 : p[1]; start(s + 2, 1); prim(GX_TRIANGLEFAN, s + 2); vtx(0, 0, 0, 0, 0, 1, .5f, .5f);
    for (int i = 0; i <= s; i++) { const float t = -i * 2 * PI_ / s, x = cosf(t), y = sinf(t); vtx(x * p[0], y * p[0], 0, 0, 0, 1, .5f + x / 2, .5f - y / 2); } done();
  } else if (kind == 'r') {
    const int s = p[2] > 40 ? 40 : p[2]; start((s + 1) * 2, 1); prim(GX_TRIANGLESTRIP, (s + 1) * 2);
    for (int i = 0; i <= s; i++) { const float t = -i * 2 * PI_ / s, x = cosf(t), y = sinf(t); vtx(x * p[0], y * p[0], 0, 0, 0, 1, 0, 0); vtx(x * p[1], y * p[1], 0, 0, 0, 1, 0, 0); } done();
  } else {                                          // eight sides
    start(24, 1); prim(GX_TRIANGLES, 24); const float r = p[0], k = .577f;
    for (int i = 0; i < 8; i++) { const int x = i & 1 ? -1 : 1, y = i & 2 ? -1 : 1, z = i & 4 ? -1 : 1, f = x * y * z > 0; for (int j = 0; j < 3; j++) { const int c = f ? 2 - j : j; vtx(c == 0 ? x * r : 0, c == 1 ? y * r : 0, c == 2 ? z * r : 0, x * k, y * k, z * k, 0, 0); } } done();
  }
  return G;
}

// ---------- where things are ----------
Node *node_new(int kind) { Node *n = calloc(1, sizeof *n); if (n) { n->kind = kind; n->vis = n->dirty = true; n->scl[0] = n->scl[1] = n->scl[2] = 1; guMtxIdentity(n->w); n->big = 1; n->lamp[0] = n->lamp[1] = -1; } return n; }
void node_cut(Node *n) { if (!n->par) return; Node **p = &n->par->kid; while (*p && *p != n) p = &(*p)->next; if (*p) *p = n->next; n->par = n->next = NULL; }
void node_add(Node *p, Node *n) { node_cut(n); n->par = p; n->next = p->kid; p->kid = n; n->dirty = true; }
static const float LAMPS[6][3] = {{-20, 6.7f, -10}, {20, 6.7f, -10}, {-20, 6.7f, 14}, {20, 6.7f, 14}, {-20, 6.7f, 38}, {20, 6.7f, 38}};
static void place(Node *n) {
  Mtx m; const float *s = n->scl;
  if (n->aimed) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m[i][j] = n->R[i][j] * s[j];
  else {
    const float a = n->rot[0], b = n->rot[1], c = n->rot[2];
    if (a == 0 && b == 0 && c == 0) { memset(m, 0, sizeof m); m[0][0] = s[0]; m[1][1] = s[1]; m[2][2] = s[2]; }
    else {
      const float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), cc = cosf(c), sc = sinf(c);
      m[0][0] = cb * cc * s[0]; m[0][1] = -cb * sc * s[1]; m[0][2] = sb * s[2];
      m[1][0] = (ca * sc + sa * sb * cc) * s[0]; m[1][1] = (ca * cc - sa * sb * sc) * s[1]; m[1][2] = -sa * cb * s[2];
      m[2][0] = (sa * sc - ca * sb * cc) * s[0]; m[2][1] = (sa * cc + ca * sb * sc) * s[1]; m[2][2] = ca * cb * s[2];
    }
  }
  m[0][3] = n->pos[0]; m[1][3] = n->pos[1]; m[2][3] = n->pos[2];
  if (n->par) guMtxConcat(n->par->w, m, n->w); else guMtxCopy(m, n->w);
  const float z = fmaxf(fabsf(s[0]), fmaxf(fabsf(s[1]), fabsf(s[2]))); n->big = (n->par ? n->par->big : 1) * z;
  if (n->kind == 1) {                              // the two lamps that light it most
    float d0 = 1e9f, d1 = 1e9f; n->lamp[0] = n->lamp[1] = -1;
    for (int i = 0; i < 6; i++) { const float dx = LAMPS[i][0] - n->w[0][3], dy = LAMPS[i][1] - n->w[1][3], dz = LAMPS[i][2] - n->w[2][3], d = dx * dx + dy * dy + dz * dz; if (d < d0) { d1 = d0; n->lamp[1] = n->lamp[0]; d0 = d; n->lamp[0] = i; } else if (d < d1) { d1 = d; n->lamp[1] = i; } }
    if (n->geo && n->geo->rad > 15) n->lamp[0] = 99;        // the floor: all of them
  }
  n->dirty = false;
}
void node_world(Node *n) { if (n->par) node_world(n->par); place(n); n->dirty = true; }
void node_aim(Node *n, const float at_[3], bool cam) {
  float z[3], x[3], y[3]; const float *p = n->pos; float w[3] = {p[0], p[1], p[2]}; if (n->par && n->par != g3_scene) { node_world(n); w[0] = n->w[0][3]; w[1] = n->w[1][3]; w[2] = n->w[2][3]; }
  for (int i = 0; i < 3; i++) z[i] = cam ? w[i] - at_[i] : at_[i] - w[i];
  float l = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]); if (l < 1e-6f) { z[2] = l = 1; } for (int i = 0; i < 3; i++) z[i] /= l;
  x[0] = z[2]; x[1] = 0; x[2] = -z[0]; l = sqrtf(x[0] * x[0] + x[2] * x[2]); if (l < 1e-5f) { x[0] = 1; x[2] = 0; l = 1; } x[0] /= l; x[2] /= l;
  y[0] = z[1] * x[2] - z[2] * x[1]; y[1] = z[2] * x[0] - z[0] * x[2]; y[2] = z[0] * x[1] - z[1] * x[0];
  for (int i = 0; i < 3; i++) { n->R[i][0] = x[i]; n->R[i][1] = y[i]; n->R[i][2] = z[i]; }
  n->aimed = n->dirty = true;
}

// ---------- drawing ----------
typedef struct { Node *n; int part; float d; } Late;
static Late late[900]; static int nlate; static const Mat *now; static int now_how; static bool cam_kids; static u8 slot[6];        // slot: which of the chip's lights each lamp is
static GXColor c4(const float *c, float k, float a) { GXColor o; u8 *p = &o.r; for (int i = 0; i < 3; i++) { const float v = c[i] * k; p[i] = v >= 1 ? 255 : v <= 0 ? 0 : v * 255; } o.a = a * 255; return o; }
static void use(const Mat *m, const Node *n) {
  const int lit = m->basic || cam_kids ? 0 : n->lamp[0] == 99 ? slot[0] | slot[1] | slot[2] | slot[3] | slot[4] | slot[5] : slot[n->lamp[0]] | slot[n->lamp[1]], how = lit | cam_kids << 9;
  if (m == now && how == now_how) return;
  now = m; now_how = how;
  GXTexObj *t = m->pic ? cv_tex(m->pic->cv) : NULL;
  const float op = m->op; static const float WHITE_[3] = {1, 1, 1};
  GX_SetCullMode(m->both ? GX_CULL_NONE : GX_CULL_BACK);
  if (m->basic) { GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE); GX_SetChanMatColor(GX_COLOR0A0, c4(t ? WHITE_ : m->col, 1, op)); }
  else {
    const float k = 1 - m->metal * .28f;
    GX_SetChanCtrl(GX_COLOR0, GX_ENABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT0 | (cam_kids ? 0 : lit | (g3_view.spot_on > 0 ? GX_LIGHT1 : 0)), GX_DF_CLAMP, GX_AF_SPOT);
    GX_SetChanCtrl(GX_ALPHA0, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
    GX_SetChanMatColor(GX_COLOR0A0, c4(m->col, k, op));
  }
  float shine[3]; const float g = m->basic ? 0 : (1 - m->rough) * (.08f + .38f * m->metal) * op; for (int i = 0; i < 3; i++) shine[i] = g * (1 + (m->col[i] - 1) * m->metal);
  GX_SetChanCtrl(GX_COLOR1A1, GX_ENABLE, GX_SRC_REG, GX_SRC_REG, m->basic ? GX_LIGHTNULL : GX_LIGHT7, GX_DF_NONE, GX_AF_SPEC);
  GX_SetChanMatColor(GX_COLOR1A1, c4(shine, 1, 1));
  GX_SetTevColor(GX_TEVREG0, c4(m->emi, powf(m->ei, .8f), 1));
  // the picture's colours are already times its alpha; everything's blended that way
  if (t) {
    GX_LoadTexObj(t, GX_TEXMAP0); GX_SetNumTexGens(1);
    if (m->pic->rx != 1 || m->pic->ry != 1) { Mtx s; guMtxScale(s, m->pic->rx, m->pic->ry, 1); GX_LoadTexMtxImm(s, GX_TEXMTX0, GX_MTX2x4); GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0); } else GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
  } else GX_SetNumTexGens(0);
  GX_SetNumTevStages(2);
  GX_SetTevOrder(GX_TEVSTAGE0, t ? GX_TEXCOORD0 : GX_TEXCOORDNULL, t ? GX_TEXMAP0 : GX_TEXMAP_NULL, GX_COLOR0A0);
  GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, t ? GX_CC_TEXC : GX_CC_ONE, GX_CC_RASC, m->basic ? GX_CC_ZERO : GX_CC_C0); GX_SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
  GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, t ? GX_CA_TEXA : GX_CA_RASA, t ? GX_CA_RASA : GX_CA_RASA, GX_CA_ZERO); GX_SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
  if (!t) { GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA); }
  GX_SetTevOrder(GX_TEVSTAGE1, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR1A1);       // times how solid it is, and its shine on top
  GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_C1, GX_CC_RASC); GX_SetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, m->basic ? GX_CS_SCALE_1 : GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
  GX_SetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV); GX_SetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
  const float o = m->basic ? op : op * .63f, o3[3] = {o, o, o}; GX_SetTevColor(GX_TEVREG1, c4(o3, 1, 1));       // what's lit comes out a quarter brighter, like the page's film-like colours
}
static bool see_through(const Mat *m) { return m->op < .999f || m->add || (m->clear && m->pic && !m->pic->cv->solid); }
static void give(const Node *n, int part) {
  const Mat *m = n->mat[n->mats > 1 ? part : 0]; if (!m || m->hidden) return;
  use(m, n); const Part *p = &n->geo->part[part]; if (p->len) { GX_CallDispList(p->dl, p->len); g3_drawn++; g3_tris += p->len / VSIZE; }
}
static void aim(const Node *n, bool nudge) {
  Mtx mv, nm; guMtxConcat(view, n->w, mv);
  for (int j = 0; j < 3; j++) { const float l = sqrtf(mv[0][j] * mv[0][j] + mv[1][j] * mv[1][j] + mv[2][j] * mv[2][j]), k = l > 1e-9f ? 1 / l : 0; nm[0][j] = mv[0][j] * k; nm[1][j] = mv[1][j] * k; nm[2][j] = mv[2][j] * k; }
  nm[0][3] = nm[1][3] = nm[2][3] = 0;
  if (nudge) for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) mv[i][j] *= .9985f;       // a touch nearer the eye, so what it lies on doesn't show through
  GX_LoadPosMtxImm(mv, GX_PNMTX0); GX_LoadNrmMtxImm(nm, GX_PNMTX0);
}
static void walk(Node *n, bool moved) {
  if (!n->vis) { if (moved) n->dirty = true; return; }
  if (n->dirty || moved) { place(n); moved = true; }
  if (n->kind && (n->geo || n->kind == 2)) {
    const float x = n->w[0][3], y = n->w[1][3], z = n->w[2][3], r = n->kind == 2 ? n->big : n->geo->rad * n->big;
    const float d = -(view[2][0] * x + view[2][1] * y + view[2][2] * z + view[2][3]), h = view[0][0] * x + view[0][1] * y + view[0][2] * z + view[0][3], v = view[1][0] * x + view[1][1] * y + view[1][2] * z + view[1][3];
    const bool in = n->far || (d > -r && fabsf(h) < (d + r) * tanx * 1.02f + r * 1.5f && v < (d + r) * tany * 1.02f + r * 1.5f && -v < (d + r) * tany * 1.02f + r * 1.5f && r * 240 > d * tany * .55f);       // on the screen, and big enough to see
    if (in && n->mat[0]) {
      bool opaque = n->kind == 1;
      if (opaque && n->mats <= 1) { Mat *m = n->mat[0]; if (m->pic && m->clear && m->pic->cv->dirty) cv_tex(m->pic->cv); opaque = !see_through(m); }
      if (opaque) { aim(n, n->mats <= 1 && n->mat[0]->offset); for (int i = 0; i < n->geo->parts; i++) give(n, i); }
      else if (nlate < 900) late[nlate++] = (Late){n, 0, d - n->order * 1000 - (n->kind == 1 && n->mat[0]->offset ? .01f : 0)};
    }
  }
  for (Node *k = n->kid; k; k = k->next) if (k != g3_cam) walk(k, moved);
}
static int behind(const void *a, const void *b) { const float x = ((const Late *)a)->d, y = ((const Late *)b)->d; return x < y ? 1 : x > y ? -1 : 0; }
static void quad(float w, float h) {
  GX_Begin(GX_QUADS, FMT, 4);
  for (int i = 0; i < 4; i++) { const float u = i == 1 || i == 2, v = i >= 2; GX_Position3f32((u - .5f) * w, (.5f - v) * h, 0); GX_Normal3s8(0, 0, 63); GX_TexCoord2s16(u * 4096, v * 4096); }
  GX_End();
}
static void rest(void) {                            // what can be seen through, from the back
  qsort(late, nlate, sizeof *late, behind);
  GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE); now = NULL;
  for (int i = 0; i < nlate; i++) {
    Node *n = late[i].n; const Mat *m = n->mat[0];
    GX_SetBlendMode(GX_BM_BLEND, m->add ? GX_BL_ONE : GX_BL_ONE, m->add ? GX_BL_ONE : GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    if (n->kind == 1) { aim(n, m->offset); for (int p = 0; p < n->geo->parts; p++) give(n, p); continue; }
    const float *s = n->scl; Mtx e; guMtxIdentity(e); float w = s[0], h = s[1]; const guVector p = {n->w[0][3], n->w[1][3], n->w[2][3]}; guVector q; guVecMultiply(view, (guVector *)&p, &q);
    if (n->far) { w *= -q.z; h *= -q.z; }
    e[0][3] = q.x; e[1][3] = q.y; e[2][3] = q.z; GX_LoadPosMtxImm(e, GX_PNMTX0); use(m, n);
    if (m->pic) { GX_SetChanMatColor(GX_COLOR0A0, c4(m->col, 1, m->op)); now = NULL; }
    quad(w, h);
  }
  nlate = 0;
}
static void light(int id, float x, float y, float z, float r, float g, float b, float k1, float k2) {
  GXLightObj l; memset(&l, 0, sizeof l); guVector p = {x, y, z}, v; if (cam_kids) v = p; else guVecMultiply(view, &p, &v);
  const float c[3] = {r, g, b}; GX_InitLightPos(&l, v.x, v.y, v.z); GX_InitLightColor(&l, c4(c, 1, 1)); GX_InitLightDir(&l, 0, -1, 0); GX_InitLightAttn(&l, 1, 0, 0, 1, k1, k2); GX_LoadLightObj(&l, id);
}
static void lights(void) {
  const View *V = &g3_view;
  light(GX_LIGHT0, cam_kids ? 30 : 1000, 3000, 1400, .58f, .53f, .47f, 0, 0);                                     // the sun
  if (!cam_kids) {
    const bool sp = V->spot_on > 0; int out = -1, id = sp ? 2 : 1; float most = -1;                               // the spotlight needs one of the six lamps' lights: the furthest lamp's
    if (sp) { light(GX_LIGHT1, V->spot[0], V->spot[1], V->spot[2], .62f * V->spot_on, .59f * V->spot_on, .52f * V->spot_on, .02f, .006f); for (int i = 0; i < 6; i++) { const float d = hypotf(LAMPS[i][0] - V->spot[0], LAMPS[i][2] - V->spot[2]); if (d > most) { most = d; out = i; } } }
    for (int i = 0; i < 6; i++) { slot[i] = 0; if (i != out) { slot[i] = 1 << id++; light(slot[i], LAMPS[i][0], LAMPS[i][1], LAMPS[i][2], 1, .8f, .56f, .03f, .0075f); } }
  }
  GXLightObj l; memset(&l, 0, sizeof l); guVector d = {-.3f, -.75f, -.42f}, e; if (cam_kids) e = d; else guVecMultiplySR(view, &d, &e); guVecNormalize(&e);
  GX_InitSpecularDir(&l, e.x, e.y, e.z); GX_InitLightColor(&l, (GXColor){255, 240, 210, 255}); GX_InitLightShininess(&l, 18); GX_LoadLightObj(&l, GX_LIGHT7);
}
static void camera(void) {
  Node *c = g3_cam; if (c->par) place(c); else place(c); Mtx m; guMtxCopy(c->w, m); guMtxInverse(m, view);
  const float n = g3_view.floor ? 2 : .05f, f = g3_view.floor ? 170 : 90, full = GH + g3_view.lift;
  tanx = tanf(g3_view.fov * PI_ / 360) * gW / GH; tany = tanx * full / gW;      // the picture's the bottom part of a taller one, so the panel doesn't cover the game
  const float T = n * tany; guFrustum(proj, T - 2 * T * g3_view.lift / full, -T, -n * tanx, n * tanx, n, f);
}
void g3_draw(void) {
  g3_drawn = g3_tris = nlate = 0; cam_kids = false;
  camera();
  gfx_solid(0, 0, gW, GH); GX_LoadProjectionMtx(proj, GX_PERSPECTIVE);
  GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); GX_SetVtxDesc(GX_VA_NRM, GX_DIRECT); GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
  GX_SetVtxAttrFmt(FMT, GX_VA_POS, GX_POS_XYZ, GX_F32, 0); GX_SetVtxAttrFmt(FMT, GX_VA_NRM, GX_NRM_XYZ, GX_S8, 6); GX_SetVtxAttrFmt(FMT, GX_VA_TEX0, GX_TEX_ST, GX_S16, 12);
  GX_SetNumChans(2); GX_SetCurrentMtx(GX_PNMTX0); GX_SetNumIndStages(0);
  GX_SetChanAmbColor(GX_COLOR0A0, (GXColor){112, 92, 88, 255}); GX_SetChanAmbColor(GX_COLOR1A1, (GXColor){0, 0, 0, 0});
  GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE); GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR); GX_SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
  GX_SetFog(GX_FOG_PERSP_LIN, 60, 150, g3_view.floor ? 2 : .05f, g3_view.floor ? 170 : 90, (GXColor){10, 5, 7, 255});
  now = NULL; lights(); walk(g3_scene, false); rest();
  bool any_ = false; for (Node *k = g3_cam->kid; k; k = k->next) any_ |= k->vis;
  if (any_) {                                      // hands, held up in front of the camera
    Mtx i; GX_SetFog(GX_FOG_NONE, 0, 1, .1f, 1, (GXColor){0, 0, 0, 0}); guMtxCopy(view, i); cam_kids = true; guMtxIdentity(view);
    Mtx44 p; guPerspective(p, g3_view.fov, gW / GH, .02f, 10); GX_LoadProjectionMtx(p, GX_PERSPECTIVE); tany = tanf(g3_view.fov * PI_ / 360); tanx = tany * gW / GH;
    Node eye = {0}; guMtxIdentity(eye.w); eye.big = 1;
    GX_SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE); gfx_flat();      // (in front of everything)
    gfx_solid(0, 0, gW, GH); GX_LoadProjectionMtx(p, GX_PERSPECTIVE);
    GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); GX_SetVtxDesc(GX_VA_NRM, GX_DIRECT); GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT); GX_SetNumChans(2);
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE); GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    now = NULL; lights();
    Node *par = g3_cam; Mtx keep; guMtxCopy(par->w, keep); const float big = par->big; guMtxIdentity(par->w); par->big = 1;
    for (Node *k = par->kid; k; k = k->next) { k->dirty = true; walk(k, true); }
    rest(); guMtxCopy(keep, par->w); par->big = big; guMtxCopy(i, view); cam_kids = false;
  }
  GX_SetNumChans(1); GX_SetNumTevStages(1);
  gfx_flat(); GX_SetChanCtrl(GX_COLOR1A1, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
}
void g3_ray(float x, float y, float o[3], float d[3]) {
  const float full = GH + g3_view.lift, t = tanf(g3_view.fov * PI_ / 360), vx = (x / gW * 2 - 1) * t * gW / GH, vy = (1 - (y + g3_view.lift) / full * 2) * t * full / GH;
  const MtxP w = g3_cam->w; for (int i = 0; i < 3; i++) { o[i] = w[i][3]; d[i] = w[i][0] * vx + w[i][1] * vy - w[i][2]; }
}
bool g3_spot(const float w[3], float *x, float *y) {
  guVector p = {w[0], w[1], w[2]}, q; guVecMultiply(view, &p, &q); if (q.z > -.1f) return false;
  const float full = GH + g3_view.lift, t = tanf(g3_view.fov * PI_ / 360); *x = (q.x / -q.z / (t * gW / GH) + 1) / 2 * gW; *y = (1 - q.y / -q.z / (t * full / GH)) / 2 * full - g3_view.lift; return true;
}
void g3_open(void) { g3_view = (View){.fov = 55, .floor = true}; }
void g3_close(void) { while (geos) { Geo *g = geos; geos = g->next; for (int i = 0; i < 6; i++) free(g->part[i].dl); free(g); } }
