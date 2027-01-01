#include "stockgame.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const Company sg_co[SG_N] = {
  {"CUBE", "Cubeware Systems", S_TECH, 142, 0.0165, 0.0005, 0, 0}, {"POLY", "Polytrack Motors", S_TECH, 48, 0.0225, 0.0006, 0, 0}, {"ARCD", "The Arcade", S_FUN, 23, 0.021, 0.0007, 0, 0},
  {"BLCK", "Blockcraft Mining", S_ENERGY, 67, 0.018, 0.0003, 0.035, 0}, {"SPIN", "Spin Casinos", S_FUN, 31, 0.0255, 0.0004, 0.02, 0}, {"SVB", "San Varro Bank", S_FINANCE, 88, 0.012, 0.0003, 0.04, 0},
  {"FRNT", "Frontier Freight", S_RETAIL, 54, 0.0135, 0.0003, 0.025, 0}, {"APEX", "Apex Telecom", S_TECH, 19, 0.015, 0.0002, 0.055, 0}, {"NTHR", "Nether Oil & Gas", S_ENERGY, 112, 0.0195, 0.0002, 0.045, 0},
  {"HEAL", "Healblock Pharma", S_HEALTH, 76, 0.0203, 0.0005, 0.01, 0}, {"BRUT", "Brute Fitness", S_HEALTH, 12, 0.0285, 0.0006, 0, 0}, {"OUTP", "Outpost Stores", S_RETAIL, 38, 0.0142, 0.0003, 0.03, 0},
  {"BTCB", "Bitcube", S_CRYPTO, 412, 0.03, 0.0006, 0, 25000}, {"DOGE", "Dogeblock", S_CRYPTO, 2.4, 0.04, 0.0004, 0, 25000}};
const char *const sg_sector[SG_SECTORS] = {"Technology", "Energy", "Finance", "Retail", "Health", "Entertainment", "Crypto"};
const Goal sg_goal[SG_GOALS] = {{12500, "First profit", "Reach $12,500", NULL}, {25000, "Doubled up", "Reach $25,000", "Unlocks crypto"}, {50000, "Serious money", "Reach $50,000", "Back-room deals at half price"},
  {100000, "Six figures", "Reach $100,000", "Unlocks options"}, {250000, "Quarter million", "Reach $250,000", NULL}, {500000, "Half a million", "Reach $500,000", NULL}, {1000000, "Millionaire", "Reach $1,000,000", NULL}, {10000000, "Tycoon", "Reach $10,000,000", NULL}};
#define L(...) (const char *const[]){__VA_ARGS__}
static const char *const GOOD[8] = {"{n} beats earnings forecasts by a mile", "{n} lands a huge government contract", "Analysts upgrade {n} to \"strong buy\"", "{n} announces a surprise buyback", "Record quarter at {n} sends shares soaring", "{n} unveils a product nobody saw coming", "Takeover rumours swirl around {n}", "{n} CEO: \"best year in our history\""};
static const char *const BAD[8] = {"{n} misses earnings, cuts its outlook", "Regulators open an investigation into {n}", "{n} recalls its flagship product", "CEO of {n} resigns after scandal", "{n} warns of weak demand ahead", "Hackers breach {n} customer data", "Short seller publishes a damning report on {n}", "{n} slashes its dividend"};
static const char *const CGOOD[4] = {"A celebrity tweets about {n}", "{n} listed on a major exchange", "Whales are buying {n}", "{n} to the moon, say forums"};
static const char *const CBAD[4] = {"Exchange holding {n} is hacked", "Regulators threaten to ban {n}", "{n} founder vanishes with the keys", "Whales dump {n}"};

SGame *SG;
double sg_rep, sg_frac, sg_prison_in, sg_prison_out;
int sg_events;
SReport sg_rep_year;
static double half(void) { return .5; }
double (*sg_random)(void) = half;
static void no_toast(const char *t, int k, const char *s, int u, int c) {}
static void no_sound(int s) {}
void (*sg_toast)(const char *, int, const char *, int, int) = no_toast;
void (*sg_sound)(int) = no_sound;
#define G SG
static bool in_prison;

// ---------- the dice ----------
// The market's own, in the daily challenge, come from the date, the day and the part of the market they're for, so what one
// player does can't change what anyone else sees.
static uint32_t dice;
static bool dicey;
static double next(uint32_t *a) {
  *a += 0x6D2B79F5u;
  uint32_t t = (*a ^ *a >> 15) * (1 | *a);
  t = (t + (t ^ t >> 7) * (61 | t)) ^ t;
  return (t ^ t >> 14) / 4294967296.0;
}
static uint32_t hash(const char *s) { uint32_t h = 2166136261u; for (; *s; s++) { h ^= (uint8_t)*s; h *= 16777619u; } return h; }
static void stream(const char *what, int i) {
  char k[48];
  if (!G->daily[0]) { dicey = false; return; }
  if (i >= 0) sprintf(k, "%s:%d:%s%d", G->daily, G->day, what, i); else sprintf(k, "%s:%d:%s", G->daily, G->day, what);
  dice = hash(k); dicey = true;
}
static double mr(void) { return dicey ? next(&dice) : sg_random(); }
static double mrand(double a, double b) { return a + mr() * (b - a); }
#define mpick(n, ...) pick_from(n, L(__VA_ARGS__), true)
static const char *pick_from(int n, const char *const *l, bool market) { return l[(int)floor((market ? mr() : sg_random()) * n)]; }
static double mgauss(void) {
  double u = 0, v = 0;
  while (!u) u = mr();
  while (!v) v = mr();
  return sqrt(-2 * log(u)) * cos(2 * 3.141592653589793 * v);
}
static bool beat_of(int i, int T) {                  // whether company i does well in its report on day T
  if (G->daily[0]) { char k[48]; sprintf(k, "%s:beat:%d:%d", G->daily, i, T); uint32_t a = hash(k); return next(&a) < 0.52; }
  if (G->s[i].beat < 0) G->s[i].beat = sg_random() < 0.52;
  return G->s[i].beat;
}
static double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static uint64_t cents64(double v) {                   // v in cents, rounded the way the website rounds (exactly, and halves up)
  if (!(v > 0)) return 0;
  int e;
  uint64_t m = (uint64_t)ldexp(frexp(v, &e), 53) * 100;
  int sh = 53 - e;
  if (sh <= 0) return (uint64_t)v * 100;
  if (sh > 62) return 0;
  return (m + (1ull << (sh - 1))) >> sh;
}
static uint32_t cents(double v) { uint64_t c = cents64(v); return c > 4200000000u ? 4200000000u : c; }

