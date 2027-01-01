#include "sproutmusic.h"
#include "net.h"
#include "save.h"
#include "sproutgame.h"
#include <asndlib.h>
#include <malloc.h>
#include <ogc/cache.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define RATE 32000
#define NONE -99
typedef struct { int lead[64], bass[64], dr[64]; double sd; bool tri; } Track;
static uint32_t seed;
static double rng(void) { seed += 0x6D2B79F5u; uint32_t t = (seed ^ seed >> 15) * (1 | seed); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0; }
static int ri(int n) { return (int)floor(rng() * n); }
static const struct { char n[5]; int len, s[7]; } SCL[5] = {{"maj", 5, {0, 2, 4, 7, 9}}, {"phr", 7, {0, 1, 4, 5, 7, 8, 10}}, {"lyd", 7, {0, 2, 4, 6, 7, 9, 11}}, {"dor", 7, {0, 2, 3, 5, 7, 9, 10}}, {"hmin", 7, {0, 2, 3, 5, 7, 8, 11}}};
static int dg(int sc, int d) { const int n = SCL[sc].len; return SCL[sc].s[(d % n + n) % n] + 12 * (int)floor((double)d / n); }
static void track(Track *t, const char *scale, const char *lead, int root, int bpm, const int *prog, unsigned sd) {
  static const int step[8] = {-2, -1, -1, 0, 1, 1, 2, 3};
  int mo[16], mo2[16], sc = 0;
  for (int i = 0; i < 5; i++) if (!strcmp(scale, SCL[i].n)) sc = i;
  seed = sd;
  int d = 2 + ri(3);
  for (int s = 0; s < 16; s++) if (s % 4 == 0 || rng() < .5) { d += step[ri(8)]; d = d < -1 ? -1 : d > 8 ? 8 : d; mo[s] = d; } else mo[s] = NONE;
  for (int i = 0; i < 16; i++) mo2[i] = mo[i] == NONE ? (rng() < .3 ? 2 + ri(4) : NONE) : mo[i] + (i >= 8);
  for (int b = 0; b < 4; b++) for (int s = 0; s < 16; s++) {
    const int i = b * 16 + s, v = (b == 2 ? mo2 : mo)[s], ch = prog[b];
    t->lead[i] = v == NONE ? NONE : root + 12 + dg(sc, v + ch);
    t->bass[i] = s % 4 == 0 ? root - 12 + dg(sc, ch) : s % 4 == 2 && rng() < .5 ? root - 12 + dg(sc, ch + 2) : NONE;
    t->dr[i] = s % 8 == 0 ? 1 : s % 8 == 4 ? 2 : s % 2 == 0 ? 3 : 0;
  }
  t->lead[60] = root + 12; t->lead[61] = t->lead[62] = t->lead[63] = NONE;
  t->sd = 60.0 / bpm / 4; t->tri = !strcmp(lead, "triangle");
}
// one note into the loop, which wraps round. kind: 0 square, 1 triangle, 2 a drum's falling sine, 3 a clap, 4 a hat
static void note(float *o, int n, int at, int kind, float f, float d, float vol) {
  const int len = d * RATE;
  float g = vol, ph = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0, b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  const float k = powf(.0008f / vol, 1.0f / len), fall = kind == 2 ? powf(.35f, 1.0f / len) : 1;
  float st = f / RATE;
  if (kind > 2) {
    const float w = 6.2831853f * f / RATE, al = sinf(w) / 2 / (kind == 3 ? 1 : powf(10, .05f)), c = cosf(w), a0 = 1 + al;
    if (kind == 3) { b0 = al / a0; b2 = -b0; } else { b0 = b2 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; }
    a1 = -2 * c / a0; a2 = (1 - al) / a0;
  }
  uint32_t r = at * 7919 + 1;
  for (int i = 0; i < len; i++) {
    float v;
    if (kind == 0) {                                              // a square wave with its corners rounded off, so it doesn't whistle
      v = ph < .5f ? 1 : -1;
      float t = ph < .5f ? ph : ph - .5f, s = ph < .5f ? 1 : -1;
      if (t < st) { const float q = t / st; v += s * (q + q - q * q - 1); } else if (t > .5f - st) { const float q = (t - .5f) / st; v -= s * (q * q + q + q + 1); }
    } else if (kind == 1) v = 1 - 4 * fabsf(fmodf(ph + .25f, 1) - .5f);
    else if (kind == 2) v = sinf(ph * 6.2831853f);
    else { r = r * 1664525 + 1013904223; const float x = (int32_t)r / 2147483648.0f; v = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = v; }
    o[(at + i) % n] += v * g;
    g *= k; st *= fall; ph += st; if (ph >= 1) ph -= 1;
  }
}
static s16 *buf, *old, *volatile made;                            // buf: the loop that's here, and which world's it is
static volatile int made_n, made_for = -1;
static volatile bool busy;
static int want = -1, have = -1, voice = -1, len;
static float hz(int m) { return 440 * powf(2, (m - 69) / 12.0f); }
static void make(void *arg) {
  const int w = (int)(intptr_t)arg;
  static const int boss[4] = {0, 1, 0, 5};
  static Track t;
  if (w < SR_NW) { const SrWorld *b = &sr_world[w]; track(&t, b->music.scale, b->music.lead, b->music.root, b->music.bpm, b->music.prog, b->music.seed); } else track(&t, "hmin", "square", 50, 168, boss, 131);
  const int n = (int)(t.sd * 64 * RATE) & ~15;
  float *o = calloc(n, 4);
  s16 *b = memalign(32, n * 2);
  if (o && b) {
    for (int s = 0; s < 64; s++) {
      const int at = s * t.sd * RATE;
      if (t.lead[s] != NONE) note(o, n, at, t.tri, hz(t.lead[s]), t.sd * 1.7, t.tri ? .12f : .05f);
      if (t.bass[s] != NONE) note(o, n, at, 1, hz(t.bass[s]), t.sd * 1.9, .16f);
      if (t.dr[s] == 1) note(o, n, at, 2, 130, .12f, .35f); else if (t.dr[s] == 2) note(o, n, at, 3, 2500, .09f, .12f); else if (t.dr[s] == 3) note(o, n, at, 4, 7000, .03f, .05f);
    }
    for (int i = 0; i < n; i++) { const float v = o[i] * 1.5f; b[i] = (v > 1 ? 1 : v < -1 ? -1 : v) * 32767; }
    DCFlushRange(b, n * 2);
  } else { free(b); b = NULL; }
  free(o);
  made_n = n * 2; made_for = w; made = b; busy = false;
}
static void stop(void) { if (voice > 0) ASND_StopVoice(voice); voice = -1; }
void sprout_music(int w) { if (w == want && voice > 0) return; want = w; stop(); }
void sprout_music_frame(void) {
  const int v = save.music ? 120 : 0;
  if (!busy && made_for >= 0) {
    if (made) { stop(); free(old); old = buf; buf = made; len = made_n; have = made_for; }
    made = NULL; made_for = -1;
  }
  if (want >= 0 && voice < 0) {
    if (have == want) { voice = ASND_GetFirstUnusedVoice(); if (voice > 0) ASND_SetInfiniteVoice(voice, VOICE_MONO_16BIT, RATE, 0, buf, len, v, v); }
    else if (!busy) { busy = true; job(make, (void *)(intptr_t)want); }
  }
  if (voice > 0) ASND_ChangeVolumeVoice(voice, v, v);
}
void sprout_music_end(void) { want = -1; stop(); }
