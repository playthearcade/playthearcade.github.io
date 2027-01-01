// The same games as tests/space_ref.cjs, with the Wii's rules. Build with the sanitizers on.
#include "spacegame.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static int32_t z = 1;
static double rnd(void) { z = (int32_t)((uint32_t)z + 0x6D2B79F5u); uint32_t u = z, t = (u ^ u >> 15) * (1 | u); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0; }
static void none(int i) { (void)i; }
static void boom(double x, double y, unsigned c, int n, double p) { (void)x; (void)y; (void)c; (void)n; (void)p; }
static void shake(double v) { (void)v; }
static uint32_t q;
static int lr(int n) { q = q * 1103515245u + 12345u; return (q >> 16) % n; }
static const char *f(double v) { static char b[32][32]; static int k; char *s = b[k = (k + 1) % 32]; if (fabs(v) < .00005) v = 0; sprintf(s, "%.4f", v); return s; }
int main(int c, char **v) {
  static SpGame G;
  int from = atoi(v[1]), to = atoi(v[2]), many = c > 3 ? atoi(v[3]) : 1;
  sp_random = rnd; sp_sound = none; sp_boom = boom; sp_shake = shake;
  sp_init();
  if (!from && many == 1) for (int i = 0; i < 100; i++) {
    const SpLevel *l = &sp_level[i];
    printf("L %d %d %s %d %d %g %s %g #%06x,#%06x %d", i, l->world, l->name, l->cols, l->rows, l->speed, f(l->dive), l->bullet, l->bg[0] >> 8, l->bg[1] >> 8, l->boss);
    for (int k = 0; k < l->ntypes; k++) { const SpType *t = &sp_type[l->types[k]]; printf(" %d,%d,%d,#%06x,#%06x,%d,%d,%d,%s,%s,%s,%g,%s", t->hp, t->r, t->score, t->color >> 8, t->bullet >> 8, t->spread, t->big, t->straight, f(t->fmin), f(t->fmax), f(t->drop), t->weave, f(t->scale)); }
    puts("");
  }
  for (int g = from; g < to; g++) {
    q = g * 7919u + 1; z = g * 977 + 5;
    sp_run(&G, g * 37 % 100, g % 3, many);
    SpKeys K[4] = {{.fire = true}};
    int ax = 0, ay = 0, levels = 0;
    bool held = true;
    for (int k = 0; k < 9000; k++) {
      if (lr(18) == 0) { ax = lr(3) - 1; ay = lr(3) - 1; held = lr(8) > 0; K[0].aim = lr(5) == 0; K[0].tx = lr(961); K[0].ty = lr(721); }
      double d = ax && ay ? .7071 : 1;
      K[0].fire = held || K[0].aim;                 // a drag on the website fires too
      K[0].ax = ax * d; K[0].ay = ay * d;
      for (int i = 1; i < many; i++) { K[i] = K[0]; K[i].ax = -K[0].ax * i / 2; K[i].tx = 960 - K[0].tx / i; }
      sp_step(&G, lr(40) == 0 ? .05 : 1 / 60.0, K);
      if (many == 1 && (k % 20 == 0 || G.state)) {
        const SpShip *p = &G.ship[0];
        printf("%d %d %d %d %d %d %d %d %s %s %d%d%d %s b%d e%d u%d B", g, k, G.state, G.score, G.lives, G.shots, G.hits, G.kills, f(p->x), f(p->y), p->power, p->shield, p->dead, f(p->invuln), G.nb, G.ne, G.npu);
        if (G.boss.on) printf("%s,%s,%g", f(G.boss.x), f(G.boss.y), G.boss.hp);
        for (int i = 0; i < G.nen; i++) { const SpEnemy *e = &G.en[i]; if (e->alive) printf(" %d:%s,%s,%d", e->state, f(e->x), f(e->y), e->hp); else printf(" -"); }
        printf(" "); for (int i = 0; i < 4 && i < G.ne; i++) printf("%s%s,%s", i ? " " : "", f(G.e[i].x), f(G.e[i].y));
        puts("");
      }
      if (G.state == SP_OVER) break;
      if (G.state == SP_CLEAR) { if (++levels == 3) break; sp_start(&G, (G.level + 1) % 100); }
    }
    if (many > 1) printf("%d: level %d score %d lives %d most shots ok\n", g, G.level, G.score, G.lives);
  }
}
