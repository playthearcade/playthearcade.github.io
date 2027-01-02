#include "tune.h"
#include "net.h"
#include "save.h"
#include <asndlib.h>
#include <malloc.h>
#include <math.h>
#include <ogc/cache.h>
#include <stdint.h>
#include <stdlib.h>

#define RATE 32000
void tune_note(Loop *l, double at_, const Note *t) {              // into the loop, which wraps round
  const int at = at_ * RATE, len = t->d * RATE, up = t->rise * RATE, n = l->n, sl = t->slide_d * RATE;
  float *o = l->o, g = up ? t->end : t->vol, ph = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0, b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, st = t->f / RATE;
  const float k = powf(t->end / t->vol, 1.0f / (len - up > 1 ? len - up : 1)), fall = sl ? powf(t->slide / t->f, 1.0f / sl) : 1, step = up ? (t->vol - t->end) / up : 0;
  const bool filter = t->kind >= N_CLAP || t->cut > 0;
  if (filter) {
    const float w = 6.2831853f * (t->kind >= N_CLAP ? t->f : t->cut) / RATE, al = sinf(w) / 2 / (t->kind == N_CLAP ? 1 : powf(10, .05f)), c = cosf(w), a0 = 1 + al;
    if (t->kind == N_CLAP) { b0 = al / a0; b2 = -b0; } else if (t->kind == N_HAT) { b0 = b2 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; } else { b0 = b2 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; }
    a1 = -2 * c / a0; a2 = (1 - al) / a0;
  }
  uint32_t r = at * 7919 + 1;
  for (int i = 0; i < len; i++) {
    float v;
    if (t->kind == N_SQUARE) {                                    // its corners rounded off, so it doesn't whistle
      v = ph < .5f ? 1 : -1;
      const float p = ph < .5f ? ph : ph - .5f, s = ph < .5f ? 1 : -1;
      if (p < st) { const float q = p / st; v += s * (q + q - q * q - 1); } else if (p > .5f - st) { const float q = (p - .5f) / st; v -= s * (q * q + q + q + 1); }
    } else if (t->kind == N_TRI) v = 1 - 4 * fabsf(fmodf(ph + .25f, 1) - .5f);
    else if (t->kind <= N_KICK) v = sinf(ph * 6.2831853f);
    else { r = r * 1664525 + 1013904223; v = (int32_t)r / 2147483648.0f; }
    if (filter) { const float x = v; v = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = v; }
    o[(at + i) % n] += v * g;
    if (i < up) g += step; else g *= k;
    if (i < sl) st *= fall;
    ph += st; if (ph >= 1) ph -= 1;
  }
}
static Score want, have, making; static int want_i, have_i, making_i;
static s16 *buf, *old, *volatile made;                            // buf: the loop that's here
static volatile int made_n;
static volatile bool busy, ready;
static int voice = -1, len;
static bool loud = true;
static void make(void *arg) {
  Loop l = {NULL, (int)(making(making_i, NULL) * RATE) & ~15};
  s16 *b = memalign(32, l.n * 2);
  l.o = calloc(l.n, 4);
  if (l.o && b) {
    making(making_i, &l);
    for (int i = 0; i < l.n; i++) { const float v = l.o[i] * 1.5f; b[i] = (v > 1 ? 1 : v < -1 ? -1 : v) * 32767; }
    DCFlushRange(b, l.n * 2);
  } else { free(b); b = NULL; }
  free(l.o);
  made_n = l.n * 2; made = b; ready = true; busy = false;
}
static void stop(void) { if (voice > 0) ASND_StopVoice(voice); voice = -1; }
void tune(Score s, int i) { if (s == want && i == want_i) return; want = s; want_i = i; stop(); }
void tune_loud(bool on) { loud = on; }
void tune_frame(void) {
  const int v = save.music && loud ? 120 : 0;
  if (!busy && ready) {
    if (made) { stop(); free(old); old = buf; buf = made; len = made_n; have = making; have_i = making_i; }
    made = NULL; ready = false;
  }
  if (want && voice < 0) {
    if (have == want && have_i == want_i) { voice = ASND_GetFirstUnusedVoice(); if (voice > 0) ASND_SetInfiniteVoice(voice, VOICE_MONO_16BIT, RATE, 0, buf, len, v, v); }
    else if (!busy) { busy = true; making = want; making_i = want_i; job(make, NULL); }
  }
  if (voice > 0) ASND_ChangeVolumeVoice(voice, v, v);
}
void tune_end(void) { want = NULL; loud = true; stop(); }
