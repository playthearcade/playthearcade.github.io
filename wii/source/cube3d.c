#include "cube3d.h"
#include "pack.h"
#include <malloc.h>
#include <math.h>
#include <ogc/cache.h>
#include <stdlib.h>
#include <string.h>

#define SKY 0x7fb3d9ffu
#define NEAR 30
#define FAR 420
#define SX 48.0f                                  // what the shadow picture covers, either side of the middle
#define SZ 26.4f
#define SW 640
#define SH 352
static const u8 *models;
static Tex t_edge, t_glow;
static GXTexObj o_still, o_shade;
static void *still, *shade;                       // shadows: what never moves, and all of it
static bool still_ok;
static u32 *pal;                                  // [kind][skin][colour]
static void *land; static u32 land_n;             // the grass
static struct { s16 list; float x, y, z, sx, sy, sz, ry, rx; bool dark; } thing[200];
static int things;
static float vx, vy, vw = 640, vh = 480, dist = 100, ex, ey, ez, quake;
#define TILT 1.1f
#define FOC 3.0776835f                            // 36 degrees up and down
static float frnd(float a, float b) { return a + (rand() / (RAND_MAX + 1.0f)) * (b - a); }

// ---------- little moving things that only look nice ----------
typedef struct { float x, y, z, vx, vy, vz, life, max, base, grow, op; Col c; bool add; } Glow;
typedef struct { float x, y, z, vx, vy, vz, life, s; Col c; } Chip;
typedef struct { float a[3], b[3], t, max; Col c; } Line;
typedef struct { float x, z, r, t; } Frost;
static Glow glow[500]; static Chip chip[400]; static Line trace[32]; static Frost frost[32];
static int nglow, nchip, ntrace, nfrost, at_trace;
static void puff(float x, float y, float z, float vx_, float vy_, float vz_, float life, float size, float grow, Col c, bool add) { if (nglow < 500) glow[nglow++] = (Glow){x, y, z, vx_, vy_, vz_, life, life, size, grow, add ? 1 : .7f, c, add}; }
static void line(const double *a, double x, double y, double z, double life, Col c) { Line *l = &trace[at_trace++ % 24]; if (ntrace < 24) ntrace++; *l = (Line){{a[0], a[1], a[2]}, {x, y, z}, life, life, c}; }
void c3_shake(double v) { if (quake < v) quake = v; }
void c3_fx(int w, const double a[3], const double b[3], double s, unsigned c) {
  const float x = a[0], y = a[1], z = a[2];
  switch (w) {
    case CUX_FLASH: puff(x, y, z, 0, 0, 0, .08f, s, s, c, true); break;
    case CUX_BURST: for (int i = 0; i < (int)y && nchip < 400; i++) { const float k = s; chip[nchip++] = (Chip){x + frnd(-.3f, .3f) * k, frnd(.3f, .9f) * k, z + frnd(-.3f, .3f) * k, frnd(-4, 4), frnd(3, 7), frnd(-4, 4), frnd(.6f, 1), frnd(.12f, .28f) * k, c}; } break;
    case CUX_PUFF: for (int i = 0; i < 10; i++) { const float t = i * .62831853f; puff(x + cosf(t), .4f, z + sinf(t), cosf(t) * 2, .6f, sinf(t) * 2, .5f, 1, 1.2f, 0xe8e2d0ff, false); } break;
    case CUX_TRACER: line(a, b[0], b[1], b[2], s, c); break;
    case CUX_FROST: if (nfrost < 32) frost[nfrost++] = (Frost){x, z, s, 0}; break;
    case CUX_FIRE: for (int i = 0; i < 2; i++) { const float sp = frnd(6, 9); puff(x, y, z, sinf(b[0]) * sp + frnd(-1.5f, 1.5f), frnd(0, 1), cosf(b[0]) * sp + frnd(-1.5f, 1.5f), .5f, .7f, 1.6f, rand() & 1 ? 0xff7a1aff : 0xffc04dff, true); } break;
    case CUX_PELLETS: c3_shake(.05); for (int i = 0; i < 7; i++) { const float t = b[0] + frnd(-b[1], b[1]), r = frnd(2.5f, b[2]); line(a, x + sinf(t) * r, frnd(.3f, 1.2f), z + cosf(t) * r, .06, 0xffe2a0ff); } break;
    case CUX_TRAIL: if (frnd(0, 1) < .8f) puff(x, y, z, frnd(-.3f, .3f), .4f, frnd(-.3f, .3f), .3f, .5f, .6f, 0xffa23aff, true); break;
    case CUX_HURT: c3_shake(.25); break;
    case CUX_BOOM: {
      const double q[3] = {x, 10, z};
      puff(x, .8f, z, 0, 0, 0, .08f, 2.4f, 2.4f, 0xff9a3cff, true); c3_fx(CUX_BURST, q, q, 1.2, 0x4b4b4bff); c3_shake(.12);
      for (int i = 0; i < 8; i++) puff(x + frnd(-1, 1), .6f, z + frnd(-1, 1), frnd(-2, 2), frnd(2, 4), frnd(-2, 2), .45f, 1.4f, 2.2f, 0xffb347ff, true); }
  }
}
void c3_clear(void) { nglow = nchip = ntrace = nfrost = 0; quake = 0; }
void c3_step(double d) {
  const float dt = d;
  for (int i = nglow - 1; i >= 0; i--) { Glow *g = &glow[i]; if ((g->life -= dt) <= 0) { *g = glow[--nglow]; continue; } g->x += g->vx * dt; g->y += g->vy * dt; g->z += g->vz * dt; }
  for (int i = nchip - 1; i >= 0; i--) {
    Chip *g = &chip[i]; if ((g->life -= dt) <= 0) { *g = chip[--nchip]; continue; }
    g->vy -= 18 * dt; g->x += g->vx * dt; g->y += g->vy * dt; g->z += g->vz * dt; g->s *= 1 - dt * .8f;
    if (g->y < .05f) { g->y = .05f; g->vx *= .5f; g->vz *= .5f; g->vy = 0; }
  }
  for (int i = 0; i < ntrace; i++) trace[i].t -= dt;
  for (int i = nfrost - 1; i >= 0; i--) if ((frost[i].t += dt) >= .45f) frost[i] = frost[--nfrost];
  quake = quake > dt * .6f ? quake - dt * .6f : 0;
}

