#include "pic.h"
#include <malloc.h>
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>
#include "mbedtls/base64.h"

#define ROOM (20 * 1024 * 1024)               // for all of them together
#define PREFIX "data:image/jpeg;base64,"
static volatile int used;

typedef struct { struct jpeg_error_mgr m; jmp_buf out; } Err;
static void fail(j_common_ptr c) { longjmp(((Err *)c->err)->out, 1); }
static void quiet(j_common_ptr c) {}

// the picture as rows of RGB, no bigger than about `big` either way
static u8 *unjpeg(u8 *jpg, size_t len, int big, int *w, int *h);
static u8 *decode(const char *url, int big, int *w, int *h) {
  if (!url || strncmp(url, PREFIX, sizeof PREFIX - 1)) return NULL;
  url += sizeof PREFIX - 1;
  size_t n = strlen(url), len = 0;
  if (n > 90000) return NULL;
  u8 *jpg = malloc(n / 4 * 3 + 4);
  if (!jpg) return NULL;
  if (mbedtls_base64_decode(jpg, n / 4 * 3 + 4, &len, (const u8 *)url, n) || len < 100) { free(jpg); return NULL; }
  return unjpeg(jpg, len, big, w, h);
}
static u8 *unjpeg(u8 *jpg, size_t len, int big, int *w, int *h) {      // jpg is let go of
  u8 *volatile rgb = NULL;
  struct jpeg_decompress_struct c;
  Err e;
  c.err = jpeg_std_error(&e.m);
  e.m.error_exit = fail;
  e.m.output_message = quiet;
  jpeg_create_decompress(&c);
  if (setjmp(e.out)) { jpeg_destroy_decompress(&c); free(rgb); free(jpg); return NULL; }
  jpeg_mem_src(&c, jpg, len);
  jpeg_read_header(&c, TRUE);
  if (c.image_width > 2048 || c.image_height > 2048 || (c.progressive_mode && c.image_width * c.image_height > 1024 * 1024)) fail((j_common_ptr)&c);
  c.out_color_space = JCS_RGB;
  c.dct_method = JDCT_IFAST;
  c.scale_num = 1;
  c.scale_denom = 1;
  while (c.scale_denom < 8 && (c.image_width / c.scale_denom > (u32)big || c.image_height / c.scale_denom > (u32)big)) c.scale_denom *= 2;
  jpeg_start_decompress(&c);
  *w = c.output_width; *h = c.output_height;
  if (*w < 4 || *h < 4 || !(rgb = malloc(*w * *h * 3))) fail((j_common_ptr)&c);
  while (c.output_scanline < c.output_height) { JSAMPROW r = rgb + c.output_scanline * *w * 3; jpeg_read_scanlines(&c, &r, 1); }
  jpeg_finish_decompress(&c);
  jpeg_destroy_decompress(&c);
  free(jpg);
  return rgb;
}
static Pic *make(int w, int h, int bpp, TexFmt f) {
  int n = (w * h * bpp + 31) & ~31;
  if (used + n > ROOM) return NULL;
  Pic *p = calloc(1, sizeof *p);
  if (p && !(p->data = memalign(32, n))) { free(p); p = NULL; }
  if (!p) return NULL;
  used += p->bytes = n;
  tex_load(&p->t, p->data, w, h, f);
  return p;
}
static void to565(u16 *o, const u8 *rgb, int w, int W, int H) {      // dithered, and in the 4 x 4 blocks the Wii's textures are made of
  static const s8 bayer[16] = {-8, 0, -6, 2, 4, -4, 6, -2, -5, 3, -7, 1, 7, -1, 5, -3};
  for (int y = 0; y < H; y += 4) for (int x = 0; x < W; x += 4) for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
    const u8 *s = rgb + ((y + j) * w + x + i) * 3;
    int b = bayer[j * 4 + i], c[3];
    for (int k = 0; k < 3; k++) { c[k] = s[k] + (k == 1 ? b / 4 : b / 2); c[k] = c[k] < 0 ? 0 : c[k] > 255 ? 255 : c[k]; }
    *o++ = (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3;
  }
}
Pic *pic_poster(const char *url) {
  int w, h;
  u8 *rgb = decode(url, 400, &w, &h);
  if (!rgb) return NULL;
  int W = w & ~3, H = h & ~3;
  Pic *p = make(W, H, 2, T_RGB565);
  if (p) { to565(p->data, rgb, w, W, H); DCFlushRange(p->data, p->bytes); }
  free(rgb);
  return p;
}
static void *field_mem;
bool pic_field(Tex *t, const void *jpg, int len) {
  int w, h; u8 *j = malloc(len); if (!j) return false; memcpy(j, jpg, len);
  u8 *rgb = unjpeg(j, len, 1024, &w, &h); if (!rgb) return false;
  const int W = w & ~3, H = h & ~3; GX_DrawDone(); free(field_mem); u16 *o = field_mem = memalign(32, W * H * 2);
  if (o) { to565(o, rgb, w, W, H); DCFlushRange(o, W * H * 2); tex_load(t, o, W, H, T_RGB565); GX_InvalidateTexAll(); }
  free(rgb); return o != NULL;
}
void pic_field_free(Tex *t) { free(field_mem); field_mem = NULL; t->w = 0; }
Pic *pic_avatar(const char *url) {
  enum { N = 64 };
  int w, h;
  u8 *rgb = decode(url, 256, &w, &h);
  if (!rgb) return NULL;
  Pic *p = make(N, N, 4, T_RGBA8);
  if (p) {
    u8 *o = p->data;
    int side = w < h ? w : h, ox = (w - side) / 2, oy = (h - side) / 2;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
      int x0 = ox + x * side / N, x1 = ox + (x + 1) * side / N, y0 = oy + y * side / N, y1 = oy + (y + 1) * side / N, sum[3] = {0}, k = 0;
      if (x1 <= x0) x1 = x0 + 1;
      if (y1 <= y0) y1 = y0 + 1;
      for (int j = y0; j < y1 && j < h; j++) for (int i = x0; i < x1 && i < w; i++, k++) for (int c = 0; c < 3; c++) sum[c] += rgb[(j * w + i) * 3 + c];
      if (!k) k = 1;
      float d = N / 2 - hypotf(x + .5f - N / 2, y + .5f - N / 2);
      u8 *t = o + ((y / 4) * (N / 4) + x / 4) * 64 + ((y & 3) * 4 + (x & 3)) * 2;
      t[0] = d <= 0 ? 0 : d >= 1 ? 255 : (u8)(d * 255);
      t[1] = sum[0] / k; t[32] = sum[1] / k; t[33] = sum[2] / k;
    }
    DCFlushRange(p->data, p->bytes);
  }
  free(rgb);
  return p;
}
void pic_free(Pic *p) { if (!p) return; used -= p->bytes; free(p->data); free(p); }

