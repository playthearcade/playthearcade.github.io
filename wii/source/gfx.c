#include "gfx.h"
#include "assets.h"
#include <zlib.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIFO (256 * 1024)

float gW = 640;
u32 gFrame;
static GXRModeObj *rmode;
static void *fb[2];
static int cur;
static Mtx44 proj;

static struct { float ox, oy, s, a; } stack[8] = {{0, 0, 1, 1}};
static int sp;

// ---------- circles, for every rounded corner ----------
#define NDISC 4
static const int disc_r[NDISC] = {8, 16, 32, 64};
static Tex disc[NDISC];

static void make_discs(void) {
  for (int i = 0; i < NDISC; i++) {
    int n = disc_r[i] * 2;
    u8 *d = memalign(32, n * n);
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++) {
        float dx = x + 0.5f - disc_r[i], dy = y + 0.5f - disc_r[i];
        float v = disc_r[i] + 0.5f - sqrtf(dx * dx + dy * dy);      // meets the straight edges exactly
        v = v < 0 ? 0 : v > 1 ? 1 : v;
        d[(y / 4) * (n / 8) * 32 + (x / 8) * 32 + (y & 3) * 8 + (x & 7)] = (u8)(v * 255);   // 8x4 tiles
      }
    DCFlushRange(d, n * n);
    tex_load(&disc[i], d, n, n, T_I8);
  }
}

// ---------- fonts ----------
static struct { Tex t; const Glyph *g; int n; float px, asc, line; s16 idx[256]; } fonts[5];

static void font_load(Font f, const void *d, int w, int h, const Glyph *g, int n, float px, float asc, float line) {
  tex_load(&fonts[f].t, d, w, h, T_I8);
  fonts[f].g = g; fonts[f].n = n; fonts[f].px = px; fonts[f].asc = asc; fonts[f].line = line;
  for (int i = 0; i < 256; i++) fonts[f].idx[i] = -1;
  for (int i = 0; i < n; i++) if (g[i].ch < 256) fonts[f].idx[g[i].ch] = i;
}

void font_pack(Font f, const Tex *t, const void *b) {
  const float *h = b;
  if (!b) { fonts[f] = fonts[f == FX ? FL : FM]; return; }
  font_load(f, NULL, 4, 4, (const Glyph *)(h + 4), (int)h[3], h[0], h[1], h[2]);
  fonts[f].t = *t;
}

static int utf8(const char **p) {
  const u8 *s = (const u8 *)*p;
  int c = *s, n = 1;
  if (c >= 0xf0) { c &= 7; n = 4; } else if (c >= 0xe0) { c &= 15; n = 3; } else if (c >= 0xc0) { c &= 31; n = 2; }
  for (int i = 1; i < n; i++) { if ((s[i] & 0xc0) != 0x80) { n = i; break; } c = c << 6 | (s[i] & 63); }
  *p += n;
  return c;
}

static const Glyph *glyph(Font f, int c) {
  if (c < 256) { int i = fonts[f].idx[c]; return &fonts[f].g[i >= 0 ? i : fonts[f].idx['?']]; }
  for (int i = fonts[f].n - 1; i >= 0 && fonts[f].g[i].ch >= 256; i--) if (fonts[f].g[i].ch == c) return &fonts[f].g[i];
  for (unsigned i = 0; i < sizeof font_fold / sizeof *font_fold; i++) if (font_fold[i].ch == c) return &fonts[f].g[fonts[f].idx[font_fold[i].as]];
  return &fonts[f].g[fonts[f].idx['?']];
}

