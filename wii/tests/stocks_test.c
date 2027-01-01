// The same games as stocks_ref.cjs, by the Wii's rules: cc -ffp-contract=off -Isource tests/stocks_test.c source/stockgame.c -lm
#include "stockgame.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t z;
static double rnd(void) { z += 0x6D2B79F5u; uint32_t t = (z ^ z >> 15) * (1 | z); t = (t + (t ^ t >> 7) * (61 | t)) ^ t; return (t ^ t >> 14) / 4294967296.0; }
static uint32_t zz;
static int lr(int n) { zz = zz * 1103515245u + 12345; return (zz >> 16) % n; }
static const char *f(double v) { static char b[16][20]; static int k; uint64_t u; if (v == 0) v = 0; v += 0.0; memcpy(&u, &v, 8); k = (k + 1) % 16; sprintf(b[k], "%016llx", (unsigned long long)u); return b[k]; }
int main(int c, char **v) {
  static SGame G;
  sg_random = rnd;
  for (int g = atoi(v[1]); g < atoi(v[2]); g++) {
    char d8[16];
    bool daily = g % 2;
    z = g * 7919u + 1; sg_rep = 0;
    sprintf(d8, "2027-0%d-1%d", 1 + g % 9, g % 10);
    sg_new(&G, daily ? d8 : NULL);
    if (g % 3 == 0) sg_rep = 200000;
    sg_start_day();
    zz = g * 31337u + 5;
    for (int d = 0; d < (daily ? 252 : 1600) && !G.done; d++) {
      for (int k = lr(3); k > 0; k--) {
        int a = lr(20), i = lr(14);
        if (a < 14) { int h = lr(6); double m = sg_max(i, h); int part = 1 + lr(4); if (!sg_co[i].unlock || g % 3 == 0) sg_trade(i, floor(m / part), h, false); }
        else if (d % 9 == 0) {
          int s, r;
          if (a == 14) sg_buy_tip(&s, &r); else if (a == 15) sg_pump(i); else if (a == 16) sg_borrow(.25); else if (a == 17) sg_borrow(1); else if (a == 18) sg_repay(); else sg_bribe();
          if (G.done) break;
        }
      }
      if (G.done) break;
      sg_close_day(); sg_start_day();
      int L = sg_len(), goals = __builtin_popcount(G.goals);
      printf("%d|%d|%s|%s|%s|%d|%d|%d|%d|%d|%d|%d|%s|%s|%s|%s|", g, G.day, f(G.cash), f(sg_worth()), f(G.debt), G.heat, G.busts, G.nnews, G.nopt, G.npend, G.st.trades, goals, f(G.mkt), f(sg_worth_at(L - 1)), f(sg_worth_at(L - 200)), f(G.tickWorth));
      for (int i = 0; i < SG_N; i++) printf("%s%.0f/%.0f/%.0f", i ? " " : "", sg_close(i, L - 1) * 100, sg_close(i, L - 100) * 100, sg_prev(i) * 100);
      printf("|%s|%s\n", G.news[0].h, G.nlog ? G.log[0].h : "");
    }
    printf("end %s %s %s %s %s %s %d\n", f(G.st.realised), f(G.st.dividends), f(G.st.best), f(G.year.start), f(G.year.div), f(G.year.fines), G.year.bought);
  }
}
