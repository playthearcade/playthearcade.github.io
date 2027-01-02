// Snake Rush's rules: a line-by-line match of the website's, down to the order it draws its random numbers in, so the same
// day gives the same challenge on both. Plain C: also built on a PC to check it against the website's own code.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SK_MAX 6                // snakes on one board
#define SK_CELLS 660            // the biggest board, 30 x 22
#define SK_LEN 4096             // in Peaceful a snake can lie on top of itself
#define SK_FRUIT 24
enum { R_WRAP = 1, R_WALLS = 2, R_PORTAL = 4, R_POISON = 8, R_REVERSE = 16, R_SPEEDUP = 32, R_GHOST = 64, R_FOG = 128, R_MOVING = 256, R_MIRROR = 512, R_GOLD = 1024, R_ROCKS = 2048 };
#define SK_RULES 12
enum { SM_SOLO, SM_SURVIVAL, SM_SCORE };
enum { SE_EAT, SE_GOLD, SE_PORTAL, SE_POISON, SE_FLIP, SE_DIE, SE_SPAWN, SE_WALL };
enum { SD_NONE, SD_WALL, SD_SELF, SD_SNAKE, SD_HEAD, SD_POISON };
extern const int8_t sk_dx[4], sk_dy[4];            // up, right, down, left

typedef struct { char t; uint8_t p; int16_t c; int exp, life; } SkFruit;          // t: a fruit, o portal (p: which pair), p poison, g gold
typedef struct { uint8_t t; int8_t s; int16_t c; } SkEvent;
typedef struct {
  char name[20], uid[16];
  int skin, skill;
  bool bot, alive, left;
  uint16_t body[SK_LEN], prev[SK_LEN];             // the head first
  int len, plen;
  uint8_t dir, q[4], nq, kill, portal;
  int next, score, grow, eaten, die_order, respawn_at, dead_tick;
} Snake;
typedef struct {
  int w, h, n, rules, fruit_n, match;
  double ms, t, limit, gold_rate;
  uint32_t rng;
  int tick, deaths;
  Snake s[SK_MAX]; int ns;
  SkFruit f[SK_FRUIT]; int nf;
  uint16_t wall[SK_CELLS]; int nwall;
  uint8_t solid[SK_CELLS];                         // 1 a wall, 2 a rock
  bool over, won, time_up;
  SkEvent ev[64]; int nev;
} SnakeSim;
typedef struct { const char *name; int skin; bool bot; int skill; const char *uid; } SkPlayer;
typedef struct { int w, h, rules, fruit_n; double ms; uint32_t seed; int time, match; double gold_rate; } SkSetup;

void sk_make(SnakeSim *S, const SkSetup *o, const SkPlayer *p, int n);
void sk_step(SnakeSim *S);
void sk_turn(SnakeSim *S, int i, int d);
int  sk_rank(const SnakeSim *S, int *out);          // who's winning, best first; returns how many

typedef struct { const char *name, *about; int rules; uint8_t size, speed, fruit, time; uint8_t goal[3]; double gold_rate; } SkDaily;
extern const SkDaily sk_daily[20];
int sk_daily_index(int y, int m, int d);           // m: 0 to 11
uint32_t sk_day_seed(int y, int m, int d);
