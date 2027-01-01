#include "snakegame.h"
#include <stdio.h>
#include <stdlib.h>
static SnakeSim S;
static uint32_t z; static int lr(int n){ z=z*1103515245u+12345u; return (z>>16)%n; }
static uint32_t H; static void h(int v){ H=(H^(uint32_t)v)*16777619u; }
int main(int c,char**v){
  int from=atoi(v[1]),to=atoi(v[2]);
  static const int W[4]={13,17,24,30},HH[4]={11,15,19,22}; static const double MS[4]={165,125,92,66}; static const int F[3]={1,3,5}; static const double G[2]={.14,.4};
  if(from==0) for(int y=2026;y<2029;y++) for(int m=0;m<12;m++) for(int d=1;d<=28;d++) printf("D %d %u\n",sk_daily_index(y,m,d),sk_day_seed(y,m,d));
  for(int g=from;g<to;g++){
    z=g*7919+1; int n=lr(3)?1+lr(6):1, sz=lr(4), rules=0; for(int i=0;i<12;i++) if(lr(4)==0) rules|=1<<i;
    SkPlayer p[6]; int allbot=lr(2); for(int i=0;i<n;i++) p[i]=(SkPlayer){"x",i,allbot||i>0&&lr(3)>0,lr(3),""};
    SkSetup o={W[sz],HH[sz],rules,F[lr(3)],MS[lr(4)],(uint32_t)g*2654435761u,lr(3)?0:60+lr(60),n==1?SM_SOLO:1+lr(2),G[lr(2)]};
    sk_make(&S,&o,p,n); int k=0;
    for(;k<3000&&!S.over;k++){
      for(int i=0;i<n;i++) if(!S.s[i].bot&&lr(3)==0){
        // steer a little: a safe random turn
        sk_turn(&S,i,lr(4)); }
      if(n>2&&lr(900)==0){int i=lr(n);S.s[i].left=true;S.s[i].alive=false;}
      sk_step(&S);
      H=2166136261u; h(S.tick);h((int)(S.ms*1000));h((int)S.t);h(S.over);h(S.won);h(S.time_up);h(S.nf);h(S.nwall);h((int)S.rng);
      for(int i=0;i<S.nf;i++){h(S.f[i].t);h(S.f[i].c);h(S.f[i].p);h(S.f[i].exp);}
      for(int i=0;i<S.nwall;i++)h(S.wall[i]);
      for(int i=0;i<S.n;i++)if(S.solid[i]==2)h(i);
      for(int i=0;i<n;i++){Snake*s=&S.s[i];h(s->len);h(s->dir);h(s->alive);h(s->score);h(s->grow);h(s->kill);h(s->nq);h(s->die_order);for(int j=0;j<s->len;j++)h(s->body[j]);for(int j=0;j<s->plen;j++)h(s->prev[j]);}
      for(int i=0;i<S.nev;i++){h(S.ev[i].t);h(S.ev[i].s);}
      int rk[6],m=sk_rank(&S,rk);for(int i=0;i<m;i++)h(rk[i]);
      printf("%d %d %08x\n",g,S.tick,H);
    }
    printf("G %d n%d r%d sc%d len%d t%d over%d\n",g,n,rules,S.s[0].score,S.s[0].len,S.tick,S.over);
  }
}