// ---------- set-up ----------
static void flat(void) {                         // the chip set up for drawing in 2D
  GX_SetCullMode(GX_CULL_NONE);
  GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
  GX_SetDispCopyGamma(GX_GM_1_0);
  GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
  GX_SetAlphaUpdate(GX_FALSE);
  GX_SetColorUpdate(GX_TRUE);

  GX_ClearVtxDesc();
  GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
  GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
  GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
  GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
  GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
  GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
  GX_SetNumChans(1);
  GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
  GX_SetNumTexGens(1);
  GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
  GX_SetNumTevStages(1);
  GX_SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
  GX_SetFog(GX_FOG_NONE, 0, 1, .1f, 1, (GXColor){0, 0, 0, 0});
}
void gfx_init(void) {
  VIDEO_Init();
  rmode = VIDEO_GetPreferredMode(NULL);
  if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) { gW = 854; }
  // fill the width of the TV: the usual 640 is a little narrow
  rmode->viWidth = 704;
  rmode->viXOrigin = (VI_MAX_WIDTH_NTSC - 704) / 2;
  for (int i = 0; i < 2; i++) fb[i] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
  VIDEO_Configure(rmode);
  for (int i = 0; i < 2; i++) VIDEO_ClearFrameBuffer(rmode, fb[i], COLOR_WHITE);
  VIDEO_SetNextFramebuffer(fb[0]);
  VIDEO_SetBlack(false);
  VIDEO_Flush();
  VIDEO_WaitVSync();
  if (rmode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();

  void *fifo = memalign(32, FIFO);
  memset(fifo, 0, FIFO);
  GX_Init(fifo, FIFO);
  GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
  f32 ys = GX_GetYScaleFactor(rmode->efbHeight, rmode->xfbHeight);
  u32 xh = GX_SetDispCopyYScale(ys);
  GX_SetScissor(0, 0, rmode->fbWidth, rmode->efbHeight);
  GX_SetDispCopySrc(0, 0, rmode->fbWidth, rmode->efbHeight);
  GX_SetDispCopyDst(rmode->fbWidth, xh);
  GX_SetCopyFilter(rmode->aa, rmode->sample_pattern, GX_TRUE, rmode->vfilter);
  GX_SetFieldMode(rmode->field_rendering, rmode->viHeight == 2 * rmode->xfbHeight ? GX_ENABLE : GX_DISABLE);
  GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
  flat();
  GX_InvVtxCache();
  GX_InvalidateTexAll();
  guOrtho(proj, 0, GH, 0, gW, 0, 1);

  make_discs();
#define FONT(F, n) font_load(F, unz(n##_bin), n##_w, n##_h, n##_glyphs, n##_count, n##_px, n##_asc, n##_line)
  FONT(FS, font_s); FONT(FM, font_m); FONT(FL, font_l);
}

// how a pixel gets its colour: plain, stencilled by a texture, or the texture itself
enum { M_NONE, M_PLAIN, M_MASK, M_TEX, M_DUO };
static int mode;
static Tex *bound;

static void use(int m, Tex *t) {
  if (mode != m) {
    mode = m;
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, m == M_PLAIN ? GX_TEXMAP_NULL : GX_TEXMAP0, GX_COLOR0A0);
    if (m == M_PLAIN) GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    else if (m == M_TEX) GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    else {
      if (m == M_DUO) GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_RASC, GX_CC_C0, GX_CC_TEXC, GX_CC_ZERO);
      else GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
      GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
      GX_SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
      GX_SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
  }
  if (t && bound != t) { bound = t; if (t->pix) GX_LoadTlut(&t->lut, GX_TLUT0); GX_LoadTexObj(&t->obj, GX_TEXMAP0); }
}

static float depth;
void gfx_once(bool on) {                         // each time a little nearer: the first thing drawn on a spot keeps the rest off it
  Mtx m;
  guMtxIdentity(m);
  if (on) m[2][3] = -1 + (depth += 1 / 2048.0f);
  GX_LoadPosMtxImm(m, GX_PNMTX0);
  GX_SetZCompLoc(on ? GX_FALSE : GX_TRUE);
  GX_SetAlphaCompare(on ? GX_GREATER : GX_ALWAYS, on ? 4 : 0, GX_AOP_AND, GX_ALWAYS, 0);
  if (on) GX_SetZMode(GX_TRUE, GX_LESS, GX_TRUE); else GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
}
void gfx_begin(Col c) {
  GX_SetCopyClear((GXColor){c >> 24, c >> 16, c >> 8, 255}, GX_MAX_Z24);
  GX_InvVtxCache();
  GX_InvalidateTexAll();
  GX_LoadProjectionMtx(proj, GX_ORTHOGRAPHIC);
  Mtx m;
  guMtxIdentity(m);
  GX_LoadPosMtxImm(m, GX_PNMTX0);
  GX_SetCurrentMtx(GX_PNMTX0);
  mode = M_NONE; bound = NULL; sp = 0; depth = 0;
  rect(0, 0, gW, GH, c);      // the copy clears for the NEXT frame, so paint this one
}