// ---------- words ----------
static void group(char *out, uint64_t n) {
  char b[24];
  int l = sprintf(b, "%llu", (unsigned long long)n), k = 0;
  for (int i = 0; i < l; i++) { if (i && (l - i) % 3 == 0) out[k++] = ','; out[k++] = b[i]; }
  out[k] = 0;
}
static bool half_up(double a, int d) {                // a is as good as halfway between two amounts: the website goes by the number as it's written out
  char b[40];
  for (int p = 15; p < 18; p++) { snprintf(b, sizeof b, "%.*g", p, a); if (strtod(b, NULL) == a) break; }
  const char *dot = strchr(b, '.');
  for (int i = 0; dot && i <= d; i++) if (!*++dot) return false;
  return dot && *dot >= '5';
}
void sg_num(char *out, double v) { if (v < 0) *out++ = '-'; group(out, (uint64_t)floor(fabs(v) + .5)); }
void sg_money(char *out, double v, int d) {
  bool neg = v < 0;
  double a = fabs(v), q = a * (d ? 100 : 1), part = q - floor(q);
  if (fabs(part - .5) > 1e-5 || a > 1e12) q = floor(q + .5);
  else q = floor(q) + half_up(a, d);
  if (!(a < 1e15)) { strcpy(out, neg ? "-$999T" : "$999T"); return; }
  if (neg) *out++ = '-';
  *out++ = '$';
  uint64_t n = (uint64_t)q;
  group(out, d ? n / 100 : n);
  if (d) sprintf(out + strlen(out), ".%02d", (int)(n % 100));
}
void sg_money_short(char *out, double v) { if (fabs(v) >= 1e6 && fabs(v) < 1e15) sprintf(out, "%s$%.2fM", v < 0 ? "-" : "", fabs(v) / 1e6); else sg_money(out, v, fabs(v) >= 1e4 ? 0 : 2); }
void sg_pct(char *out, double v, bool sign) { sprintf(out, "%s%.2f%%", sign && v > 0 ? "+" : "", v * 100); }
static const char *M(double v, int d) { static char b[6][28]; static int k; k = (k + 1) % 6; sg_money(b[k], v, d); return b[k]; }
static const char *Q(double v) { static char b[3][28]; static int k; k = (k + 1) % 3; sg_num(b[k], v); return b[k]; }
static const char *sgn(double v) { return v >= 0 ? "+" : ""; }
void sg_date(int day, char *out, bool year) {         // trading days only, from the first Monday of 2026
  static const char *const mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int w = day >= 0 ? day / 5 : -((4 - day) / 5), d = 20458 + w * 7 + (day - w * 5);       // days since 1970
  int z = d + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  int dd = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9, y = yoe + era * 400 + (m <= 2);
  if (year) sprintf(out, "%d %s %d", dd, mon[m - 1], y); else sprintf(out, "%d %s", dd, mon[m - 1]);
}
static void fill(char *out, int n, const char *s, const char *with) {        // {n}: the company, {s}: the sector
  const char *b = strchr(s, '{');
  if (b) snprintf(out, n, "%.*s%s%s", (int)(b - s), s, with, b + 3); else snprintf(out, n, "%s", s);
}
static void add_news(const char *h, double fx, int kind, int stock) {
  memmove(&G->news[1], &G->news[0], (SG_NEWS - 1) * sizeof(SNews));
  if (G->nnews < SG_NEWS) G->nnews++;
  SNews *n = &G->news[0];
  n->day = G->day; n->fx = fx; n->kind = kind; n->stock = stock;
  snprintf(n->h, sizeof n->h, "%s", h);
  if (kind != N_EARN && !in_prison) sg_sound(SND_NEWS);
}
static void news_about(const char *tmpl, const char *who, double fx, int kind, int stock) { char b[174]; fill(b, sizeof b, tmpl, who); add_news(b, fx, kind, stock); }
static void log_it(double amt, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void log_it(double amt, const char *fmt, ...) {
  memmove(&G->log[1], &G->log[0], (SG_LOG - 1) * sizeof(SLog));
  if (G->nlog < SG_LOG) G->nlog++;
  va_list a;
  va_start(a, fmt); vsnprintf(G->log[0].h, sizeof G->log[0].h, fmt, a); va_end(a);
  G->log[0].day = G->day; G->log[0].amt = amt;
}
static void toast(const char *t, int kind, const char *small) { if (!in_prison) sg_toast(t, kind, small, -1, -1); }

// ---------- prices ----------
static int block_of(int day) { return (day + 255) / 15; }        // day 0 is the first after the year of history; blocks start on multiples of 15
int sg_len(void) { int n = SG_YEAR + G->day; return n < SG_HIST ? n : SG_HIST; }
static double at_day(int i, int day) { return G->block[i][block_of(day) % SG_BLOCKS] / 100.0; }
double sg_close(int i, int k) { return at_day(i, G->day - sg_len() + k); }
double sg_worth_at(int k) { return G->worthHist[(G->day - sg_len() + k + SG_YEAR) % SG_HIST]; }
double sg_price(int i) { return at_day(i, G->day - 1); }
double sg_prev(int i) { return G->s[i].prev ? G->s[i].prev : sg_price(i); }
static void new_year(double start, int day) { memset(&G->year, 0, sizeof G->year); G->year.start = start; G->year.startDay = day; }
static void gen_history(int i) {                       // a year to look back on
  const Company *c = &sg_co[i];
  double p = c->p, mood = 0;
  for (int d = 0; d < SG_YEAR; d++) {
    G->block[i][block_of(-1 - d)] = cents(p);
    if (d % SG_TICK == SG_TICK - 1) {
      mood = clampd(mood * 0.63 + mgauss() * 0.4, -1, 1);
      double g = mgauss();
      p /= exp(c->drift * SG_TICK + mood * 0.002 * SG_TICK + c->vol * sqrt(SG_TICK) * g);
    }
  }
  G->s[i].prev = at_day(i, -1 - SG_TICK);
}
void sg_new(SGame *g, const char *daily) {
  SG = g;
  memset(g, 0, sizeof *g);
  g->v = 1; g->cash = SG_START; g->mkt = 0.2; g->opened = -1; g->st.best = SG_START; g->tickWorth = SG_START;
  for (int i = 0; i < SG_N; i++) g->s[i].beat = -1;
  char b[80];
  dicey = false;
  if (daily) { snprintf(b, sizeof b, "bull-run-%s", daily); dice = hash(b); dicey = true; }
  for (int i = 0; i < SG_N; i++) gen_history(i);
  new_year(SG_START, 0);
  for (int d = 0; d < SG_YEAR; d++) g->worthHist[d] = SG_START;
  in_prison = true;                                   // (quietly)
  add_news("The exchange opens. You have $10,000 to invest.", 0, N_INFO, -1);
  in_prison = false;
  if (daily) {
    static const char *const mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int y = 0, m = 1, d = 1;
    sscanf(daily, "%d-%d-%d", &y, &m, &d);
    snprintf(g->daily, sizeof g->daily, "%s", daily);
    g->intro = true;
    snprintf(g->news[0].h, sizeof g->news[0].h, "Daily challenge for %d %s %d: one year, $10,000, the same market for everyone. Make it count.", d, mon[(m + 11) % 12], y);
  }
}
static double day_target(int i) {
  const Company *c = &sg_co[i];
  stream("move", i);
  double r = (c->drift * 0.6 + c->vol * c->vol / 2 + G->mkt * 0.0008 + G->sect[c->s] * 0.0006) * SG_TICK + G->s[i].shock + G->s[i].mom * 0.15 + c->vol * sqrt(SG_TICK) * mgauss();
  return sg_price(i) * exp(clampd(r, -0.45, 0.45));
}
static int posmod(int a, int b) { return ((a % b) + b) % b; }
static int earn_at(int i) { return i * 9 % 126; }
static void open_day(void) {
  if (G->heat > 0 && G->day % 5 == 0) G->heat--;
  G->opened = G->day;
  if (G->day % SG_TICK) { for (int i = 0; i < SG_N; i++) G->targets[i] = sg_price(i); return; }
  // the mood of the market and each sector drifts between updates
  stream("mood", -1);
  G->mkt = clampd(G->mkt * 0.8 + mgauss() * 0.3, -1, 1);
  for (int k = 0; k < SG_SECTORS; k++) G->sect[k] = clampd(G->sect[k] * 0.63 + mgauss() * 0.4, -1, 1);
  for (int i = 0; i < SG_N; i++) G->s[i].shock *= 0.6;
  // reports twice a year, and dividends with them
  for (int i = 0; i < SG_N; i++) {
    const Company *c = &sg_co[i];
    stream("earn", i);
    if (c->s == S_CRYPTO) { G->s[i].mom *= 0.9; continue; }
    if ((G->day + SG_TICK + earn_at(i)) % SG_EARN < SG_TICK) {        // whispers the update before are right three times in four
      bool nb = beat_of(i, G->day + SG_TICK);
      if (mr() < 0.35) {
        bool say = mr() < 0.75 ? nb : !nb;
        news_about(say ? mpick(2, "Whispers that {n} will beat expectations this week", "Analysts expect a strong report from {n}") : mpick(2, "Rumours of a weak quarter at {n}", "Insiders nervous ahead of the {n} report"), c->n, 0, N_RUMOUR, i);
      }
    }
    if ((G->day + earn_at(i)) % SG_EARN < SG_TICK && G->day > 0) {
      bool beat = beat_of(i, G->day);
      double size = mrand(0.03, 0.13) * (beat ? 1 : -1);
      G->s[i].beat = -1;
      G->s[i].shock += size * 0.4; G->s[i].mom = clampd(G->s[i].mom + size * 0.15, -0.03, 0.03);
      news_about(beat ? mpick(3, GOOD[0], "Strong results at {n}; shares jump", "{n} earnings top estimates") : mpick(2, "{n} disappoints on earnings", "{n} profit falls short of estimates"), c->n, size, N_EARN, -1);
      double q = G->hold[i].qty;
      if (c->div > 0 && q > 0) {
        double each = sg_price(i) * c->div / 2, amt = q * sg_price(i) * c->div / 2;
        char a[64], b[64];
        G->cash += amt; G->st.dividends += amt; G->year.div += amt;
        sprintf(a, "Dividend from %s: %s", c->t, M(amt, 2)); sprintf(b, "%s shares × %s", Q(q), M(each, 2));
        toast(a, K_GOLD, b); log_it(amt, "Dividend from \1%s", c->t);
      }
    }
    G->s[i].mom *= 0.9;
  }
  // tips that were paid for come true on the day
  int k = 0;
  for (int e = 0; e < G->npend; e++) {
    SPend *v = &G->pend[e];
    if (v->day > G->day) { G->pend[k++] = *v; continue; }
    if (v->type == P_STOCK) { G->s[v->i].shock += v->size * 0.4; G->s[v->i].mom = clampd(G->s[v->i].mom + v->size * 0.15, -0.03, 0.03); add_news(v->text, v->size, N_STOCK, v->i); }
    else if (v->type == P_CRASH) G->crashIn = 1;
    else if (v->type == P_PUMP) { G->s[v->i].shock += v->size * 0.5; add_news(v->text, v->size, N_STOCK, v->i); }
    else { G->s[v->i].shock += v->size * 0.7; G->s[v->i].mom = -0.02; add_news(v->text, v->size, N_STOCK, v->i); }
  }
  G->npend = k;
  stream("news", -1);
  double roll = mr();
  // a crash about once every three years, sometimes with a warning the update before
  if (G->crashIn > 0 && --G->crashIn == 0) {
    double size = -mrand(0.12, 0.25);
    G->mkt = -0.8;
    for (int i = 0; i < SG_N; i++) G->s[i].shock += size * mrand(0.3, 0.5);
    add_news(mpick(3, "BLACK MONDAY: markets in free fall", "Panic selling grips the exchange", "Global crisis: biggest one-day drop in years"), size, N_MKT, -1);
    if (!in_prison) sg_sound(SND_ALARM);
  } else if (roll < 0.02 && !G->crashIn) {
    G->crashIn = mr() < 0.6 ? 2 : 1;
    if (G->crashIn == 2) add_news(mpick(3, "Traders nervous as volatility spikes", "Warning signs flash across the market", "Whispers of trouble in the banking system"), 0, N_RUMOUR, -1);
  } else if (roll < 0.12) {
    bool good = mr() < 0.5;
    double size = mrand(0.012, 0.045) * (good ? 1 : -1);
    G->mkt = clampd(G->mkt + size * 8, -1, 1);
    for (int i = 0; i < SG_N; i++) G->s[i].shock += size * mrand(0.3, 0.5);
    add_news(good ? mpick(4, "Markets surge as interest rates are cut", "Record jobs report lifts every sector", "Trade deal signed; stocks jump", "Inflation cools, markets celebrate")
                  : mpick(4, "Markets tumble on recession fears", "Interest rates raised more than expected", "Bank failure rattles investors", "Oil shock sends markets lower"), size, N_MKT, -1);
  } else if (roll < 0.32) {
    int s = (int)floor(mr() * SG_SECTORS);
    bool good = mr() < 0.5;
    double size = mrand(0.02, 0.07) * (good ? 1 : -1);
    G->sect[s] = clampd(G->sect[s] + size * 8, -1, 1);
    for (int i = 0; i < SG_N; i++) if (sg_co[i].s == s) G->s[i].shock += size * mrand(0.3, 0.5);
    news_about(good ? mpick(3, "{s} stocks rally on strong demand", "Government unveils support package for {s}", "Investors pile into {s}") : mpick(3, "{s} stocks slide on new regulation", "Supply problems hit {s} companies", "{s} sell-off as costs spike"), sg_sector[s], size, N_SECT, -1);
  } else if (roll < 0.75) {
    int i = (int)floor(mr() * SG_N);
    bool good = mr() < 0.5, cr = sg_co[i].s == S_CRYPTO;
    double size = mrand(0.03, 0.12) * (good ? 1 : -1);
    G->s[i].shock += size * 0.4; G->s[i].mom = clampd(G->s[i].mom + size * 0.15, -0.03, 0.03);
    news_about(cr ? pick_from(4, good ? CGOOD : CBAD, true) : pick_from(8, good ? GOOD : BAD, true), sg_co[i].n, size * (cr ? 1.6 : 1), N_STOCK, i);
  }
  for (int i = 0; i < SG_N; i++) G->targets[i] = day_target(i);
}
void sg_start_day(void) { sg_frac = 0; if (G->opened != G->day) open_day(); }

// ---------- money ----------
static int shorted(int *o) {                          // the shorts, the first opened first
  int n = 0;
  for (int i = 0; i < SG_N; i++) if (G->sh[i].qty > 0) { int k = n++; for (; k && G->when[o[k - 1]] > G->when[i]; k--) o[k] = o[k - 1]; o[k] = i; }
  return n;
}
double sg_holdings(void) { double v = 0; for (int i = 0; i < SG_N; i++) v += G->hold[i].qty * sg_price(i); return v; }
static double short_pl(void) { double v = 0; for (int i = 0; i < SG_N; i++) v += (G->sh[i].cost - sg_price(i)) * G->sh[i].qty; return v; }
double sg_collateral(void) { double v = G->cash; for (int i = 0; i < SG_N; i++) v -= G->sh[i].qty * G->sh[i].cost; return v; }
double sg_opt_value(const SOpt *o) { double d = o->put ? o->strike - sg_price(o->i) : sg_price(o->i) - o->strike; return d > 0 ? d * o->qty : 0; }
double sg_worth(void) { double v = G->cash + sg_holdings() + short_pl() - G->debt; for (int i = 0; i < G->nopt; i++) v += sg_opt_value(&G->opt[i]); return v; }
bool sg_unlocked(double amt) { return (G->st.best > sg_rep ? G->st.best : sg_rep) >= amt; }
bool sg_locked(int i) { return i >= 0 && sg_co[i].unlock && !sg_unlocked(sg_co[i].unlock); }
static void year_trade(double gain, const char *what) {
  if (!G->year.ntrades || gain > G->year.best.gain) { G->year.best.gain = gain; snprintf(G->year.best.what, sizeof G->year.best.what, "%s", what); }
  if (!G->year.ntrades || gain < G->year.worst.gain) { G->year.worst.gain = gain; snprintf(G->year.worst.what, sizeof G->year.worst.what, "%s", what); }
  G->year.ntrades++;
}
static void raise_cash(double amount) {               // sells shares, the biggest holding first, until there's enough
  while (G->cash < amount) {
    int b = -1;
    for (int i = 0; i < SG_N; i++) if (G->hold[i].qty > 0 && (b < 0 || G->hold[i].qty * sg_price(i) > G->hold[b].qty * sg_price(b))) b = i;
    if (b < 0) break;
    SPos *h = &G->hold[b];
    double p = sg_price(b);
    G->cash += h->qty * p; G->st.realised += (p - h->cost) * h->qty;
    log_it(h->qty * p, "Forced sale of \1%s %s\1 at %s", Q(h->qty), sg_co[b].t, M(p, 2));
    h->qty = h->cost = 0;
  }
}
static void cover_all(void) { int o[SG_N], n = shorted(o); for (int k = 0; k < n; k++) sg_trade(o[k], G->sh[o[k]].qty, T_COVER, true); }
static void collect(void) {
  char b[174];
  cover_all(); raise_cash(1e300);
  double taken = G->cash < G->debt ? G->cash : G->debt, left = G->debt - taken;
  G->cash -= taken; G->debt = 0; G->debtAge = 0;
  snprintf(b, sizeof b, "The loan shark collects. Everything you owned was sold%s. %s", left > 0 ? " and he still says you owe him" : "", G->cash < 500 ? "He leaves you $500 to start again." : "");
  add_news(b, 0, N_BUST, -1);
  if (G->cash < 500) G->cash = 500;
  log_it(-taken, "\1Loan shark\1 collects");
  toast("The loan shark collected", K_DOWN, "Your holdings were sold to pay him.");
  if (!in_prison) sg_sound(SND_ALARM);
}
double sg_max(int i, int how) {
  double p = sg_price(i), c = sg_collateral();
  switch (how) {
    case T_BUY: return G->cash > 0 ? floor(G->cash / p) : 0;
    case T_CALL: case T_PUT: return G->cash > 0 ? floor(G->cash / (p * SG_PREMIUM)) : 0;
    case T_SHORT: return c > 0 ? floor(c / p) : 0;
    case T_COVER: return G->sh[i].qty;
    default: return G->hold[i].qty;
  }
}
bool sg_trade(int i, double qty, int how, bool quiet) {
  const Company *c = &sg_co[i];
  double p = sg_price(i), total;
  char a[96], b[96], w[16];
  qty = floor(qty);
  if (!(qty > 0)) return false;
  total = qty * p;
  SPos *h = &G->hold[i], *sh = &G->sh[i];
  if (how == T_BUY) {
    if (total > G->cash + 1e-6) return false;
    G->cash -= total; h->cost = (h->cost * h->qty + total) / (h->qty + qty); h->qty += qty;
    sprintf(a, "Bought %s %s at %s", Q(qty), c->t, M(p, 2)); toast(a, K_UP, M(total, 2));
    log_it(-total, "Bought \1%s %s\1 at %s", Q(qty), c->t, M(p, 2));
  } else if (how == T_SELL) {
    if (qty > h->qty) return false;
    double gain = (p - h->cost) * qty;
    G->cash += total; h->qty -= qty; G->st.realised += gain; year_trade(gain, c->t);
    if (h->qty == 0) h->cost = 0;
    sprintf(a, "Sold %s %s at %s", Q(qty), c->t, M(p, 2)); sprintf(b, "%s %s", gain >= 0 ? "Profit" : "Loss", M(gain, 2)); toast(a, gain >= 0 ? K_UP : K_DOWN, b);
    log_it(total, "Sold \1%s %s\1 at %s (%s%s)", Q(qty), c->t, M(p, 2), sgn(gain), M(gain, 2));
  } else if (how == T_SHORT) {
    if (total > sg_collateral() + 1e-6) return false;
    if (!sh->qty) G->when[i] = ++G->shorts;
    sh->cost = (sh->cost * sh->qty + total) / (sh->qty + qty); sh->qty += qty;
    sprintf(a, "Shorted %s %s at %s", Q(qty), c->t, M(p, 2)); toast(a, K_DOWN, "You profit if it falls");
    log_it(0, "Shorted \1%s %s\1 at %s", Q(qty), c->t, M(p, 2));
  } else if (how == T_CALL || how == T_PUT) {
    double prem = qty * p * SG_PREMIUM;
    const char *k = how == T_CALL ? "call" : "put";
    if (!sg_unlocked(100000) || prem > G->cash + 1e-6 || G->nopt == SG_OPT) return false;
    G->cash -= prem;
    G->opt[G->nopt++] = (SOpt){i, how == T_PUT, G->day + SG_OPT_DAYS, qty, p, prem};
    sprintf(a, "Bought a %s on %s %s", k, Q(qty), c->t); sprintf(b, "Strike %s · expires in %d days · premium %s", M(p, 2), SG_OPT_DAYS, M(prem, 2)); toast(a, K_GOLD, b);
    log_it(-prem, "%s on \1%s %s\1 at %s", how == T_CALL ? "Call" : "Put", Q(qty), c->t, M(p, 2));
  } else {
    if (qty > sh->qty) return false;
    double gain = (sh->cost - p) * qty;
    G->cash += gain; sh->qty -= qty; G->st.realised += gain; sprintf(w, "short %s", c->t); year_trade(gain, w);
    if (sh->qty == 0) sh->cost = 0;
    sprintf(a, "Covered %s %s at %s", Q(qty), c->t, M(p, 2)); sprintf(b, "%s %s", gain >= 0 ? "Profit" : "Loss", M(gain, 2)); if (!quiet) toast(a, gain >= 0 ? K_UP : K_DOWN, b);
    log_it(gain, "Covered \1%s %s\1 at %s (%s%s)", Q(qty), c->t, M(p, 2), sgn(gain), M(gain, 2));
  }
  G->st.trades++;
  if (how == T_BUY || how == T_SHORT) G->year.bought++;
  if (!quiet) sg_sound(how == T_BUY || how == T_COVER ? SND_BUY : SND_SELL);
  return true;
}
static void margin_calls(void) {
  int o[SG_N], n = shorted(o);
  for (int k = 0; k < n; k++) {
    const int i = o[k];
    double p = sg_price(i), loss = (p - G->sh[i].cost) * G->sh[i].qty;
    if (p > G->sh[i].cost * 1.5 || loss > G->cash * 0.9) {
      char a[64], b[40];
      sprintf(a, "Margin call: your short on %s was closed", sg_co[i].t); sprintf(b, "Loss %s", M(loss, 2));
      toast(a, K_DOWN, b);
      sg_trade(i, G->sh[i].qty, T_COVER, true);
    }
  }
}
static void loan_day(void) {
  if (G->debt <= 0) { G->debtAge = 0; return; }
  if (++G->debtAge % 5 == 0) { double in = G->debt * 0.02; G->debt += in; log_it(-in, "\1Loan shark\1 interest"); }
  if (G->debtAge > 126 || sg_worth() < 0 || G->debt > (G->cash + sg_holdings() + short_pl()) * 0.95) collect();
}
static void settle_options(void) {
  int k = 0;
  for (int i = 0; i < G->nopt; i++) {
    SOpt *o = &G->opt[i];
    if (o->expiry > G->day) { G->opt[k++] = *o; continue; }
    double pay = sg_opt_value(o), gain = pay - o->premium;
    char a[64], b[48], w[16];
    G->cash += pay; G->st.realised += gain;
    sprintf(w, "%s on %s", o->put ? "put" : "call", sg_co[o->i].t); year_trade(gain, w);
    log_it(pay, "%s on \1%s %s\1 expired", o->put ? "Put" : "Call", Q(o->qty), sg_co[o->i].t);
    sprintf(a, "%s on %s expired", o->put ? "Put" : "Call", sg_co[o->i].t); if (pay > 0) sprintf(b, "Paid out %s", M(pay, 2)); else strcpy(b, "Worthless");
    toast(a, gain >= 0 ? K_UP : K_DOWN, b);
  }
  G->nopt = k;
}
static void report(bool final) {
  SReport *r = &sg_rep_year;
  int days = G->day - G->year.startDay, n = sg_len(), cnt = 0;
  double sum = 0;
  r->final = final; r->worth = sg_worth(); r->ret = r->worth / G->year.start - 1;
  if (n > days) for (int i = 0; i < SG_N; i++) { sum += sg_close(i, n - 1) / sg_close(i, n - 1 - days) - 1; cnt++; }
  r->mkt = cnt ? sum / cnt : 0;
  if (final) strcpy(r->title, "Final score"); else sprintf(r->title, "Year %d report", (G->day - 1) / 252 + 1);
  r->fromDay = G->year.startDay; r->toDay = G->day - 1;
  r->trades = G->year.ntrades + G->year.bought; r->ntrades = G->year.ntrades; r->div = G->year.div; r->fines = G->year.fines; r->best = G->year.best; r->worst = G->year.worst;
  if (!final) new_year(r->worth, G->day);
  sg_events |= final ? E_FINAL : E_YEAR;
  sg_sound(SND_WIN);
}
void sg_final(void) { report(true); }
static void check_goals(double w) {
  for (int k = 0; k < SG_GOALS; k++) if (w >= sg_goal[k].amt && !(G->goals >> k & 1)) {
    char a[64], b[64];
    G->goals |= 1u << k;
    sprintf(a, "Milestone: %s", sg_goal[k].name);
    if (sg_goal[k].unlock) sprintf(b, "%s!", sg_goal[k].unlock); else sprintf(b, "Net worth passed %s", M(sg_goal[k].amt, 0));
    toast(a, K_GOLD, b);
    if (!in_prison) sg_sound(SND_WIN);
  }
}
void sg_close_day(void) {
  if (G->day % SG_TICK == 0) {
    G->tickWorth = sg_worth_at(sg_len() - 1);
    if (!G->tickWorth) G->tickWorth = SG_START;
    for (int i = 0; i < SG_N; i++) {
      uint32_t was = cents(sg_price(i)), c = cents(G->targets[i]);
      if (!c) c = 1;
      if (c != was) G->s[i].prev = was / 100.0;
      G->block[i][block_of(G->day) % SG_BLOCKS] = c;
    }
  }
  G->day++;
  margin_calls(); loan_day(); settle_options();
  double w = sg_worth();
  G->worthHist[(G->day - 1 + SG_YEAR) % SG_HIST] = (w < 0 ? -1.0 : 1.0) * cents64(fabs(w)) / 100;
  if (w > G->st.best) G->st.best = w;
  check_goals(w);
  if (in_prison) return;
  if (G->daily[0] && G->day >= SG_YEAR && !G->done) { G->done = true; report(true); }
  else if (!G->daily[0] && G->day % 252 == 0) report(false);
}

// ---------- the back room ----------
static double round10(double v) { return floor(v / 10 + .5) * 10; }
static double disc(void) { return sg_unlocked(50000) ? 0.5 : 1; }
static double at_least(double a, double v) { return v > a ? v : a; }
double sg_tip_price(void) { return at_least(250, round10(sg_worth() * 0.03 * disc())); }
double sg_pump_price(void) { return at_least(500, round10(sg_worth() * 0.05 * disc())); }
double sg_bribe_price(void) { return at_least(1000, round10(sg_worth() * 0.1)); }
double sg_tip_risk(void) { double r = 0.05 + G->heat * 0.07; return r < 0.6 ? r : 0.6; }
double sg_loan_max(void) { return at_least(0, floor(at_least(1000, (sg_worth() + G->debt) * 2) - G->debt + .5)); }
bool sg_pumping(void) { for (int i = 0; i < G->npend; i++) if (G->pend[i].type == P_PUMP) return true; return false; }
static int update_after(int d) { return (d + SG_TICK - 1) / SG_TICK * SG_TICK; }
int sg_next_move(void) { return update_after(G->day); }
double sg_secs(int T) { double s = (T - G->day + 1 - sg_frac) * SG_DAY_SECS; return s > 0 ? s : 0; }
static int lead_update(void) { return update_after(G->day + SG_LEAD); }
static int in_secs(int T) { int s = (int)floor(sg_secs(T) / 5 + .5) * 5; return s ? s : 5; }
static int report_update(int i) {
  for (int T = update_after(G->day + 1); T < G->day + SG_EARN + SG_TICK * 2; T += SG_TICK) if ((T + earn_at(i)) % SG_EARN < SG_TICK) return T;
  return 1 << 30;
}
int sg_days_to_report(int i) { return posmod(SG_EARN - (G->day + earn_at(i)) % SG_EARN, SG_EARN); }
static void prison(void);
static void bust(double fine, const char *why) {      // caught: a fine, the heat resets, and the third conviction is prison
  char a[174], b[64];
  raise_cash(fine);
  if (fine > G->cash) fine = G->cash;
  G->cash -= fine; G->heat = 0; G->busts++; G->year.fines += fine;
  int l = snprintf(a, sizeof a, "%s Fined %s. ", why, M(fine, 0));
  if (G->busts >= 3) strcpy(a + l, "Third conviction: prison."); else sprintf(a + l, "Conviction %d of 3.", G->busts);
  add_news(a, 0, N_BUST, -1); log_it(-fine, "\1Fine");
  sprintf(b, "Fined %s · conviction %d of 3", M(fine, 0), G->busts); toast("Caught!", K_DOWN, b);
  sg_sound(SND_ALARM);
  if (G->busts >= 3) prison();
}
static SPend *pending(int day, int type, int i, double size, bool tip) {
  if (G->npend == SG_PEND) G->npend--;
  SPend *v = &G->pend[G->npend++];
  memset(v, 0, sizeof *v);
  v->day = day; v->type = type; v->i = i; v->size = size; v->tip = tip;
  return v;
}
bool sg_buy_tip(int *stock, int *dir) {
  double cost = sg_tip_price(), risk = sg_tip_risk();
  if (G->cash < cost) return false;
  G->cash -= cost; G->heat++; log_it(-cost, "Bought \1insider info");
  *stock = -1; *dir = 0;
  if (sg_random() < risk) { bust(at_least(cost * 2, floor(G->cash * 0.3 + .5)), "Regulators catch you insider trading."); return false; }
  double r = sg_random();
  char text[174], small[174];
  int lands = -1, open[SG_N], n = 0;
  for (int i = 0; i < SG_N; i++) if (!sg_locked(i)) open[n++] = i;
  if (r < 0.6) {                                      // something about to happen to one company
    int i = open[(int)floor(sg_random() * n)];
    bool good = sg_random() < 0.7;
    double size = (0.08 + sg_random() * (0.22 - 0.08)) * (good ? 1 : -1);
    const char *what = good ? pick_from(4, L("will announce a huge contract", "is about to be taken over", "will unveil a surprise product", "will report record sales"), false) : pick_from(3, L("is about to be hit by a scandal", "will recall its main product", "is about to lose its biggest customer"), false);
    lands = lead_update(); *dir = good ? 1 : -1; *stock = i;
    SPend *v = pending(lands, P_STOCK, i, size, true);
    fill(v->text, sizeof v->text, pick_from(8, good ? GOOD : BAD, false), sg_co[i].n);
    int by = (int)floor(fabs(size) * 100 + .5);
    snprintf(text, sizeof text, "Tip: %s %s in about %d seconds (%s about %d%%).", sg_co[i].n, what, in_secs(lands), good ? "up" : "down", by);
    snprintf(small, sizeof small, "%s %s (%s about %d%%).", sg_co[i].n, what, good ? "up" : "down", by);
  } else if (r < 0.88) {                              // how the next report will go
    int b = 0;
    lands = 1 << 30;
    for (int i = 0; i < SG_N; i++) if (sg_co[i].s != S_CRYPTO && !sg_locked(i)) { int T = report_update(i); if (T >= G->day + SG_LEAD && T < lands) { lands = T; b = i; } }
    bool beat = beat_of(b, lands);
    *dir = beat ? 1 : -1; *stock = b;
    snprintf(text, sizeof text, "Tip: %s will %s expectations when it reports, in about %d seconds.", sg_co[b].n, beat ? "beat" : "miss", in_secs(lands));
    snprintf(small, sizeof small, "%s will %s expectations when it reports.", sg_co[b].n, beat ? "beat" : "miss");
  } else if (!G->crashIn && !G->daily[0] && sg_random() < 0.5) {
    lands = lead_update(); pending(lands, P_CRASH, 0, 0, false);
    snprintf(text, sizeof text, "Tip: a crash is coming in about %d seconds. Get out of the market before then.", in_secs(lands));
    strcpy(small, "a crash is coming. Get out of the market before then.");
  } else {
    int b = open[0];
    for (int k = 1; k < n; k++) if (G->s[open[k]].mom > G->s[b].mom) b = open[k];
    *stock = b;
    snprintf(text, sizeof text, "Tip: nothing big is brewing. The strongest momentum right now is in %s.", sg_co[b].n); strcpy(small, text + 5);
  }
  add_news(text, 0, N_TIP, *stock);
  sg_toast("Tip received", K_GOLD, small, lands, -1);
  sg_sound(SND_BUY);
  return true;
}
bool sg_pump(int i) {
  double cost = sg_pump_price(), risk = sg_tip_risk() + 0.05, total = 0;
  if (risk > 0.7) risk = 0.7;
  if (i < 0 || sg_pumping() || G->cash < cost) return false;
  const Company *c = &sg_co[i];
  char b[174];
  G->cash -= cost; G->heat += 2; log_it(-cost, "Paid for a \1pump on %s", c->t);
  if (sg_random() < risk) { bust(at_least(cost * 2, floor(G->cash * 0.35 + .5)), "Regulators trace the fake rumours back to you."); return false; }
  static const char *const say[3] = {"Wild rumours: {n} is about to be bought out", "{n} shares surge as the buyout talk spreads", "Everyone is piling into {n}"};
  int T0 = lead_update();
  for (int d = 0; d < 3; d++) { double size = 0.07 + sg_random() * (0.13 - 0.07); total += size; SPend *v = pending(T0 + d * SG_TICK, P_PUMP, i, size, d == 0); fill(v->text, sizeof v->text, say[d], c->n); }
  SPend *v = pending(T0 + 3 * SG_TICK, P_DUMP, i, -total * 1.25, false);
  snprintf(v->text, sizeof v->text, "The rumours about %s were fake. Shares collapse.", c->n);
  snprintf(b, sizeof b, "Your pump on %s starts in about %d seconds, climbs for three market updates and collapses on the fourth. Be out before then.", c->n, in_secs(T0));
  add_news(b, 0, N_TIP, i);
  snprintf(b, sizeof b, "%s climbs for three updates, then collapses. Sell before it does.", c->t);
  sg_toast("The pump is on", K_GOLD, b, T0 + 3 * SG_TICK, T0);
  return true;
}
void sg_borrow(double frac) {
  double amt = at_least(1000, floor((sg_worth() + G->debt) * frac / 100 + .5) * 100), most = sg_loan_max();
  char a[48];
  if (amt > most) amt = most;
  if (amt < 500) return;
  G->debt += amt; G->cash += amt;
  if (!G->debtAge) G->debtAge = 1;
  log_it(amt, "\1Loan shark\1 loan"); sprintf(a, "Borrowed %s", M(amt, 0)); toast(a, K_GOLD, "2% a week. Pay him back within six months.");
}
void sg_repay(void) {
  double amt = G->cash < G->debt ? G->cash : G->debt;
  char a[48], b[48];
  if (amt <= 0) return;
  G->cash -= amt; G->debt -= amt;
  if (G->debt < 1) { G->debt = 0; G->debtAge = 0; }
  log_it(-amt, "\1Loan shark\1 repaid"); sprintf(a, "Repaid %s", M(amt, 0));
  if (G->debt > 0) sprintf(b, "%s still owed", M(G->debt, 0)); else strcpy(b, "Debt cleared");
  toast(a, K_UP, b);
}
void sg_bribe(void) {
  double cost = sg_bribe_price();
  if (G->cash < cost || !G->heat) return;
  G->cash -= cost; log_it(-cost, "\1Bribed\1 the regulator");
  if (sg_random() < 0.2) { bust(at_least(cost * 4, floor(G->cash * 0.5 + .5)), "The bribe leaks."); return; }
  G->heat = 0;
  add_news("The investigation into your trades is quietly dropped.", 0, N_TIP, -1); toast("The heat is off", K_GOLD, "Your file has been closed.");
}
static void prison(void) {
  sg_prison_in = sg_worth();
  cover_all();
  if (G->debt > 0) collect();
  if (G->daily[0]) {
    G->done = true; G->busts = G->heat = 0;
    add_news("Three convictions. The challenge ends in handcuffs.", 0, N_BUST, -1);
    report(true);
    return;
  }
  in_prison = true;
  for (int d = 0; d < 252; d++) { sg_close_day(); sg_start_day(); }
  in_prison = false;
  G->busts = G->heat = G->npend = 0;
  sg_prison_out = sg_worth();
  new_year(sg_prison_out, G->day);
  add_news("You are released after a year in prison. Your record is clean, for now.", 0, N_BUST, -1);
  sg_events |= E_PRISON;
}
