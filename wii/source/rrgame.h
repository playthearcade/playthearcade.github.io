// Russian Roulette and Buckshot Roulette: what happens at the table, in the order it happens. The website's game, step by step.
#pragma once
#include "rr3d.h"
#include "rrnet.h"

typedef struct { u32 magic; int streak, best, wins, games, bsStreak, bsBest, bsWins, bsGames, onWins, onGames; u8 in_game, bs_in_game, bs, vol, shake, seen_wip; } RrSave;
extern RrSave R;
void rr_keep(void);

#define CU_ "\1"                                   // in what's said: gold, red or blue until \4
typedef struct {
  char text[24]; u8 look;                          // 0 plain, 1 gold, 2 red
} Choice;
typedef struct {
  bool on, bs;                                     // the bars at the top
  char say[260]; float say_t; bool saying; float say_a;
  char big[32], small[90]; int big_col; float big_t; bool bigging; float big_a;      // 0 white, 1 gold, 2 red, 3 blue
  char opp[60];
  char ask[40]; Choice opt[7]; int opts; int answer; bool chips; float ask_t;
  bool hold, down, auto_; float hold_p;                   // squeezing the trigger
  float black, black_to, black_v, flash, flash_v; u32 flash_col;
  float bump;
  struct { bool on; float op, fade; } blood;
  struct { bool on, win, off; char title[16], text[140], again[20]; int n; struct { int v; const char *l; } st[4]; } end;
  int streak, best; bool online;
} Hud;
extern Hud H;
typedef struct Player { char id[40], name[20]; int k; bool me; float th; Node frame; Npc *n; int hp; bool out, gone; int cuffs; u8 items[8]; int nitems; } Player;
typedef struct { bool on, party, round; int rnd, max, live, blank, n, won, step, known; bool shells[8], saw, hold, self; Player P[6]; int N; Player *me, *cur; Npc *hn; } Buck;
extern Buck B;
int chip_count(int kind);
bool chip_off(int kind);
enum { ACT_ITEM = 100 };                           // an answer: an item's kind on top of this

typedef enum { ST_TITLE, ST_GAME, ST_END } RrState;
extern RrState rr_state;
extern bool rr_paused;
void rr_start(void);                               // the room, before anyone sits down
void rr_step(float dt);                            // a frame
void rr_title(void);                               // back to the title
void rr_sit_down(void);
void rr_again(void);
void rr_online_start(void);
void rr_left(void);                                // the other player has gone
void rr_reset_table(bool face);
void snd(const char *name, float g);