// 3D: a game sets the chip up for itself between these two
void gfx_solid(float x, float y, float w, float h) {
  const float kx = rmode->fbWidth / gW, ky = rmode->efbHeight / GH;
  GX_SetViewport(x * kx, y * ky, w * kx, h * ky, 0, 1);
  GX_SetScissor(x * kx, y * ky, w * kx, h * ky);
}
void gfx_flat(void) {
  flat();
  GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
  GX_SetScissor(0, 0, rmode->fbWidth, rmode->efbHeight);
  GX_LoadProjectionMtx(proj, GX_ORTHOGRAPHIC);
  Mtx m;
  guMtxIdentity(m);
  GX_LoadPosMtxImm(m, GX_PNMTX0);
  GX_SetCurrentMtx(GX_PNMTX0);
  mode = M_NONE; bound = NULL;
  m[2][3] = -1;                                   // everything far away again
  GX_LoadPosMtxImm(m, GX_PNMTX0); GX_SetColorUpdate(GX_FALSE); GX_SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
  rect(0, 0, gW, GH, 0xffffffff);
  m[2][3] = 0;
  GX_LoadPosMtxImm(m, GX_PNMTX0); GX_SetColorUpdate(GX_TRUE); GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
}
void gfx_grab(void *to, int w, int h, Col left) {  // the top left corner's reds become an I8 picture; what's left there is this colour
  GX_SetCopyFilter(GX_FALSE, rmode->sample_pattern, GX_FALSE, rmode->vfilter);
  GX_SetCopyClear((GXColor){left >> 24, left >> 16, left >> 8, 255}, GX_MAX_Z24);
  GX_SetTexCopySrc(0, 0, w, h);
  GX_SetTexCopyDst(w, h, GX_CTF_R8, GX_FALSE);
  GX_SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
  GX_CopyTex(to, GX_TRUE);
  GX_PixModeSync();
  GX_InvalidateTexAll();
  GX_SetCopyFilter(rmode->aa, rmode->sample_pattern, GX_TRUE, rmode->vfilter);
}

void gfx_end(void) {
  GX_DrawDone();
  GX_SetColorUpdate(GX_TRUE);
  GX_SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);      // so the copy clears the depths too
  GX_CopyDisp(fb[cur ^ 1], GX_TRUE);
  GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
  GX_Flush();
  cur ^= 1;
  VIDEO_SetNextFramebuffer(fb[cur]);
  VIDEO_Flush();
  VIDEO_WaitVSync();
  gFrame++;
}

// A picture that's packed in the program, unpacked the first time it's needed
const void *unz(const void *z) {
  static struct { const void *z; void *d; } got[96]; static int n;
  for (int i = 0; i < n; i++) if (got[i].z == z) return got[i].d;
  uLongf len = *(const u32 *)z; void *d = memalign(32, (len + 31) & ~31);
  if (!d || uncompress(d, &len, (const u8 *)z + 8, ((const u32 *)z)[1]) != Z_OK) { SYS_Report("a picture didn't unpack\n"); return d; }
  DCFlushRange(d, len); if (n < 96) { got[n].z = z; got[n++].d = d; }
  return d;
}
void tex_load(Tex *t, const void *data, int w, int h, TexFmt f) {
  static const u8 fmt[] = {GX_TF_I8, GX_TF_RGB565, GX_TF_RGBA8, 0, 0, GX_TF_IA8};
  t->w = w; t->h = h; t->pix = NULL;
  GX_InitTexObj(&t->obj, (void *)data, w, h, fmt[f], GX_CLAMP, GX_CLAMP, GX_FALSE);
  GX_InitTexObjFilterMode(&t->obj, GX_LINEAR, GX_LINEAR);
}

Col alpha(Col c, float a) {
  float v = (c & 255) * a;
  return (c & ~255u) | (u32)(v < 0 ? 0 : v > 255 ? 255 : v);
}
Col lerpc(Col a, Col b, float t) {
  Col o = 0;
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  for (int s = 0; s < 32; s += 8) { float x = a >> s & 255, y = b >> s & 255; o |= (u32)(x + (y - x) * t) << s; }
  return o;
}

