// Card Royale's battle: the website's rules (its 20-sim.js), number for number. Nothing here draws or talks to anybody.
// Side 0 starts at the bottom (y 17 to 32), side 1 at the top (y 0 to 15).
#pragma once
#include <gctypes.h>
#include <stdbool.h>

enum { CR_CARDS = 75, CR_TOKENS = 6, CR_ARENAS = 11, CR_CHESTS = 8, CR_W = 18, CR_H = 32, CR_MID = 16, CR_TOKEN0 = 100, CR_PRINCESS = 200, CR_KING = 201, CR_MAXLV = 10, CR_MAXKL = 70 };
#define CR_RY0 15.0
#define CR_RY1 17.0
#define CR_HW 1.15
#define CR_TICK 0.05
#define CR_DEPLOY 1.5
typedef enum { TG_G, TG_AG, TG_B, TG_NONE } CrTgt;
enum { CT_TROOP, CT_BUILDING, CT_SPELL };

typedef struct {
  const char *id, *name, *desc, *proj;
  u8 ix, rar, cost, type, arena, count, tgt, spawnN, deathN;
  bool air, splashSelf, kamikaze, jumpRiver, ramCharge, ramp, charge, slowHit, charged, anywhere, jump, token, deathSlow, lob;
  s16 tok, spawnC, deathC;
  double spread, hp, dmg, hs, rng, sight, minRng, spd, r, mass, splash, life, freezeHit, stunHit, elixirGen, giveElixir, towerPct, first;
  double spawnEvery, spawnFirst, deathDmg, deathR, landDmg, landR, healR, healAmt, healEvery, projSpd, barH;
  struct { double r, dmg, tower, fly, stun, freeze, dot, dur, len, w, spd, push, heal, slow, wait; u8 bolts, n; bool knock, log, ground, noSlow; s16 spawn; } sp;
} CrDef;
typedef struct { s32 php, khp, pdmg, kdmg; } CrTower;
typedef struct { const char *n; u16 tr; u32 c1, c2; } CrArena;
typedef struct { const char *id, *n; u16 time; u16 cards[2], gold[2][2]; u8 gems[2]; double rare, epic, leg; bool onlyLeg; u32 col; } CrChest;   // cards and gold: at the first arena, and more with each one after
extern const CrDef crDefs[];
extern const double crLvMult[], crForm[16][14][2];
extern const CrTower crTowers[16];
extern const u8 crStarter[], crCycle[], crUpGoldMult[], crUpXpMult[];
extern const int crCycleN;
extern const CrArena crArenas[];
extern const CrChest crChests[];
extern const u16 crUpCopies[4][9], crUpGold[], crUpXp[], crXpNeed[], crShop[5][2], crDeal[4][2];
static inline const CrDef *cr_def(int ix) { return &crDefs[ix >= CR_TOKEN0 ? CR_CARDS + ix - CR_TOKEN0 : ix]; }
int cr_card(const char *id);             // a card's or token's number by its name, or -1

typedef u32 CrRng;
CrRng cr_seed(u32 seed);
double cr_rnd(CrRng *s);                 // 0 up to 1

typedef struct CrEnt {
  s32 id, target, rampTg, owner;
  char k;                                // t tower, u troop, b building, p projectile, s spell
  u8 c, side, lane, lv, tgt;             // c: the card's number (towers: CR_PRINCESS or CR_KING)
  bool air, active, atking, charging, tunnel, gone, noFx, started, jumping, lob, hitAir;
  s8 dir;
  double x, y, px, py, r, hp, mhp, dmg, hs, rng, sight, spd, cd, rt, dep, stun, frz, slowT, age, life, spawnT, run, ramp, jumpCd, fx, fy, genT, healT;
  double jt, jtot, jx0, jy0, jx1, jy1;   // in the middle of a jump; a lobbed shot uses the first four too
  double delay, dur, tick, dot, dist;    // spells
  double tx, ty, splash, slow, pstun;    // projectiles
  const char *kind;
  s32 logs[4];                           // the Logs that have rolled over it
} CrEnt;

// what happened, for the pictures and sounds, and for the other player's screen
typedef enum { CE_PLAY, CE_BOOM, CE_LAND, CE_SPELL, CE_BOLT, CE_WAKE, CE_PROJ, CE_HIT, CE_BEAM, CE_ELX, CE_HEAL, CE_JUMP, CE_CHARGE, CE_TDOWN, CE_DIE, CE_END, CE_X2, CE_X3, CE_OT, CE_TB } CrEvType;
typedef struct { u8 e, s, c, q, lvl; bool king, air; s8 w; s32 id, tg, tick; const char *k; float x, y, tx, ty, r, d, n; } CrEv;

typedef struct { const char *name; int kl; u8 lv[CR_CARDS]; s8 hand[4], queue[4]; u8 crowns; u16 played; } CrSide;
typedef struct { const char *name; int kl; u8 deck[8], lv[CR_CARDS]; } CrWho;
typedef enum { CP_PLAY, CP_TB, CP_END } CrPhase;
enum { CR_ENTS = 420, CR_EVS = 160 };
typedef struct {
  double t, clock, elx[2], elx2[2], rate, start;    // rate: how fast Mana comes (1); start: how much there is at first (5)
  int k, nid, n, nev, loser, winner, crowns[2];
  bool ot, x2, x3, seat;
  CrPhase phase;
  double tbRate;
  CrRng rng;
  CrSide P[2], P2[2];
  bool duo;
  CrEnt *ents[CR_ENTS], pool[CR_ENTS], *freed[CR_ENTS], spare; int nfree;
  s16 byid[1024];
  CrEv ev[CR_EVS];
} CrBattle;

void cr_new(CrBattle *B, const CrWho *p0, const CrWho *p1, u32 seed, double elx, double start, const CrWho *mates);   // mates: two partners, or NULL
void cr_step(CrBattle *B);               // 1/20 of a second
bool cr_play(CrBattle *B, int side, int card, double x, double y, int seat);
bool cr_can(const CrBattle *B, int side, int card, double x, double y);
CrEnt *cr_ent(CrBattle *B, int id);
double cr_elixir_rate(const CrBattle *B);
bool cr_princess(const CrBattle *B, int side, int lane);      // still standing

typedef struct { int side, seat, tank; double next, slow, lastTank; } CrBot;
void cr_bot(CrBot *b, int side, double slow, int seat);
bool cr_think(CrBattle *B, CrBot *b);
void cr_bot_deck(CrRng *r, int arena, double avg, CrWho *out);       // a deck near the player's arena and levels
void cr_shuffle(u8 *a, int n, CrRng *r);
double cr_hyp(double x, double y);
int cr_arena(int trophies);
