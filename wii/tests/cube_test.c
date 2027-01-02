// The same games with the Wii's rules: cube_test <from> <to>. Its output should be the same as cube_ref.cjs's, line for line.
#include "cubegame.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static uint32_t z = 1, q;
static double dice(void) { z += 0x6D2B79F5u; uint32_t t = (z ^ z >> 15) * (1 | z); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0; }
static unsigned lr(unsigned n) { q = q * 1103515245u + 12345u; return (q >> 16) % n; }
static char buf[32]; static int bi;
static const char *f(double v) { static char b[32][32]; char *s = b[bi++ % 32]; snprintf(s, 32, "%.4f", v + 1e-9); return s[0] == '-' && atof(s) == 0 ? s + 1 : s; }
int main(int c, char **v) {
  const int from = atoi(v[1]), to = atoi(v[2]); (void)buf; (void)c;
  cu_random = dice;
  if (!from) for (int k = 0; k < CU_KINDS; k++) for (int b = 0; b < 2; b++) { CuUnit u = {.kind = k, .T = cu_kinds[k].T}; for (int l = 0; l < 3; l++) { cu_apply_upgrade(&u, 'A' + b); printf("U %s %c %d", cu_kinds[k].key, 'A' + b, l); for (int i = 0; i < CUF_N; i++) printf(" %s", f(u.T.f[i])); printf("\n"); } }
  for (int g = from; g < to; g++) {
    q = g * 7919 + 1; z = g * 977 + 5;
    CG.mode = g % 4 == 1 ? CUM_VS : g % 4 == 2 ? CUM_COOP : CUM_SOLO; CG.seed = g * 31337; CG.autoWave = g % 3 == 0;
    CG.nobst = 30; for (int i = 0; i < 30; i++) { CG.obst[i].x = lr(620) / 10.0 - 31; CG.obst[i].z = lr(340) / 10.0 - 17; CG.obst[i].r = .5 + lr(9) / 10.0; }
    CG.stats.xp = CG.stats.best = 0; cu_reset(); CG.play = true; if (g % 5 == 4) CG.wave = 12 + lr(6);
    const double dts[4] = {1 / 60.0, 2 / 60.0, 3 / 60.0, .05}, dt = dts[g % 4]; const int rich = g % 3;
    for (int k = 0; k < 7000 && CG.play; k++) {
      if (lr(25) == 0) {
        const int a = lr(10), i = CG.units ? lr(CG.units) : 0;
        if (a < 6) { const int kind = lr(36); const double x = lr(640) / 10.0 - 32, y = lr(360) / 10.0 - 18; cu_place(kind, x, y); }
        else if (a < 8 && CG.units) { const char p = lr(2) ? 'B' : 'A'; CuUnit *u = &CG.unit[i]; if (cu_upgradable(u, p) && CG.coins >= cu_kinds[u->kind].cost[u->lvl]) { CG.coins -= cu_kinds[u->kind].cost[u->lvl]; cu_apply_upgrade(u, p); } }
        else if (a == 8 && CG.units && lr(3) == 0) { CG.coins += cu_refund(&CG.unit[i]); cu_remove(&CG.unit[i]); } else if (a == 9) cu_start_wave();
        if (rich && lr(4) == 0) CG.coins += 150 * rich;
      }
      cu_step(dt, dt);
      if (k % 30 == 0 || !CG.play) {
        printf("%d %d w%d %d %s c%d k%d q%d x%d T%d b%d s%d t", g, k, CG.wave, CG.inWave, f(CG.hp), CG.coins, CG.kills, CG.nq, CG.stats.xp, CG.units, CG.bombs, CG.shots);
        for (int i = 0; i < CG.tanks; i++) printf("%s%s,%s", i ? " " : "", f(CG.tank[i].d), f(CG.tank[i].hp));
        printf(" | ");
        for (int i = 0; i < CG.cubes && i < 12; i++) { const CuCube *e = &CG.cube[i]; printf("%s%d:%s,%s,%s", i ? " " : "", e->kind, f(e->d), f(e->hp), f(e->slow)); }
        printf(" | ");
        for (int i = 0; i < CG.units && i < 8; i++) { const CuUnit *t = &CG.unit[i]; printf("%s%d:%s,%s,%d,%d,%d", i ? " " : "", t->kind, f(t->kind >= CU_DEPOT ? 0 : atan2(sin(t->aim), cos(t->aim))), f(t->cd), t->kills, t->spent, t->lvl); }
        printf("\n");
      }
    }
  }
}
