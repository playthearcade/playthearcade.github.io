// Cube Tower Defense's rules, the website's sums: the road, the cubes, the squad, what they fire, waves and coins. cube.c draws it and talks to other players.
#pragma once
#include "cubedata.h"
#include <stdbool.h>

#define CU_FW 64
#define CU_FH 36
#define CU_PW 3.6
#define CU_PATH 10
#define CU_UNITS 160
#define CU_CUBES 320
#define CU_BOMBS 200
#define CU_SHOTS 200
#define CU_TANKS 64
#define CU_OBST 100
#define CU_FARMS 3
#define CU_QUEUE 600
enum { CUBE_RED, CUBE_GREEN, CUBE_PURPLE, CUBE_KING };
typedef struct { double hp, speed; int dmg, xp; double size; unsigned color; bool brows, king; } CubeKind;
extern const CubeKind cu_cubes[4];
extern const double cu_path[CU_PATH][2];
extern double cu_base_d;                          // how far along the road the gate is

typedef struct { int kind, id, uid; double d, hp, max, speed, phase, slow, slowK, summon, s, x, z, ry; } CuCube;
typedef struct { int kind, body, id, kills, spent, lvl, skin, earned; char path, o; CuT T; double x, z, cd, kick, aim, spin, spinV; } CuUnit;     // path: 0, 'A' or 'B'. o: whose, in co-op ('h', 'g')
typedef struct { int unit, owner; CuT T; } CuSrc;  // what was fired by: the unit's id while it's there, or how it was
typedef struct { double x, y, z, fx, fy, fz, tx, ty, tz, t, dur; CuSrc src; } CuBomb;
typedef struct { bool rocket; double x, y, z, fx, fy, fz, lx, ly, lz, t, dur, dx, dy, dz; int target; CuSrc src; } CuShot;
typedef struct { CuSrc src; double d, hp, cd, hitCd, speed, x, z, ry, aim; } CuTank;
enum { CUM_SOLO, CUM_COOP, CUM_VS };
typedef struct {
  bool play, over, inWave, autoWave, guest;       // play: a game, not the march behind the menu. guest: in co-op, the other screen runs the cubes
  int mode, seed;
  int coins, gc, wave, kills, runCoins;           // gc: the guest's coins, on the host
  double hp, runTime, hpMul, spawnT, autoT;
  int nq, units, cubes, bombs, shots, tanks, nobst, ids, cube_ids, uids;
  unsigned char q[CU_QUEUE];
  CuUnit unit[CU_UNITS]; CuCube cube[CU_CUBES]; CuBomb bomb[CU_BOMBS]; CuShot shot[CU_SHOTS]; CuTank tank[CU_TANKS];
  struct { double x, z, r; } obst[CU_OBST];
  struct { int kills, xp, waves, towers, best; } stats;
} CuGame;
extern CuGame CG;

// what the scene does about things: pictures and sounds roll their own dice
extern double (*cu_random)(void);
extern void (*cu_sound)(const char *name);
enum { CUX_FLASH, CUX_BURST, CUX_PUFF, CUX_TRACER, CUX_FROST, CUX_FIRE, CUX_BOOM, CUX_TRAIL, CUX_HURT, CUX_PELLETS };
extern void (*cu_fx)(int what, const double a[3], const double b[3], double size, unsigned color);
enum { CUE_WAVE, CUE_CLEARED, CUE_KING, CUE_OVER, CUE_COINS, CUE_LEVEL };
extern void (*cu_event)(int what, int n, int farm, double x, double z);

void cu_reset(void);                              // keeps mode, seed, autoWave, guest and the trees
void cu_step(double dt, double real);             // a game's frame
void cu_demo(double dt);                          // the march behind the menu
void cu_demo_squad(void);
double cu_path_dist(double x, double z);
void cu_pos(double d, double *x, double *z, double *dx, double *dz);
bool cu_can_place(int kind, double x, double z);  // kind: what's in hand, or -1
int  cu_farms(char o);
CuUnit *cu_make(int kind, double x, double z);
CuUnit *cu_unit(int id);
CuUnit *cu_place(int kind, double x, double z);   // pays for it
int  cu_refund(const CuUnit *u);
void cu_remove(CuUnit *u);
void cu_apply_upgrade(CuUnit *u, char path);      // no paying
bool cu_upgradable(const CuUnit *u, char path);
CuCube *cu_spawn(int kind, double mul);
void cu_drop(CuCube *c);                          // takes it away
void cu_start_wave(void);
void cu_muzzle_at(const CuUnit *u, double out[3]);
int  cu_level(int xp);
int  cu_level_xp(int level);