// ---------- the land ----------
static void thing_add(int l, float x, float y, float z, float sx, float sy, float sz, float ry, float rx, bool dark) { if (things < 200) { thing[things].list = l; thing[things].x = x; thing[things].y = y; thing[things].z = z; thing[things].sx = sx; thing[things].sy = sy; thing[things].sz = sz; thing[things].ry = ry; thing[things].rx = rx; thing[things].dark = dark; things++; } }
void c3_land(void) {
  const double bx = 33.5, bz = cu_path[CU_PATH - 1][1], tx = -32.5, tz = cu_path[0][1];
  things = 0; CG.nobst = 0; still_ok = false;
  #define OB(X, Z, R) if (CG.nobst < CU_OBST) { CG.obst[CG.nobst].x = X; CG.obst[CG.nobst].z = Z; CG.obst[CG.nobst].r = R; CG.nobst++; }
  for (int i = 0; i < CU_PATH - 1; i++) {                          // pebbles on the road
    const double ax = cu_path[i][0], az = cu_path[i][1], dx0 = cu_path[i + 1][0] - ax, dz0 = cu_path[i + 1][1] - az, len = fabs(dx0) + fabs(dz0), dx = dx0 / len, dz = dz0 / len;
    for (double t = 2; t < len - 1; t += 3.2) thing_add(CUL_PEBBLE, ax + dx * t + frnd(-1.1f, 1.1f) * (dz ? 1 : 0), .055f, az + dz * t + frnd(-1.1f, 1.1f) * (dx ? 1 : 0), .25f, .09f, .25f, frnd(0, 1), 0, false);
  }
  for (int i = 0, n = 0; i < 400 && n < 70; i++) {
    const double x = frnd(-CU_FW / 2 - 14, CU_FW / 2 + 14), z = frnd(-CU_FH / 2 - 12, CU_FH / 2 + 12);
    if (fabs(x) < CU_FW / 2 - 1 && fabs(z) < CU_FH / 2 - 1 && frnd(0, 1) < .72f) continue;
    if (cu_path_dist(x, z) < CU_PW / 2 + 2.2 || hypot(x - bx, z - bz) < 9 || hypot(x - tx, z - tz) < 9) continue;
    const float s = frnd(.8f, 1.3f); thing_add(frnd(0, 1) < .6f ? CUL_TREE0 + (int)frnd(0, 2.99f) : CUL_FIR, x, 0, z, s, s, s, 0, 0, true); OB(x, z, 1.1 * s) n++;
  }
  for (int i = 0; i < 14; i++) {
    const double x = frnd(-CU_FW / 2 + 2, CU_FW / 2 - 2), z = frnd(-CU_FH / 2 + 2, CU_FH / 2 - 2);
    if (cu_path_dist(x, z) < CU_PW / 2 + 1.5 || hypot(x - bx, z - bz) < 8) continue;
    const float s = frnd(.4f, .9f); thing_add(CUL_ROCK, x, s * .4f, z, s, s, s, frnd(0, 1), frnd(0, 1), true); OB(x, z, s + .3)
  }
  for (int i = 0; i < 40; i++) { const double x = frnd(-CU_FW / 2, CU_FW / 2), z = frnd(-CU_FH / 2, CU_FH / 2); if (cu_path_dist(x, z) >= CU_PW / 2 + .6) thing_add(CUL_PETAL0 + (int)frnd(0, 2.99f), x, .12f, z, .18f, .18f, .18f, frnd(0, 1), 0, false); }
  // the grass: every corner of an 80 by 50 net its own green, darker beyond the field
  static u32 col[51][81];
  for (int j = 0; j <= 50; j++) for (int i = 0; i <= 80; i++) {
    const float x = (i / 80.0f - .5f) * (CU_FW + 90), z = (j / 50.0f - .5f) * (CU_FH + 70), ax = fabsf(x) - CU_FW / 2, az = fabsf(z) - CU_FH / 2, out = ax > az ? ax : az;
    col[j][i] = lerpc(lerpc(0x6fae4aff, 0x5d9a3eff, frnd(0, 1)), 0x3f6f2cff, out < 0 ? 0 : out > 10 ? 1 : out / 10);
  }
  const int size = 50 * (3 + 81 * 2 * 20) + 64;
  if (!land) land = memalign(32, (size + 31) & ~31);
  if (!land) return;
  DCInvalidateRange(land, (size + 31) & ~31);
  GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT); GX_SetVtxDesc(GX_VA_CLR1, GX_DIRECT);
  GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_POS, GX_POS_XYZ, GX_F32, 0); GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0); GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
  GX_BeginDispList(land, (size + 31) & ~31);
  for (int j = 0; j < 50; j++) {
    GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT3, 162);
    for (int i = 0; i <= 80; i++) for (int k = 0; k < 2; k++) { GX_Position3f32((i / 80.0f - .5f) * (CU_FW + 90), 0, ((j + k) / 50.0f - .5f) * (CU_FH + 70)); GX_Color1u32(col[j + k][i]); GX_Color1u32(col[j + k][i]); }
    GX_End();
  }
  land_n = GX_EndDispList();
  gfx_flat();
}
void c3_load(void) {
  int n;
  models = pack_data("models", &n);
  if (models) DCFlushRange((void *)models, n);
  pack_tex(&t_edge, "edge"); pack_tex(&t_glow, "glow");
  if (!pal) pal = memalign(32, CU_KINDS * 4 * CU_PAL * 4);
  if (!still) still = memalign(32, SW * SH);
  if (!shade) shade = memalign(32, SW * SH);
  if (!pal || !still || !shade || !models) return;
  for (int k = 0; k < CU_KINDS; k++) for (int s = 0; s < 4; s++) { u32 *p = pal + (k * 4 + s) * CU_PAL; memcpy(p, cu_pal, CU_PAL * 4); for (int i = 0; i < 4; i++) p[i] = cu_kinds[k].look[i]; p[4] = cu_skin[s]; }
  DCFlushRange(pal, CU_KINDS * 4 * CU_PAL * 4); DCFlushRange(still, SW * SH); DCFlushRange(shade, SW * SH);
  GX_InitTexObj(&o_still, still, SW, SH, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE); GX_InitTexObj(&o_shade, shade, SW, SH, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
  c3_clear();
  c3_land();
}
void c3_free(void) { free(pal); free(still); free(shade); free(land); pal = NULL; still = shade = land = NULL; models = NULL; }

static bool dark = true;
void c3_shadows(bool on) { dark = on; if (!on && shade) { memset(shade, 0, SW * SH); DCFlushRange(shade, SW * SH); } }

// ---------- the camera ----------
static void eye(float d) { ex = 0; ey = sinf(TILT) * d; ez = 1.2f + cosf(TILT) * d; }
static void look_at(float x, float y, float z, float *px, float *py) {
  const float c = cosf(TILT), s = sinf(TILT), rx = x - ex, ry = y - ey, rz = z - ez, depth = -(ry * s + rz * c), up = ry * c - rz * s;
  *px = rx / depth * FOC * vh / vw; *py = up / depth * FOC;
}
void c3_stage(float x, float y, float w, float h) {
  vx = x; vy = y; vw = w; vh = h;
  float lo = 10, hi = 300;
  for (int i = 0; i < 30; i++) {                                   // back off until the whole field fits
    const float d = (lo + hi) / 2; bool ok = true;
    eye(d);
    for (int k = 0; k < 4; k++) { float a, b; look_at((k & 1 ? 1 : -1) * (CU_FW / 2 + 4), 0, (k & 2 ? 1 : -1) * (CU_FH / 2 + 1), &a, &b); if (fabsf(a) > 1 || fabsf(b) > 1) ok = false; }
    if (ok) hi = d; else lo = d;
  }
  dist = hi; eye(dist);
}
void c3_point(double x, double y, double z, float *sx, float *sy) { float a, b; eye(dist); look_at(x, y, z, &a, &b); *sx = vx + (a + 1) / 2 * vw; *sy = vy + (1 - b) / 2 * vh; }
bool c3_ground(float x, float y, double *wx, double *wz) {
  const float a = (x - vx) / vw * 2 - 1, b = 1 - (y - vy) / vh * 2, c = cosf(TILT), s = sinf(TILT);
  const float dx = a * vw / vh / FOC, dy = b / FOC * c - s, dz = -b / FOC * s - c;
  eye(dist);
  if (dy >= -.01f) return false;
  const float t = -ey / dy;
  *wx = ex + dx * t; *wz = ez + dz * t;
  return true;
}

// ---------- drawing ----------
static Mtx view;
static bool flatten;                              // this is the shadows' turn
static const Mtx squash = {{1, .5f, 0, 0}, {0, .4166667f, -1, 0}, {0, 0, 0, -1}};      // along the sun's rays onto the ground
static void mat(Mtx m, float x, float y, float z, float ry, float sx, float sy, float sz) {
  const float c = cosf(ry), s = sinf(ry);
  m[0][0] = c * sx; m[0][1] = 0; m[0][2] = s * sz; m[0][3] = x; m[1][0] = 0; m[1][1] = sy; m[1][2] = 0; m[1][3] = y; m[2][0] = -s * sx; m[2][1] = 0; m[2][2] = c * sz; m[2][3] = z;
}
static void use(Mtx m) {
  Mtx e;
  if (flatten) { guMtxConcat((MtxP)squash, m, e); GX_LoadPosMtxImm(e, GX_PNMTX0); return; }
  Mtx n;
  for (int c = 0; c < 3; c++) { const float l = 1 / sqrtf(m[0][c] * m[0][c] + m[1][c] * m[1][c] + m[2][c] * m[2][c]); for (int r = 0; r < 3; r++) n[r][c] = m[r][c] * l; }
  n[0][3] = n[1][3] = n[2][3] = 0;
  guMtxConcat(view, m, e); GX_LoadPosMtxImm(e, GX_PNMTX0);
  guMtxConcat(view, n, e); GX_LoadNrmMtxImm(e, GX_PNMTX0);
}
static void model(int l) { GX_CallDispList((void *)(models + cu_lists[l][0]), cu_lists[l][1]); }
static void clothes(int kind, int skin) { u32 *p = pal + (kind * 4 + skin) * CU_PAL; GX_SetArray(GX_VA_CLR0, p, 4); GX_SetArray(GX_VA_CLR1, p, 4); }
static void lists(void) {                         // what the models are made of
  GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); GX_SetVtxDesc(GX_VA_NRM, GX_DIRECT); GX_SetVtxDesc(GX_VA_CLR0, GX_INDEX8); GX_SetVtxDesc(GX_VA_CLR1, GX_INDEX8);
  GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_POS, GX_POS_XYZ, GX_S16, 9); GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_NRM, GX_NRM_XYZ, GX_S8, 6);
  GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0); GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
  clothes(0, 0);
}
static void loose(bool nrm, bool tex) {           // what's sent one corner at a time: VTXFMT2, its colour from the chip's own register unless it isn't lit
  GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); if (nrm) GX_SetVtxDesc(GX_VA_NRM, GX_DIRECT); else GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT); if (tex) GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
  GX_SetVtxAttrFmt(GX_VTXFMT2, GX_VA_POS, GX_POS_XYZ, GX_F32, 0); GX_SetVtxAttrFmt(GX_VTXFMT2, GX_VA_NRM, GX_NRM_XYZ, GX_S8, 6); GX_SetVtxAttrFmt(GX_VTXFMT2, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0); GX_SetVtxAttrFmt(GX_VTXFMT2, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
}
enum { LIT, LIT_TEX, LIT_SHADE, PLAIN, PLAIN_TEX };
static void paint(int how, bool reg) {            // how a pixel gets its colour; reg: what's lit is one colour, set with tint()
  const bool lit = how <= LIT_SHADE, tex = how != LIT && how != PLAIN;
  const u8 src = reg ? GX_SRC_REG : GX_SRC_VTX;
  GX_SetNumChans(lit ? 2 : 1); GX_SetNumTevStages(lit ? 2 : 1); GX_SetNumTexGens(tex ? 1 : 0);
  if (lit) {
    GX_SetChanCtrl(GX_COLOR0A0, GX_ENABLE, GX_SRC_REG, src, GX_LIGHT0, GX_DF_SIGNED, GX_AF_NONE);
    GX_SetChanCtrl(GX_COLOR1A1, GX_ENABLE, GX_SRC_REG, src, GX_LIGHT1, GX_DF_CLAMP, GX_AF_NONE);
    GX_SetChanCtrl(GX_ALPHA0, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
    GX_SetChanCtrl(GX_ALPHA1, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
  } else GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
  if (tex) { if (how == LIT_SHADE) GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_POS, GX_TEXMTX0); else GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY); }
  GX_SetTevOrder(GX_TEVSTAGE0, tex ? GX_TEXCOORD0 : GX_TEXCOORDNULL, tex ? GX_TEXMAP0 : GX_TEXMAP_NULL, GX_COLOR0A0);
  GX_SetTevOrder(GX_TEVSTAGE1, tex ? GX_TEXCOORD0 : GX_TEXCOORDNULL, tex ? GX_TEXMAP0 : GX_TEXMAP_NULL, GX_COLOR1A1);
  for (int i = 0; i < 2; i++) { const u8 s = GX_TEVSTAGE0 + i; GX_SetTevColorOp(s, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GX_SetTevAlphaOp(s, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); }
  if (how == LIT_TEX) GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO); else GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
  GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, how == PLAIN_TEX ? GX_CA_TEXA : GX_CA_RASA, GX_CA_ZERO);
  if (how != PLAIN_TEX) GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
  if (how == LIT_TEX) GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_CPREV);
  else if (how == LIT_SHADE) GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_RASC, GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV);
  else GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
  GX_SetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
}
static GXColor gx(Col c) { return (GXColor){c >> 24, c >> 16, c >> 8, c}; }
static void tint(Col c) { GX_SetChanMatColor(GX_COLOR0A0, gx(c)); GX_SetChanMatColor(GX_COLOR1A1, gx(c)); }
static void box(float x, float y, float z, float w, float h, float d) {      // 24 corners with their directions, and where they are on the cubes' picture
  static const s8 F[6][3][3] = {{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
  static const s8 C[4][2] = {{-1, 1}, {-1, -1}, {1, -1}, {1, 1}};
  w /= 2; h /= 2; d /= 2;
  for (int f = 0; f < 6; f++) for (int k = 0; k < 4; k++) {
    const s8 *n = F[f][0], *u = F[f][1], *v = F[f][2];
    GX_Position3f32(x + (n[0] + C[k][0] * u[0] + C[k][1] * v[0]) * w, y + (n[1] + C[k][0] * u[1] + C[k][1] * v[1]) * h, z + (n[2] + C[k][0] * u[2] + C[k][1] * v[2]) * d);
    GX_Normal3s8(n[0] * 64, n[1] * 64, n[2] * 64); GX_TexCoord2f32((C[k][0] + 1) / 2.0f, (1 - C[k][1]) / 2.0f);
  }
}
static void unit(const CuUnit *t) {
  Mtx m, a;
  clothes(t->kind, t->skin);
  if (t->kind == CU_DEPOT || t->kind == CU_FARM) {
    mat(m, t->x, 0, t->z, t->aim, 1, 1, 1); use(m); model(t->kind == CU_FARM ? CUL_FARM : CUL_DEPOT);
    if (t->kind == CU_FARM) { mat(m, t->x, sinf(fmodf(gFrame * .0277778f + t->x, 6.2831853f)) * .03f, t->z, t->aim, 1, 1, 1); use(m); model(CUL_CROPS); }
    return;
  }
  const int l = t->body == 8 ? CUL_COMMANDO_BASE : t->body * 2;
  mat(m, t->x, 0, t->z, 0, 1.6f, 1.6f, 1.6f); use(m); model(l);
  mat(m, t->x, 0, t->z - t->kick * .12f * 1.6f, t->aim, 1.6f, 1.6f, 1.6f); use(m); model(l + 1);
  if (t->body == 8) { const float c = cosf(t->spin), s = sinf(t->spin); const Mtx r = {{c, -s, 0, .1f}, {s, c, 0, 1.18f}, {0, 0, 1, .95f}}; guMtxConcat(m, (MtxP)r, a); use(a); model(CUL_COMMANDO_SPIN); }
}
static void tank(const CuTank *k) {
  Mtx m, a; const Mtx r = {{1, 0, 0, 0}, {0, 1, 0, .72f}, {0, 0, 1, -.1f}};
  mat(m, k->x, 0, k->z, k->ry, 1, 1, 1); use(m); model(CUL_TANK); guMtxConcat(m, (MtxP)r, a); use(a); model(CUL_TURRET);
}
static void cube_mat(const CuCube *c, Mtx m) { const float hop = fabsf(sinf(fmodf(c->phase, 6.2831853f))), w = 1 + (1 - hop) * .08f; mat(m, c->x, hop * .35f * c->s, c->z, c->ry, w, 1 - (1 - hop) * .1f, w); }
static void along(Mtx m, const CuShot *s) {       // pointing where it's going
  float f[3] = {s->dx, s->dy, s->dz}, l = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); for (int i = 0; i < 3; i++) f[i] /= l;
  float r[3] = {f[2], 0, -f[0]}; l = sqrtf(r[0] * r[0] + r[2] * r[2]); if (l < .001f) { r[0] = 1; r[2] = 0; l = 1; } r[0] /= l; r[2] /= l;
  const float u[3] = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]}, k = s->rocket ? 1 : .05f, len = s->rocket ? 1 : .7f, p[3] = {s->x, s->y, s->z};
  for (int i = 0; i < 3; i++) { m[i][0] = r[i] * k; m[i][1] = u[i] * k; m[i][2] = f[i] * len; m[i][3] = p[i]; }
}
static void still_things(bool shadows) {
  Mtx m;
  clothes(0, 0);
  mat(m, 0, 0, 0, 0, 1, 1, 1); use(m); model(CUL_TUNNEL);
  mat(m, 33.5f, 0, cu_path[CU_PATH - 1][1], 0, 1, 1, 1); use(m); model(CUL_FORT);
  for (int i = 0; i < things; i++) {
    if (shadows && !thing[i].dark) continue;
    mat(m, thing[i].x, thing[i].y, thing[i].z, thing[i].ry, thing[i].sx, thing[i].sy, thing[i].sz);
    if (thing[i].rx) { Mtx r, q; const float c = cosf(thing[i].rx), s = sinf(thing[i].rx), k = thing[i].sx; mat(m, thing[i].x, thing[i].y, thing[i].z, thing[i].ry, k, k, k); const Mtx t = {{1, 0, 0, 0}, {0, c, -s, 0}, {0, s, c, 0}}; memcpy(q, t, sizeof q); guMtxConcat(m, q, r); memcpy(m, r, sizeof m); }
    use(m); model(thing[i].list);
  }
}
static void moving_things(void) {
  Mtx m;
  for (int i = 0; i < CG.units; i++) unit(&CG.unit[i]);
  clothes(0, 0);
  for (int i = 0; i < CG.tanks; i++) tank(&CG.tank[i]);
  for (int i = 0; i < CG.bombs; i++) { mat(m, CG.bomb[i].x, CG.bomb[i].y, CG.bomb[i].z, 0, 1, 1, 1); use(m); model(CUL_BOMB); }
  for (int i = 0; i < CG.shots; i++) { along(m, &CG.shot[i]); use(m); model(CG.shot[i].rocket ? CUL_ROCKET : CUL_ARROW); }
  for (int i = 0; i < CG.cubes; i++) if (cu_cubes[CG.cube[i].kind].king) { cube_mat(&CG.cube[i], m); use(m); model(CUL_CROWN); }
  { const float r = sinf(fmodf(gFrame / 24.0f, 6.2831853f)) * .25f; mat(m, 34.9f, 9.3f, cu_path[CU_PATH - 1][1], r, 1.8f, 1.1f, .06f); use(m); model(CUL_FLAG); }
}
static void cubes(bool shadows) {                 // and the bits they break into
  Mtx m;
  for (int i = 0; i < CG.cubes; i++) { const CuCube *c = &CG.cube[i]; cube_mat(c, m); use(m); if (!shadows) tint(cu_cubes[c->kind].color); GX_Begin(GX_QUADS, GX_VTXFMT2, 24); box(0, c->s / 2, 0, c->s, c->s, c->s); GX_End(); }
}
static void chips(bool shadows) {
  Mtx m;
  mat(m, 0, 0, 0, 0, 1, 1, 1); use(m);
  for (int i = 0; i < nchip;) {
    int j = i; while (j < nchip && j < i + 60 && chip[j].c == chip[i].c) j++;
    if (!shadows) tint(chip[i].c);
    GX_Begin(GX_QUADS, GX_VTXFMT2, (j - i) * 24); for (; i < j; i++) box(chip[i].x, chip[i].y, chip[i].z, chip[i].s, chip[i].s, chip[i].s); GX_End();
  }
}
static void corner(float x, float y, float z, Col c) { GX_Position3f32(x, y, z); GX_Color1u32(c); }
static void face(const CuCube *c) {               // eyes and eyebrows, which aren't lit
  Mtx m; const float s = c->s, z = s / 2 + .03f;
  const bool brows = cu_cubes[c->kind].brows;
  cube_mat(c, m); use(m);
  GX_Begin(GX_QUADS, GX_VTXFMT2, brows ? 24 : 16);
  for (int p = 0; p < 2; p++) for (int k = -1; k <= 1; k += 2) { const float x = k * s * .22f, y = s * (p ? .6f : .62f), r = s * (p ? .05f : .11f), q = z + p * .02f; const Col w = p ? 0x111111ff : 0xffffffff; corner(x - r, y + r, q, w); corner(x + r, y + r, q, w); corner(x + r, y - r, q, w); corner(x - r, y - r, q, w); }
  if (brows) for (int k = -1; k <= 1; k += 2) { const float x = k * s * .2f, y = s * .82f, co = .9393727f, si = -k * .3428978f, a = s * .15f, b = s * .03f; static const s8 C[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}}; for (int i = 0; i < 4; i++) { const float u = C[i][0] * a, v = C[i][1] * b; corner(x + u * co - v * si, y + u * si + v * co, z + .02f, 0x111111ff); } }
  GX_End();
}
static void card(float x, float y, float z, float w, float h, Col c) {      // facing the camera, with the glow on it
  const float uy = cosf(TILT) * h, uz = -sinf(TILT) * h;
  GX_Position3f32(x - w, y + uy, z + uz); GX_Color1u32(c); GX_TexCoord2f32(0, 0); GX_Position3f32(x + w, y + uy, z + uz); GX_Color1u32(c); GX_TexCoord2f32(1, 0);
  GX_Position3f32(x + w, y - uy, z - uz); GX_Color1u32(c); GX_TexCoord2f32(1, 1); GX_Position3f32(x - w, y - uy, z - uz); GX_Color1u32(c); GX_TexCoord2f32(0, 1);
}
static void ring(float x, float y, float z, float r0, float r1, int n, Col c) {
  GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT2, n * 2 + 2);
  for (int i = 0; i <= n; i++) { const float a = i * 6.2831853f / n, co = cosf(a), si = sinf(a); corner(x + co * r0, y, z + si * r0, c); corner(x + co * r1, y, z + si * r1, c); }
  GX_End();
}
static void range(double x, double z, double r, Col c) { if (r <= 0) return; const float R = r > 60 ? 60 : r; ring(x, .11f, z, 0, R, 64, alpha(c, .12f)); ring(x, .12f, z, R * .96f, R, 64, alpha(c, .85f)); }

