// The Stocks Game's market, money and back room, as the website's: the same companies, the same news, and in the daily
// challenge the very same year for everyone. Plain C: also built on a PC and run beside the website's own code to check that.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { SG_N = 14, SG_SECTORS = 7, SG_TICK = 15, SG_EARN = 126, SG_YEAR = 252, SG_HIST = 1300, SG_BLOCKS = 92, SG_NEWS = 60, SG_LOG = 40, SG_PEND = 24, SG_OPT = 40, SG_OPT_DAYS = 30, SG_LEAD = 9, SG_GOALS = 8 };
#define SG_START 10000.0
#define SG_DAY_SECS 1.6
#define SG_PREMIUM 0.05
enum { S_TECH, S_ENERGY, S_FINANCE, S_RETAIL, S_HEALTH, S_FUN, S_CRYPTO };
enum { N_INFO, N_RUMOUR, N_EARN, N_STOCK, N_MKT, N_SECT, N_TIP, N_BUST };
enum { P_STOCK, P_CRASH, P_PUMP, P_DUMP };
enum { T_BUY, T_SELL, T_SHORT, T_COVER, T_CALL, T_PUT };
enum { K_PLAIN, K_UP, K_DOWN, K_GOLD };                         // a message's colour
enum { SND_BUY, SND_SELL, SND_NEWS, SND_ALARM, SND_WIN };
enum { E_YEAR = 1, E_FINAL = 2, E_PRISON = 4 };                 // things to show the player

typedef struct { const char *t, *n; int s; double p, vol, drift, div, unlock; } Company;
typedef struct { double amt; const char *name, *desc, *unlock; } Goal;
typedef struct { float fx; int day; int8_t kind, stock; char h[174]; } SNews;      // stock: -1 none
typedef struct { double amt; int day; char h[68]; } SLog;                          // \1 switches the bright letters on and off
typedef struct { int day; int8_t type, i; bool tip; double size; char text[92]; } SPend;
typedef struct { int8_t i; bool put; int expiry; double qty, strike, premium; } SOpt;
typedef struct { double qty, cost; } SPos;
typedef struct { double gain; char what[16]; } STrade;
typedef struct {
  uint32_t v;
  int day, opened, crashIn, heat, debtAge, busts;
  bool intro, done, paused;
  char daily[12];                                               // the date, in the daily challenge
  double cash, debt, mkt, sect[SG_SECTORS], tickWorth;
  struct { double shock, mom, prev; int beat; } s[SG_N];        // prev: before its last move. beat: the next report, -1 not decided
  uint32_t block[SG_N][SG_BLOCKS];                              // closing prices in cents; they only change every 15 days
  double worthHist[SG_HIST];
  double targets[SG_N];
  SPos hold[SG_N], sh[SG_N];
  int shorts, when[SG_N];                                       // which short was opened first: they're gone through in that order
  int npend, nopt, nnews, nlog;
  SPend pend[SG_PEND];
  SOpt opt[SG_OPT];
  SNews news[SG_NEWS];                                          // the newest first
  SLog log[SG_LOG];
  struct { int trades; double realised, dividends, best; } st;
  uint32_t goals;
  struct { double start, div, fines; int startDay, bought, ntrades; STrade best, worst; } year;
} SGame;
typedef struct { bool final; char title[24]; int fromDay, toDay; double worth, ret, mkt, div, fines; int trades, ntrades; STrade best, worst; } SReport;

extern const Company sg_co[SG_N];
extern const char *const sg_sector[SG_SECTORS];
extern const Goal sg_goal[SG_GOALS];
extern SGame *SG;
extern double sg_rep;                                           // the best net worth ever, in any game: it unlocks things
extern double sg_frac;                                          // how much of today has gone
extern int sg_events;                                           // E_...: the player has read them when they're cleared
extern SReport sg_rep_year;
extern double sg_prison_in, sg_prison_out;
extern double (*sg_random)(void);                               // 0 to 1, for everything that isn't the daily's own market
extern void (*sg_toast)(const char *text, int kind, const char *small, int until, int climb);      // until: the day it's about, -1 none
extern void (*sg_sound)(int);

void   sg_new(SGame *g, const char *daily);                     // daily: "2026-12-31", or NULL for the career
void   sg_start_day(void);                                      // after loading, and after every sg_close_day
void   sg_close_day(void);
void   sg_final(void);                                         // the daily's final score again, for one that's been played
double sg_price(int i);
double sg_prev(int i);
int    sg_len(void);                                            // how many days of history there are
double sg_close(int i, int k);                                  // k: 0 the oldest, sg_len() - 1 the last
double sg_worth_at(int k);
double sg_worth(void), sg_holdings(void), sg_collateral(void), sg_opt_value(const SOpt *o);
bool   sg_unlocked(double amt), sg_locked(int i);
bool   sg_trade(int i, double qty, int how, bool quiet);
double sg_max(int i, int how);
double sg_tip_price(void), sg_pump_price(void), sg_bribe_price(void), sg_tip_risk(void), sg_loan_max(void);
bool   sg_pumping(void);
bool   sg_buy_tip(int *stock, int *dir);                        // true: show this stock, ready to buy (1) or sell (-1); dir 0: just look
bool   sg_pump(int i);
void   sg_borrow(double frac), sg_repay(void), sg_bribe(void);
int    sg_next_move(void);                                      // the day of the market's next update
double sg_secs(int day);                                        // how long until that day's prices are out
int    sg_days_to_report(int i);
void   sg_date(int day, char *out, bool year);                  // "5 Jan 2026"
void   sg_money(char *out, double v, int decimals);             // "$1,234.56"
void   sg_money_short(char *out, double v);
void   sg_pct(char *out, double v, bool sign);
void   sg_num(char *out, double v);                             // "1,234"