void gfx_push(float ox, float oy, float s, float a) {
  if (sp >= 7) return;
  stack[sp + 1].ox = stack[sp].ox + ox * stack[sp].s;
  stack[sp + 1].oy = stack[sp].oy + oy * stack[sp].s;
  stack[sp + 1].s = stack[sp].s * s;
  stack[sp + 1].a = stack[sp].a * a;
  sp++;
}
void gfx_pop(void) { if (sp) sp--; }

float gClip0, gClip1 = GH;
void gfx_clip(float y0, float y1) {
  float k = rmode->efbHeight / GH;
  if (y0 < 0) y0 = 0;
  gClip0 = y0; gClip1 = y1;
  GX_SetScissor(0, y0 * k, rmode->fbWidth, (y1 - y0) * k);
}

void gfx_clip_x(float x0, float x1) {
  const float k = rmode->fbWidth / gW;
  if (x0 < 0) x0 = 0;
  gClip0 = 0; gClip1 = GH;
  GX_SetScissor(x0 * k, 0, (x1 - x0) * k, rmode->efbHeight);
}

// ---------- shapes ----------
static inline void v(float x, float y, Col c, float s, float t) {
  GX_Position2f32(stack[sp].ox + x * stack[sp].s, stack[sp].oy + y * stack[sp].s);
  GX_Color1u32(stack[sp].a < 1 ? alpha(c, stack[sp].a) : c);
  GX_TexCoord2f32(s, t);
}
static void quad(float x, float y, float w, float h, Col t, Col b, float s0, float t0, float s1, float t1) {
  GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
  v(x, y, t, s0, t0); v(x + w, y, t, s1, t0); v(x + w, y + h, b, s1, t1); v(x, y + h, b, s0, t1);
  GX_End();
}

void rect(float x, float y, float w, float h, Col c) { use(M_PLAIN, NULL); quad(x, y, w, h, c, c, 0, 0, 0, 0); }
void vgrad(float x, float y, float w, float h, Col t, Col b) { use(M_PLAIN, NULL); quad(x, y, w, h, t, b, 0, 0, 0, 0); }

void grad4(float x, float y, float w, float h, Col tl, Col tr, Col br, Col bl) {
  use(M_PLAIN, NULL);
  GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
  v(x, y, tl, 0, 0); v(x + w, y, tr, 0, 0); v(x + w, y + h, br, 0, 0); v(x, y + h, bl, 0, 0);
  GX_End();
}
void gfx_snap(int n, void (*draw)(void), u8 *rgb) {
  Mtx44 flat;
  int size = n * n * 4;
  u8 *b = memalign(32, size);
  if (!b) return;
  DCInvalidateRange(b, size);
  guOrtho(flat, 0, rmode->efbHeight, 0, rmode->fbWidth, 0, 1);
  GX_LoadProjectionMtx(flat, GX_ORTHOGRAPHIC);
  draw();
  GX_SetCopyFilter(GX_FALSE, rmode->sample_pattern, GX_FALSE, rmode->vfilter);
  GX_SetTexCopySrc(0, 0, n, n);
  GX_SetTexCopyDst(n, n, GX_TF_RGBA8, GX_FALSE);
  GX_CopyTex(b, GX_FALSE);
  GX_PixModeSync();
  GX_DrawDone();
  GX_SetCopyFilter(rmode->aa, rmode->sample_pattern, GX_TRUE, rmode->vfilter);
  GX_LoadProjectionMtx(proj, GX_ORTHOGRAPHIC);
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    u8 *t = b + ((y / 4) * (n / 4) + x / 4) * 64 + ((y & 3) * 4 + (x & 3)) * 2, *o = rgb + (y * n + x) * 3;
    o[0] = t[1]; o[1] = t[32]; o[2] = t[33];
  }
  free(b);
}

static Tex *disc_for(float r) {
  r *= stack[sp].s;
  for (int i = 0; i < NDISC; i++) if (r <= disc_r[i] * 1.3f) return &disc[i];
  return &disc[NDISC - 1];
}
void circle(float cx, float cy, float r, Col c) { use(M_MASK, disc_for(r)); quad(cx - r, cy - r, r * 2, r * 2, c, c, 0, 0, 1, 1); }