char *pic_encode(const u8 *rgb, int w, int h) {
  struct jpeg_compress_struct c;
  Err e;
  u8 *volatile jpg = NULL;
  unsigned long n = 0;
  c.err = jpeg_std_error(&e.m);
  e.m.error_exit = fail;
  e.m.output_message = quiet;
  jpeg_create_compress(&c);
  if (setjmp(e.out)) { jpeg_destroy_compress(&c); free(jpg); return NULL; }
  jpeg_mem_dest(&c, (u8 **)&jpg, &n);
  c.image_width = w; c.image_height = h;
  c.input_components = 3;
  c.in_color_space = JCS_RGB;
  jpeg_set_defaults(&c);
  jpeg_set_quality(&c, 80, TRUE);
  jpeg_start_compress(&c, TRUE);
  while (c.next_scanline < c.image_height) { JSAMPROW r = (u8 *)rgb + c.next_scanline * w * 3; jpeg_write_scanlines(&c, &r, 1); }
  jpeg_finish_compress(&c);
  jpeg_destroy_compress(&c);
  char *s = malloc(n * 4 / 3 + 64);
  size_t l;
  if (s) { strcpy(s, PREFIX); if (mbedtls_base64_encode((u8 *)s + sizeof PREFIX - 1, n * 4 / 3 + 40, &l, jpg, n)) { free(s); s = NULL; } }
  free(jpg);
  return s;
}
