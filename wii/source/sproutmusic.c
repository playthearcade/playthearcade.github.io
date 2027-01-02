#include "sproutmusic.h"
#include "sproutgame.h"
#include "tune.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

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
static float hz(int m) { return 440 * powf(2, (m - 69) / 12.0f); }
static double score(int w, Loop *l) {
  static const int boss[4] = {0, 1, 0, 5};
  static Track t;
  if (w < SR_NW) { const SrWorld *b = &sr_world[w]; track(&t, b->music.scale, b->music.lead, b->music.root, b->music.bpm, b->music.prog, b->music.seed); } else track(&t, "hmin", "square", 50, 168, boss, 131);
  for (int s = 0; l && s < 64; s++) {
    const double at = s * t.sd;
#define NOTE(k, f, d, v, e) tune_note(l, at, &(Note){k, f, d, v, 0, e})
    if (t.lead[s] != NONE) NOTE(t.tri ? N_TRI : N_SQUARE, hz(t.lead[s]), t.sd * 1.7, t.tri ? .12f : .05f, .0008f);
    if (t.bass[s] != NONE) NOTE(N_TRI, hz(t.bass[s]), t.sd * 1.9, .16f, .0008f);
    if (t.dr[s] == 1) tune_note(l, at, &(Note){N_KICK, 130, .12f, .35f, 0, .0008f, 130 * .35f, .12f}); else if (t.dr[s] == 2) NOTE(N_CLAP, 2500, .09f, .12f, .0008f); else if (t.dr[s] == 3) NOTE(N_HAT, 7000, .03f, .05f, .0008f);
  }
  return t.sd * 64;
}
void sprout_music(int w) { tune(w < 0 ? NULL : score, w); }
