// The same games as sprout_ref.cjs, with this app's rules; what they write has to be the same, line for line.
#include "../source/sproutgame.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t z, q;
static double rnd(void) { z += 0x6D2B79F5u; uint32_t t = (z ^ z >> 15) * (1 | z); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0; }
static int lr(int n) { q = q * 1103515245u + 12345u; return (q >> 16) % n; }
static void nsfx(const char *s) { (void)s; }
static void nburst(double a, double b, int n, const unsigned *c, int m, double d, double e, int l) { (void)a; (void)b; (void)n; (void)c; (void)m; (void)d; (void)e; (void)l; }
static void nbits(int k, double a, double b) { (void)k; (void)a; (void)b; }
static void nsong(int k) { (void)k; }
static void nnet(const char *e, int a, int b, int c) { (void)e; (void)a; (void)b; (void)c; }
static const char *f(double v) { static char b[16][32]; static int i; i = (i + 1) & 15; snprintf(b[i], 32, "%.4f", v); return !strcmp(b[i], "-0.0000") ? b[i] + 1 : b[i]; }
static void level(const char *t) {
  uint32_t h = 7, c = 0;
  for (int i = 0; i < SL.w * SR_R; i++) { h = h * 31 + SL.map[i]; }
  for (int i = 0; i < SL.w * SR_R; i++) if (SL.in[i]) c = c * 31 + i * 5 + SL.in[i];
  printf("V %s %d %u %u %d ", t, SL.w, h, c, SL.arena);
  if (SL.has_goal) printf("%d,%d", (int)SL.gx, (int)SL.gy);
  printf(" s ");
  for (int i = 0; i < SL.nspawn; i++) printf("%s%d,%d,%d", i ? " " : "", SL.spawn[i].type, SL.spawn[i].tx, SL.spawn[i].ty);
  printf(" d ");
  for (int i = 0; i < SL.ndeco; i++) printf("%s%d,%d,%d", i ? " " : "", SL.deco[i].x, SL.deco[i].y, SL.deco[i].k);
  printf(" p ");
  for (int i = 0; i < SL.nplat; i++) { const SrPlat *p = &SL.plat[i]; if (p->v) printf("%sv%d,%d,%d", i ? " " : "", (int)p->x, (int)p->a, (int)p->b); else printf("%sh%d,%d,%d", i ? " " : "", (int)p->a, (int)p->b, (int)p->y); }
  printf("\n");
}
int main(int n, char **v) {
  const int from = atoi(v[1]), to = atoi(v[2]);
  sr_n = n > 3 ? atoi(v[3]) : 1;              // more: only to see that nothing breaks, the website has nothing to compare it with
  sr_random = rnd; sr_sfx = nsfx; sr_burst = nburst; sr_bits = nbits; sr_song = nsong; sr_net = nnet;
  if (!from) for (int i = 0; i < 60; i++) { char t[16]; snprintf(t, 16, "%d", i); sr_gen(i >> 2, i & 3); level(t); }
  for (int g = from; g < to; g++) {
    static SrCourse C;
    bool custom = false;
    q = g * 7919 + 1; z = g * 977 + 5;
    sr_w = (int[]){320, 416, 300}[g % 3];
    memset(&SG_, 0, sizeof SG_);
    SG_.lives = 5; SG_.gems = lr(100); SG_.power = lr(3); SG_.wi = (g >> 2) % 15; SG_.li = g & 3;
    if (g % 5 == 4) {
      static const int ID[12] = {2, 14, 3, 12, 13, 4, 5, 6, 10, 9, 7, 11}, EK[11] = {EN_BLOB, EN_BEETLE, EN_SPIKY, EN_HOPPER, EN_BAT, EN_SHOOTER, EN_EMBER, EN_ICICLE, EN_PLATH, EN_PLATV, EN_CP};
      memset(&C, 0, sizeof C);
      const int w = C.w = 40 + lr(80);
      for (int x = 0; x < w; x++) { if (lr(9) || x < 6) { C.map[12 * w + x] = lr(6) ? 1 : 10; C.map[13 * w + x] = 1; } else if (lr(2)) C.map[13 * w + x] = 8; }
      for (int i = 0; i < w; i++) { const int x = 5 + lr(w - 5), y = 4 + lr(8); C.map[y * w + x] = ID[lr(12)]; }
      int cp = 0;
      for (int i = 0; i < w / 4.0; i++) { const int k = EK[lr(11)], x = 6 + lr(w - 6), y = 3 + lr(9); if (k == EN_CP && cp++) continue; C.map[y * w + x] = 0; C.e[C.n].kind = k; C.e[C.n].x = x; C.e[C.n++].y = y; }
      C.map[11 * w + w - 3] = 0;
      C.t = lr(15); C.s[0] = 2; C.s[1] = 11; C.g[0] = w - 3; C.g[1] = 11;
      printf("C %d %d ", C.t, w); for (int i = 0; i < w * 14; i++) printf("%s%d", i ? "," : "", C.map[i]); printf(" "); for (int i = 0; i < C.n; i++) printf("%s%d,%d,%d", i ? " " : "", C.e[i].kind, C.e[i].x, C.e[i].y); printf("\n");
      SG_.mode = g % 2 ? SR_COURSE : SR_TEST; custom = true; sr_course(&C); level("c");
    } else sr_gen(SG_.wi, SG_.li);
    sr_begin(false);
    if (g % 4 && !custom) { const int tx = lr(SL.w - 30); for (int ty = 0; ty < 13; ty++) { const int b = SL.map[(ty + 1) * SL.w + tx]; if (!SL.map[ty * SL.w + tx] && (b == 1 || b == 5 || b == 10)) { SP_[0].x = tx * 16; SP_[0].y = (ty + 1) * 16 - SP_[0].h; sr_cam = fmax(0, SP_[0].x - 60); break; } } }
    if (g % 4 == 3 && SL.arena >= 0) { SP_[0].x = (SL.arena + 1) * 16; SP_[0].y = 190 - SP_[0].h; sr_cam = SP_[0].x - 100; }
    int dir = 1, jump = 0, run = 0, deaths = 0; bool pj = false, pr = false;
    for (int k = 0; k < 4000; k++) {
      if (!lr(50)) dir = lr(7) ? 1 : -1;
      if (!lr(200)) dir = 0;
      if (!lr(14)) jump = 4 + lr(24);
      if (!lr(40)) run = lr(3) ? 1 : 0;
      if (SP_[0].power == 2 && !lr(20)) run ^= 1;
      if (SL.boss_on && !lr(12)) dir = lr(3) - 1;
      lr(900);
      const bool j = jump-- > 0;
      if (sr_state == SR_CLEARED) sr_after(); else { SrKeys in[4] = {{dir < 0, dir > 0, j, run, j && !pj, run && !pr}}; for (int i = 1; i < sr_n; i++) { in[i] = in[0]; if (k / 40 % 4 == i) in[i].l = !(in[i].r = !in[i].r); in[i].p_jump = in[i].jump = k / 12 % 5 == i; } sr_step(in); }
      pj = j; pr = run;
      const bool clear = sr_state == SR_CLEARED;
      if (sr_state == SR_DIED && SG_.mode == SR_STORY && --SG_.lives < 0) SG_.lives = 0;
      if (k % 15 == 0 || clear) {
        printf("%d %d %d %d %d %d %s %s %s %s %d%d%d %d c%s f%d s", g, k, SG_.score, SG_.lives, SG_.gems, SG_.time, f(SP_[0].x), f(SP_[0].y), f(SP_[0].vx), f(SP_[0].vy), SP_[0].power, SP_[0].dead, SP_[0].ground, SP_[0].inv, f(sr_cam), SL.nfire);
        for (int i = 0; i < SL.nshot; i++) printf("%s%s,%s", i ? ";" : "", f(SL.shot[i].x), f(SL.shot[i].y));
        printf(" i"); for (int i = 0; i < SL.nitem; i++) printf("%s%s,%s", i ? ";" : "", f(SL.item[i].x), f(SL.item[i].y));
        printf(" p"); for (int i = 0; i < SL.nplat && i < 4; i++) printf("%s%s,%s", i ? ";" : "", f(SL.plat[i].x), f(SL.plat[i].y));
        printf(" e "); int c = 0;
        for (int i = 0; i < SL.nen; i++) if (SL.en[i].active) { const SrEnt *e = &SL.en[i]; printf("%s%d,%s,%s", c++ ? " " : "", e->type, f(e->x), f(e->y)); if (e->type == EN_BOSS) printf(",%d", e->hp); }
        printf("\n");
      }
      if (sr_state == SR_DIED) { if (++deaths > 3) break; SG_.power = lr(3); if (custom) sr_course(&C); else sr_gen(SG_.wi, SG_.li); sr_begin(SG_.has_cp); printf("again\n"); }
      if (clear && !(k % 7)) { printf("clear %d\n", SL.end_t); break; }
    }
  }
}
