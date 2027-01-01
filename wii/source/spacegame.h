// Space Strike's rules, as on the website: a hundred levels of formations that dive, and a boss on every 4th, 7th and 10th.
// Everything is measured on the website's 960 x 720 field. With one ship it's the website's game exactly; up to four can fly on a Wii.
#pragma once
#include <stdbool.h>
#define SP_W 960.0
#define SP_H 720.0
#define SP_LEVELS 100
#define SP_TYPES 30
#define SP_SHAPES 20
enum { SP_RELAXED, SP_NORMAL, SP_ARCADE };
enum { SP_PLAYING, SP_CLEAR, SP_OVER };
enum { SP_SHOOT, SP_ESHOOT, SP_KILL, SP_BIGKILL, SP_HIT, SP_POWER, SP_LEVEL };                // sounds
enum { PU_POWER, PU_SHIELD, PU_LIFE };
enum { EN_WAIT, EN_ENTER, EN_FORM, EN_DIVE, EN_RETURN };

typedef struct { int world, cols, rows, ntypes, types[4]; const char *name; double speed, dive, bullet; unsigned bg[2]; int boss; } SpLevel;
typedef struct { int hp, r, score; unsigned color, bullet; int shape; bool spread, big, straight; double fmin, fmax, drop, weave, scale; } SpType;
typedef struct { const char *name; unsigned accent, top, mid, low, core, glow, ring; } SpWorld;
extern SpLevel sp_level[SP_LEVELS];
extern SpType sp_type[SP_TYPES];
extern const SpWorld sp_world[10];
extern const int sp_lives[3];

typedef struct { double x, y; } SpPt;
typedef struct { int type, hp, state; bool alive; double x, y, fx, fy, t, dur, delay, angle, phase, fire, speed, rett, flash; SpPt p[3]; } SpEnemy;
typedef struct { double x, y, vx, vy, life; unsigned c; } SpShot;
typedef struct { double x, y, t, life; int type; } SpPower;
typedef struct { double x, y, cd, invuln, respawn; int power; bool shield, dead, on; } SpShip;
typedef struct { double ax, ay; bool fire, aim; double tx, ty; } SpKeys;                       // where a player steers: a direction, or (aim) a spot to fly to
typedef struct {
  int state, level, diff, lives, n, score, shots, hits, kills;
  double time, phase, dive, clear_in, over_in;
  bool done;
  SpShip ship[4];
  SpEnemy en[36]; int nen;
  SpShot b[192], e[512]; int nb, ne;
  SpPower pu[40]; int npu;
  struct { bool on; double x, y, hp, max, dir, fire, phase, flash, entering; } boss;
} SpGame;

extern double (*sp_random)(void);
extern void (*sp_sound)(int);
extern void (*sp_boom)(double x, double y, unsigned c, int n, double power);
extern void (*sp_shake)(double);
void sp_init(void);                                            // once, before anything else
void sp_run(SpGame *g, int level, int diff, int ships);        // a new run: a full set of ships, no points
void sp_start(SpGame *g, int level);                           // the next level of it
void sp_step(SpGame *g, double dt, const SpKeys keys[4]);
