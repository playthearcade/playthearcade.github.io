// UNO!'s rules, as the website's: Classic, No Mercy and Flip, 2 to 10 players. Plain C: also built on a PC and played
// against the website's own code, game by game, to check that they agree.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { K_NUM, K_SKIP, K_REV, K_DRAW, K_SKIPALL, K_DISCARDALL, K_WILD, K_WILDDRAW, K_WILDCOLOR, K_FLIP, K_N };
enum { U_CLASSIC, U_NOMERCY, U_FLIP };
enum { U_PLAY, U_ROUND, U_GAME };
enum { EV_NONE, EV_PLAY, EV_FLIP, EV_MERCY, EV_SWAP, EV_ZERO, EV_CHALWIN, EV_CHALLOSE };
#define UNO_CARDS 160
#define UNO_MAX 10
typedef struct { char c; uint8_t k, n, rev; } UFace;            // c: r y g b, o p u t on the dark side, w for wild
typedef struct { char id[12]; UFace f[2]; } UCard;              // both faces; only Flip uses the second
typedef struct { char id[28], name[24]; bool bot, alive, out, said; int score, n; uint8_t hand[UNO_CARDS]; } UPlayer;
typedef struct {
  uint8_t mode, side, phase;
  int8_t dir;
  int np, turn, target, winner, champion, seq, round;           // winner of the round, and of the game: -1 none yet
  UPlayer p[UNO_MAX];
  UCard card[UNO_CARDS];
  uint8_t draw[UNO_CARDS], disc[UNO_CARDS];                     // the last one is on top
  int ndraw, ndisc;
  char color, before;                                           // the colour in play, and what it was before the last wild
  int pend, last;                                               // cards stacked on the next player, and the last card's worth
  int swap;                                                     // who still has to say whose hand they swap with, or -1
  struct { int by, victim, amount; char prev; } chal;           // a Wild +4 waiting for an answer; victim -1 if there's none
  struct { uint8_t ev; int a, b; } ev;
} Uno;
typedef struct { const char *id, *name, *about; int max, target, mercy; bool stack; } UnoMode;
extern const UnoMode uno_modes[3];
extern int (*uno_rnd)(int n);                                   // 0 to n - 1

static inline const UFace *uno_face(const Uno *u, int card) { return &u->card[card].f[u->side]; }
static inline const UFace *uno_top(const Uno *u) { return uno_face(u, u->disc[u->ndisc - 1]); }
static inline bool uno_wild(const UFace *f) { return f->k == K_WILD || f->k == K_WILDDRAW || f->k == K_WILDCOLOR; }
const char *uno_colors(const Uno *u);                           // this side's four
int  uno_next(const Uno *u, int from, int step);
int  uno_alive(const Uno *u);
void uno_new(Uno *u, int mode);                                 // np and the players' ids, names and bots are already there
void uno_deal(Uno *u);                                          // the next round
bool uno_can(const Uno *u, int card);
int  uno_legal(const Uno *u, int pi, uint8_t *pos);             // where in the hand the cards are that can be played
void uno_play(Uno *u, int pi, int pos, char color);
void uno_pull(Uno *u, int pi);                                  // draw a card, or take the stack
void uno_give(Uno *u, int pi, int n);                           // caught without saying UNO
void uno_swap(Uno *u, int target);
void uno_answer(Uno *u, bool challenge);
int  uno_bot(const Uno *u, int pi, char *color);                // the computer's choice: a place in its hand, or -1 to draw
int  uno_bot_swap(const Uno *u, int pi);