void rrect(float x, float y, float w, float h, float r, Col t, Col b) {
  if (r > w / 2) r = w / 2;
  if (r > h / 2) r = h / 2;
  Col a = lerpc(t, b, r / h), d = lerpc(t, b, 1 - r / h);
  use(M_MASK, disc_for(r));
  quad(x, y, r, r, t, a, 0, 0, .5f, .5f);
  quad(x + w - r, y, r, r, t, a, .5f, 0, 1, .5f);
  quad(x, y + h - r, r, r, d, b, 0, .5f, .5f, 1);
  quad(x + w - r, y + h - r, r, r, d, b, .5f, .5f, 1, 1);
  use(M_PLAIN, NULL);
  quad(x + r, y, w - 2 * r, r, t, a, 0, 0, 0, 0);
  quad(x, y + r, w, h - 2 * r, a, d, 0, 0, 0, 0);
  quad(x + r, y + h - r, w - 2 * r, r, d, b, 0, 0, 0, 0);
}

void stroke(const float (*p)[2], int n, float w, Col c, const Col *each) {
  static u16 at[4200];                           // the corners: what's between them is straight
  int k = 0;
  if (n > 4200) n = 4200;
  for (int i = 0; i < n; i++) {
    if (k > 1 && !each) {
      const float *a = p[at[k - 2]], *b = p[at[k - 1]], ux = b[0] - a[0], uy = b[1] - a[1], vx = p[i][0] - b[0], vy = p[i][1] - b[1];
      if (fabsf(ux * vy - uy * vx) < .02f * (fabsf(ux) + fabsf(uy)) && ux * vx + uy * vy >= 0) k--;
    }
    at[k++] = i;
  }
  if (!n) return;
  w /= 2;
  if (k > 1) {
    use(M_PLAIN, NULL);
    GX_Begin(GX_QUADS, GX_VTXFMT0, (k - 1) * 4);
    for (int i = 0; i + 1 < k; i++) {
      const float *a = p[at[i]], *b = p[at[i + 1]];
      float dx = b[0] - a[0], dy = b[1] - a[1], l = sqrtf(dx * dx + dy * dy);
      if (l < 1e-4f) dx = dy = 0; else { dx *= w / l; dy *= w / l; }
      Col q = each ? each[i] : c;
      v(a[0] - dy, a[1] + dx, q, 0, 0); v(a[0] + dy, a[1] - dx, q, 0, 0); v(b[0] + dy, b[1] - dx, q, 0, 0); v(b[0] - dy, b[1] + dx, q, 0, 0);
    }
    GX_End();
  }
  use(M_MASK, disc_for(w));
  GX_Begin(GX_QUADS, GX_VTXFMT0, k * 4);
  for (int i = 0; i < k; i++) {
    float x = p[at[i]][0], y = p[at[i]][1];
    Col q = each ? each[i] : c;
    v(x - w, y - w, q, 0, 0); v(x + w, y - w, q, 1, 0); v(x + w, y + w, q, 1, 1); v(x - w, y + w, q, 0, 1);
  }
  GX_End();
}

void slab(float x0, float x1, float t0, float t1, float b, Col ct, Col cb) {
  use(M_PLAIN, NULL);
  GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
  v(x0, t0, ct, 0, 0); v(x1, t1, ct, 0, 0); v(x1, b, cb, 0, 0); v(x0, b, cb, 0, 0);
  GX_End();
}

void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c) {
  use(M_PLAIN, NULL);
  GX_Begin(GX_TRIANGLES, GX_VTXFMT0, 3);
  v(x0, y0, c, 0, 0); v(x1, y1, c, 0, 0); v(x2, y2, c, 0, 0);
  GX_End();
}