static void shadows(void) {
  Mtx44 p;
  flatten = true;
  GX_SetViewport(0, 0, SW, SH, 0, 1); GX_SetScissor(0, 0, SW, SH);
  guOrtho(p, SZ, -SZ, -SX, SX, 0, 2); GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);
  GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE); GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR); GX_SetCullMode(GX_CULL_NONE);
  // the grey squares first: nothing, or what never moves
  static const Mtx one = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, -1}};
  GX_LoadPosMtxImm((MtxP)one, GX_PNMTX0);
  loose(false, true); paint(PLAIN_TEX, false);
  GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, still_ok ? GX_CC_TEXC : GX_CC_ONE, GX_CC_ZERO);
  GX_LoadTexObj(still_ok ? &o_still : &o_shade, GX_TEXMAP0);
  const Col c = still_ok ? 0xffffffff : 0x000000ff;
  GX_Begin(GX_QUADS, GX_VTXFMT2, 4);
  GX_Position3f32(-SX, SZ, 0); GX_Color1u32(c); GX_TexCoord2f32(0, 0); GX_Position3f32(SX, SZ, 0); GX_Color1u32(c); GX_TexCoord2f32(1, 0);
  GX_Position3f32(SX, -SZ, 0); GX_Color1u32(c); GX_TexCoord2f32(1, 1); GX_Position3f32(-SX, -SZ, 0); GX_Color1u32(c); GX_TexCoord2f32(0, 1);
  GX_End();
  GX_SetNumChans(1); GX_SetNumTexGens(0); GX_SetNumTevStages(1);
  GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE); GX_SetChanMatColor(GX_COLOR0A0, (GXColor){255, 255, 255, 255});
  GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0); GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
  GX_SetScissor(4, 4, SW - 8, SH - 8);            // nothing on its edge, which goes on forever
  lists();
  if (!still_ok) { still_things(true); gfx_grab(still, SW, SH, SKY); still_ok = true; flatten = false; shadows(); return; }
  moving_things();
  loose(true, true); cubes(true); chips(true);
  gfx_grab(shade, SW, SH, SKY);
  flatten = false;
}
void c3_draw(const C3Hand *hand, int hands, double rx, double rz, double rr, Col rc) {
  if (!models || !pal || !shade || !land) return;
  if (dark) shadows();
  gfx_flat();
  rect(vx, vy, vw, vh, SKY);
  gfx_solid(vx, vy, vw, vh);
  Mtx44 p; Mtx m, id;
  guPerspective(p, 36, vw / vh, NEAR, FAR); GX_LoadProjectionMtx(p, GX_PERSPECTIVE);
  GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE); GX_SetZCompLoc(GX_TRUE); GX_SetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
  eye(dist);
  if (quake > 0) { ex += frnd(-quake, quake); ez += frnd(-quake, quake); }
  const float c = cosf(TILT), s = sinf(TILT);
  const Mtx v = {{1, 0, 0, -ex}, {0, c, -s, -(ey * c - ez * s)}, {0, s, c, -(ey * s + ez * c)}};
  memcpy(view, v, sizeof view);
  GX_SetFog(GX_FOG_PERSP_LIN, 120, 260, NEAR, FAR, gx(SKY));
  // the sky's light from above and the grass's from below, and the sun
  GXLightObj up, sun;
  const float k = 1e5f, sl = 1 / 71.589105f;
  GX_InitLightPos(&up, view[0][1] * k, view[1][1] * k, view[2][1] * k); GX_InitLightColor(&up, (GXColor){(0xdf - 0x4a) * .375f, (0xef - 0x5a) * .375f, (0xff - 0x32) * .375f, 255}); GX_LoadLightObj(&up, GX_LIGHT0);
  const float L[3] = {-30 * sl * k, 60 * sl * k, 25 * sl * k};
  GX_InitLightPos(&sun, view[0][0] * L[0] + view[0][1] * L[1] + view[0][2] * L[2], view[1][0] * L[0] + view[1][1] * L[1] + view[1][2] * L[2], view[2][0] * L[0] + view[2][1] * L[1] + view[2][2] * L[2]);
  GX_InitLightColor(&sun, (GXColor){242, 229, 205, 255}); GX_LoadLightObj(&sun, GX_LIGHT1);
  GX_SetChanAmbColor(GX_COLOR0A0, (GXColor){(0xdf + 0x4a) * .375f, (0xef + 0x5a) * .375f, (0xff + 0x32) * .375f, 255}); GX_SetChanAmbColor(GX_COLOR1A1, (GXColor){0, 0, 0, 255});
  tint(0xffffffff);
  // the ground, with everyone's shadow on it
  mat(id, 0, 0, 0, 0, 1, 1, 1); use(id);
  Mtx t = {{.5f / SX, .25f / SX, 0, .5f}, {0, -.4166667f * .5f / SZ, .5f / SZ, .5f}, {0, 0, 0, 1}};
  GX_LoadTexMtxImm(t, GX_TEXMTX0, GX_MTX2x4); GX_LoadTexObj(&o_shade, GX_TEXMAP0);
  paint(LIT_SHADE, false);
  GX_SetCullMode(GX_CULL_NONE);
  // the grass is flat, so all of it is lit alike
  GX_SetNumChans(2);
  GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT); GX_SetVtxDesc(GX_VA_CLR1, GX_DIRECT);
  GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_POS, GX_POS_XYZ, GX_F32, 0); GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0); GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
  GX_SetChanAmbColor(GX_COLOR0A0, (GXColor){0xdf * .75f, 0xef * .75f, 0xff * .75f, 255}); GX_SetChanAmbColor(GX_COLOR1A1, (GXColor){242 * .838116f, 229 * .838116f, 205 * .838116f, 255});
  GX_SetChanCtrl(GX_COLOR0A0, GX_ENABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE); GX_SetChanCtrl(GX_COLOR1A1, GX_ENABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
  GX_CallDispList(land, land_n);
  GX_SetChanAmbColor(GX_COLOR0A0, (GXColor){(0xdf + 0x4a) * .375f, (0xef + 0x5a) * .375f, (0xff + 0x32) * .375f, 255}); GX_SetChanAmbColor(GX_COLOR1A1, (GXColor){0, 0, 0, 255});
  paint(LIT_SHADE, false);
  lists(); GX_SetCullMode(GX_CULL_FRONT);
  model(CUL_ROAD);
  t[0][3] += 33.5f * .5f / SX; t[1][3] += cu_path[CU_PATH - 1][1] * .5f / SZ; GX_LoadTexMtxImm(t, GX_TEXMTX0, GX_MTX2x4);
  mat(m, 33.5f, 0, cu_path[CU_PATH - 1][1], 0, 1, 1, 1); use(m); model(CUL_FLOOR);
  // everything that stands on it
  paint(LIT, false);
  still_things(false); moving_things();
  GX_LoadTexObj(&t_edge.obj, GX_TEXMAP0); loose(true, true); paint(LIT_TEX, true); cubes(false);
  paint(LIT, true); chips(false);
  loose(false, false); paint(PLAIN, false);
  GX_SetCullMode(GX_CULL_NONE);
  for (int i = 0; i < CG.cubes; i++) face(&CG.cube[i]);
  // stars over whoever's been upgraded
  for (int i = 0; i < CG.units; i++) {
    const CuUnit *u = &CG.unit[i]; if (!u->lvl) continue;
    const bool big = u->kind == CU_DEPOT || u->kind == CU_FARM; const float z = big ? .55f : .32f * 1.6f, gap = big ? .85f : .48f * 1.6f, a = .6f, b = .8f, ry = big ? u->aim : 0;
    for (int q = 0; q < u->lvl; q++) {
      const float o = (q - (u->lvl - 1) / 2.0f) * gap; Mtx g; const Mtx r = {{cosf(b) * z, 0, sinf(b) * z, o}, {sinf(a) * sinf(b) * z, cosf(a) * z, -sinf(a) * cosf(b) * z, 0}, {-cosf(a) * sinf(b) * z, sinf(a) * z, cosf(a) * cosf(b) * z, 0}};
      mat(g, u->x, big ? 3.5f : 2.55f * 1.6f, u->z, ry, 1, 1, 1); guMtxConcat(g, (MtxP)r, m); use(m);
      const Col cc = u->path == 'A' ? 0xfbbf24ff : 0x38bdf8ff;
      static const s8 Q[6][4][3] = {{{-1, 1, 1}, {1, 1, 1}, {1, -1, 1}, {-1, -1, 1}}, {{-1, 1, -1}, {1, 1, -1}, {1, -1, -1}, {-1, -1, -1}}, {{1, 1, 1}, {1, 1, -1}, {1, -1, -1}, {1, -1, 1}}, {{-1, 1, 1}, {-1, 1, -1}, {-1, -1, -1}, {-1, -1, 1}}, {{-1, 1, 1}, {1, 1, 1}, {1, 1, -1}, {-1, 1, -1}}, {{-1, -1, 1}, {1, -1, 1}, {1, -1, -1}, {-1, -1, -1}}};
      GX_Begin(GX_QUADS, GX_VTXFMT2, 24); for (int f = 0; f < 6; f++) for (int h = 0; h < 4; h++) corner(Q[f][h][0] * .5f, Q[f][h][1] * .5f, Q[f][h][2] * .5f, cc); GX_End();
    }
  }
  // see-through things
  GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
  loose(true, true); paint(LIT, true); tint(0xbfeaff73);
  for (int i = 0; i < CG.cubes; i++) if (CG.cube[i].slow > 0) { const CuCube *q = &CG.cube[i]; cube_mat(q, m); use(m); const float w = q->s * 1.12f; GX_SetCullMode(GX_CULL_FRONT); GX_Begin(GX_QUADS, GX_VTXFMT2, 24); box(0, q->s / 2, 0, w, w, w); GX_End(); }
  if (hands) {
    lists(); paint(LIT, false); tint(0xffffff99); GX_SetCullMode(GX_CULL_FRONT);
    for (int i = 0; i < hands; i++) if (hand[i].show && !hand[i].ring) { CuUnit u = {.kind = hand[i].kind, .body = cu_kinds[hand[i].kind].body, .skin = hand[i].skin, .x = hand[i].x, .z = hand[i].z}; unit(&u); }
  }
  GX_SetCullMode(GX_CULL_NONE); GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
  use(id); loose(false, false); paint(PLAIN, false);
  range(rx, rz, rr, rc);
  for (int i = 0; i < hands; i++) if (hand[i].show) range(hand[i].x, hand[i].z, cu_kinds[hand[i].kind].T.range, hand[i].ok ? 0xffffffff : 0xef4444ff);
  for (int i = 0; i < nfrost; i++) { const float q = frost[i].t / .45f, z = .3f + q * frost[i].r; ring(frost[i].x, .25f, frost[i].z, z * .85f, z, 48, alpha(0x9be7ffff, .8f * (1 - q))); }
  GX_SetLineWidth(9, GX_TO_ZERO);
  for (int i = 0; i < ntrace; i++) if (trace[i].t > 0) { const Line *l = &trace[i]; const Col q = alpha(l->c, l->t / l->max); GX_Begin(GX_LINES, GX_VTXFMT2, 2); corner(l->a[0], l->a[1], l->a[2], q); corner(l->b[0], l->b[1], l->b[2], q); GX_End(); }
  if (nglow) {
    loose(false, true); paint(PLAIN_TEX, false); GX_LoadTexObj(&t_glow.obj, GX_TEXMAP0); GX_SetFog(GX_FOG_NONE, 0, 1, .1f, 1, gx(SKY));
    for (int add = 0; add < 2; add++) {
      int n = 0; for (int i = 0; i < nglow; i++) n += glow[i].add == add;
      if (!n) continue;
      GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, add ? GX_BL_ONE : GX_BL_INVSRCALPHA, GX_LO_CLEAR);
      GX_Begin(GX_QUADS, GX_VTXFMT2, n * 4);
      for (int i = 0; i < nglow; i++) { const Glow *g = &glow[i]; if (g->add != add) continue; const float q = 1 - g->life / g->max, z = (g->base + g->grow * q) / 2; card(g->x, g->y, g->z, z, z, alpha(g->c, g->op * (1 - q))); }
      GX_End();
    }
  }
  // how much is left of who's been hit
  GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR); GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE); GX_SetFog(GX_FOG_NONE, 0, 1, .1f, 1, gx(SKY));
  loose(false, true); paint(PLAIN, false);
  for (int i = 0; i < CG.cubes; i++) {
    const CuCube *q = &CG.cube[i]; if (q->hp >= q->max || q->hp <= 0) continue;
    const float w = (q->s > 1 ? q->s : 1) / 2, k2 = q->hp / q->max, y = q->s * 1.6f + .4f;
    GX_Begin(GX_QUADS, GX_VTXFMT2, 8); card(q->x, y, q->z, w, w * .14f, 0x111111b3); card(q->x - w * (1 - k2), y, q->z, w * k2, w * .14f, 0x4ade80ff); GX_End();
  }
  gfx_flat();
}
