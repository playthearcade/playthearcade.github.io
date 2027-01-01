// Sproutling's rules, as on the website: the sixty levels, made from the same numbers, and everything that moves in them.
// Courses from the website's gallery play the same here, to the sixtieth of a second, so the best times can be compared.
#pragma once
#include <stdbool.h>
#define SR_T 16
#define SR_R 14
#define SR_LH 224
#define SR_NW 15
#define SR_NL 60
#define SR_MAXW 420
enum { SEG_FLAT, SEG_GAP, SEG_STEP, SEG_BLOCKS, SEG_STAIRS, SEG_PILLARS, SEG_PLATS, SEG_COINS, SEG_SPIKES, SEG_TURRET, SEG_LIFT, SEG_SPRING, SEG_ICICLES, SEG_N };
enum { EN_BLOB, EN_BEETLE, EN_SPIKY, EN_BAT, EN_HOPPER, EN_SHOOTER, EN_EMBER, EN_ICICLE, EN_SHELL, EN_BOSS, EN_CP, EN_PLATH, EN_PLATV };
enum { IN_COIN = 1, IN_POW, IN_LIFE, IN_MULTI };
enum { IT_BERRY, IT_FRUIT, IT_LIFE };
enum { BO_INTRO, BO_WALK, BO_JUMP, BO_SHOOT };
typedef unsigned char u8_;

typedef struct {
  const char *name, *boss, *levels[4];
  int npool; u8_ pool[8];
  int nsegs; struct { u8_ k; double w; } segs[14];                // the website's order matters
  bool ice, lava; double grav;
  unsigned sky[6], dirt[3], top[3], brick[3], bosscol[3], ecol[6], shot;
  int namb, ambc; char amb; unsigned ambcol[4];
  struct { const char *scale, *lead; int root, bpm, prog[4]; unsigned seed; } music;
} SrWorld;
extern const SrWorld sr_world[SR_NW];

typedef struct { u8_ type; short tx, ty; } SrSpawn;
typedef struct { short x, y, k; } SrDeco;
typedef struct { bool v; double x, y, a, b; int dir, wait; double dx, dy; } SrPlat;      // a, b: where it turns round
typedef struct {
  u8_ type; bool smart, active, dead, remove, ground, hidden, fall;
  short id; int dir, t, squash, kick, wake, grace, wait, mouth, shake, st, st_t, hp, inv;
  double x, y, w, h, vx, vy, sp, y0;
} SrEnt;
typedef struct { u8_ type; bool dead; double x, y, vx, vy; int emerge; short tx, ty; } SrItem;
typedef struct { double x, y, w, h, vx, vy, g; int t; bool seed, dead; } SrShot;
typedef struct { short tx, ty; int t; bool spring; } SrBump;
typedef struct { double x, y; char s[8]; int t; } SrPop;
typedef struct {
  double x, y, w, h, vx, vy, anim; int face, inv, dead_t, grow_t, grow_from, jbuf, coyote, chain, power, gtile, throw_t, plat;
  bool ground, dead, spring, pit, gone, at_goal, bubble;
} SrHero;
typedef struct {
  int wi, li, w, start[2], arena, t, shake, banner, end_t, done_t; bool custom, boss_on, has_goal, goal_fall, has_cp, cp_on;
  u8_ map[SR_MAXW * SR_R], in[SR_MAXW * SR_R], multi[SR_MAXW * SR_R];
  double cpx, cpy, gx, gy, gvy;
  int nspawn, ndeco, nplat, nen, nitem, nshot, nfire, nbump, npop;
  SrSpawn spawn[440]; SrDeco deco[440]; SrPlat plat[404]; SrEnt en[460]; SrItem item[40]; SrShot shot[96], fire[4]; SrBump bump[40]; SrPop pop[40];
} SrLevel;
enum { SR_STORY, SR_TEST, SR_COURSE, SR_COOP };
typedef struct { int wi, li, lives, score, gems, power, more[3], time, mode; double cp; bool has_cp; long run_t; } SrGame;      // more: the other heroes' power
typedef struct { bool l, r, jump, run, p_jump, p_run; } SrKeys;     // p_: pressed just now

// a course from the maker or the gallery
typedef struct { int t, w; u8_ map[300 * SR_R]; int n; struct { u8_ kind; short x, y; } e[400]; short s[2], g[2]; bool verified; char name[34]; } SrCourse;

extern SrLevel SL;
extern SrHero SP_[4];                                       // whoever is playing on this Wii
extern int sr_n;
extern SrGame SG_;
extern double sr_cam;
extern int sr_w;                                               // how much of the level is on the screen, in the game's own pixels
enum { SR_PLAYING, SR_DIED, SR_CLEARED };
extern int sr_state;                                           // what sr_step found

// what the screen, the speakers and the other players have to do with it
extern double (*sr_random)(void);
extern void (*sr_sfx)(const char *);
extern void (*sr_burst)(double x, double y, int n, const unsigned *cols, int ncols, double sp, double grav, int life);
extern void (*sr_bits)(int kind, double x, double y);          // 0: a brick breaks, 1: a gem flies out, 2: a puff behind a runner
extern void (*sr_song)(int);                                   // 0: stop, 1: this world's, 2: the boss's
extern void (*sr_net)(const char *ev, int a, int b, int c);    // together online: everyone has to know
extern int sr_boss_hp;

void sr_gen(int wi, int li);                                   // one of the sixty into SL
void sr_course(const SrCourse *c);                             // a course into SL
void sr_begin(bool from_cp);                                   // and its enemies and the hero; also after losing a life
void sr_step(const SrKeys *k);                                 // one for each of them, sixty times a second
void sr_after(void);                                           // after the crystal: falls down, sparks fade
int  sr_at(int tx, int ty);
bool sr_solid(int t);
void sr_bump(int tx, int ty, int power, bool mine);
void sr_kill(SrEnt *e, int dir);
void sr_boss_die(SrEnt *e);
void sr_set_power(int who, int p, bool anim);
void sr_bubble(int who, double x, double y);                   // back from the dead, in a bubble next to somebody