void tex_draw(Tex *t, float x, float y, float w, float h, Col c) { use(M_TEX, t); quad(x, y, w, h, c, c, 0, 0, 1, 1); }
void tex_cover(Tex *t, float x, float y, float w, float h, Col c) {
  float have = (float)t->w / t->h, want = w / h, s = have > want ? (1 - want / have) / 2 : 0, v0 = have < want ? (1 - have / want) / 2 : 0;
  use(M_TEX, t);
  quad(x, y, w, h, c, c, s, v0, 1 - s, 1 - v0);
}
void tex_turn(Tex *t, float x, float y, float ox, float oy, float w, float h, float a, bool mask, Col c) {
  float co = cosf(a), si = sinf(a);
  use(mask ? M_MASK : M_TEX, t);
  GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
  for (int i = 0; i < 4; i++) {
    float s = i == 1 || i == 2, q = i > 1, px = s * w - ox, py = q * h - oy;
    v(x + px * co - py * si, y + px * si + py * co, c, s, q);
  }
  GX_End();
}
void tex_part(Tex *t, float p[4][2], float s0, float t0, float s1, float t1, Col c) {
  use(M_TEX, t);
  GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
  for (int i = 0; i < 4; i++) v(p[i][0], p[i][1], c, i == 1 || i == 2 ? s1 : s0, i > 1 ? t1 : t0);
  GX_End();
}
void tex_duo_part(Tex *t, float p[4][2], float s0, float t0, float s1, float t1, Col c, Col light) {
  use(M_DUO, t);
  GX_SetTevColor(GX_TEVREG0, (GXColor){light >> 24, light >> 16, light >> 8, 255});
  GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
  for (int i = 0; i < 4; i++) v(p[i][0], p[i][1], c, i == 1 || i == 2 ? s1 : s0, i > 1 ? t1 : t0);
  GX_End();
}
void tex_duo(Tex *t, float p[4][2], Col c, Col light) { tex_duo_part(t, p, 0, 0, 1, 1, c, light); }
void tex_pieces(Tex *t, const Quad *p, int n) {
  if (n <= 0) return;
  use(t ? M_TEX : M_PLAIN, t);
  GX_Begin(GX_QUADS, GX_VTXFMT0, n * 4);
  for (; n--; p++) { v(p->x, p->y, p->c, p->s0, p->t0); v(p->x + p->w, p->y, p->c, p->s1, p->t0); v(p->x + p->w, p->y + p->h, p->c, p->s1, p->t1); v(p->x, p->y + p->h, p->c, p->s0, p->t1); }
  GX_End();
}
void duo_pieces(Tex *t, const Quad *p, int n, Col light) {
  if (n <= 0) return;
  use(M_DUO, t);
  GX_SetTevColor(GX_TEVREG0, (GXColor){light >> 24, light >> 16, light >> 8, 255});
  GX_Begin(GX_QUADS, GX_VTXFMT0, n * 4);
  for (; n--; p++) { v(p->x, p->y, p->c, p->s0, p->t0); v(p->x + p->w, p->y, p->c, p->s1, p->t0); v(p->x + p->w, p->y + p->h, p->c, p->s1, p->t1); v(p->x, p->y + p->h, p->c, p->s0, p->t1); }
  GX_End();
}
void tex_pal_free(Tex *t) { free(t->pix); t->pix = NULL; bound = NULL; }
void tex_pal(Tex *t, const void *sheet, bool rep) {
  const u8 *b = sheet, *px = b + 544;
  tex_pal_free(t);
  if (!b) return;
  const int w = b[512] << 8 | b[513], h = b[514] << 8 | b[515], W = w * 2, H = h * 2;
  u8 *o = memalign(32, W * H), *d = o;
  if (!o) return;
  for (int by = 0; by < H; by += 4) for (int bx = 0; bx < W; bx += 8) for (int y = 0; y < 4; y++) { const u8 *r = px + (by + y) / 2 * w + bx / 2; for (int x = 0; x < 4; x++) { *d++ = r[x]; *d++ = r[x]; } }
  DCFlushRange(o, W * H);
  t->pix = o; t->w = W; t->h = H;
  GX_InitTlutObj(&t->lut, (void *)b, GX_TL_RGB5A3, 256);
  GX_InitTexObjCI(&t->obj, o, W, H, GX_TF_CI8, rep ? GX_REPEAT : GX_CLAMP, GX_CLAMP, GX_FALSE, GX_TLUT0);
  GX_InitTexObjFilterMode(&t->obj, GX_LINEAR, GX_LINEAR);
  GX_InvalidateTexAll();
}
void tex_ci8(Tex *t, const void *px, const void *pal, int w, int h) {
  t->w = w; t->h = h; t->pix = (void *)px;
  GX_InitTlutObj(&t->lut, (void *)pal, GX_TL_RGB5A3, 256);
  GX_InitTexObjCI(&t->obj, (void *)px, w, h, GX_TF_CI8, GX_CLAMP, GX_CLAMP, GX_FALSE, GX_TLUT0);
  GX_InitTexObjFilterMode(&t->obj, GX_LINEAR, GX_LINEAR);
}
void tex_tile(Tex *t, bool sharp) { GX_InitTexObjWrapMode(&t->obj, GX_REPEAT, GX_REPEAT); if (sharp) GX_InitTexObjFilterMode(&t->obj, GX_NEAR, GX_NEAR); }
void tri3(const float p[3][2], const Col c[3]) {
  use(M_PLAIN, NULL);
  GX_Begin(GX_TRIANGLES, GX_VTXFMT0, 3);
  for (int i = 0; i < 3; i++) v(p[i][0], p[i][1], c[i], 0, 0);
  GX_End();
}
void mask_draw(Tex *t, float x, float y, float w, float h, Col c) { use(M_MASK, t); quad(x, y, w, h, c, c, 0, 0, 1, 1); }

void mask_part(Tex *t, float x, float y, float w, float h, float s0, float t0, float s1, float t1, Col c) { use(M_MASK, t); quad(x, y, w, h, c, c, s0, t0, s1, t1); }

// ---------- text ----------
float text_w(Font f, float px, const char *s) {
  float w = 0;
  while (*s) w += glyph(f, utf8(&s))->adv;
  return w * px / fonts[f].px;
}

void text(Font f, float px, float x, float y, Align a, Col c, const char *s) {
  float k = px / fonts[f].px;
  if (a != AL) x -= text_w(f, px, s) * (a == AC ? .5f : 1);
  y -= fonts[f].line * k * .5f;
  Tex *t = &fonts[f].t;
  use(M_MASK, t);
  while (*s) {
    const Glyph *g = glyph(f, utf8(&s));
    // one spare texel all round keeps the edges soft
    if (g->w) quad(x + (g->xo - 1) * k, y + (g->yo - 1) * k, (g->w + 2) * k, (g->h + 2) * k, c, c,
                   (float)(g->x - 1) / t->w, (float)(g->y - 1) / t->h, (float)(g->x + g->w + 1) / t->w, (float)(g->y + g->h + 1) / t->h);
    x += g->adv * k;
  }
}

void textf(Font f, float px, float x, float y, Align a, Col c, const char *fmt, ...) {
  char b[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  text(f, px, x, y, a, c, b);
}

void text_fit(Font f, float px, float x, float y, float w, Align a, Col c, const char *s) {
  float tw = text_w(f, px, s);
  text(f, tw > w ? px * w / tw : px, x, y, a, c, s);
}

static Align wrap_to = AL;
static int wrap(Font f, float px, float x, float y, float w, float line, int maxl, Col c, const char *s, bool draw) {
  char b[160];
  int n = 0;
  while (*s && n < maxl) {
    while (*s == ' ') s++;
    int fit = 0, i = 0;
    for (;; i++) {
      if (s[i] == ' ' || !s[i] || s[i] == '\n') {
        int l = i < (int)sizeof b - 4 ? i : (int)sizeof b - 4;
        memcpy(b, s, l); b[l] = 0;
        if (fit && text_w(f, px, b) > w) break;
        fit = l;
        if (!s[i] || s[i] == '\n' || l < i) break;
      }
    }
    memcpy(b, s, fit); b[fit] = 0;
    // a word too long for the line is cut, between letters
    while (fit > 1 && text_w(f, px, b) > w) { do fit--; while (fit > 1 && (s[fit] & 0xc0) == 0x80); b[fit] = 0; }
    s += fit;
    if (*s == '\n') s++;
    if (n == maxl - 1 && *s) strcat(b, "…");
    if (draw) text(f, px, x, y + n * line, wrap_to, c, b);
    n++;
  }
  return n;
}
int text_wrap_mid(Font f, float px, float x, float y, float w, float line, int maxl, Col c, const char *s) { wrap_to = AC; int n = wrap(f, px, x, y, w, line, maxl, c, s, true); wrap_to = AL; return n; }
int text_wrap(Font f, float px, float x, float y, float w, float line, int maxl, Col c, const char *s) { return wrap(f, px, x, y, w, line, maxl, c, s, true); }
int text_lines(Font f, float px, float w, const char *s) { return wrap(f, px, 0, 0, w, 0, 999, 0, s, false); }
