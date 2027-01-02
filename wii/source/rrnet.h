// Russian Roulette's tables online: two players, or two to six for Buckshot. The website's own lobbies, tables and messages.
#pragma once
#include <jansson.h>
#include <stdbool.h>
#define PARTY 6
typedef struct { char id[40], name[20]; } Seat;
typedef enum { RN_MATCHED, RN_LEFT, RN_START, RN_GONE, RN_AGAIN, RN_ERROR, RN_REQUEUE, RN_QUEUE, RN_LOBBY } RnEvent;
typedef struct {
  bool on, party, host, left, bs, joined, quick;
  char me[8], code[6]; Seat opp; int g;
  Seat seat[PARTY]; int seats;                     // who's in this game, in the order they sit
  Seat here[PARTY * 2]; int n_here;                // who's at the table now, in order: the first is the host
  int waiting; double go_at;                       // quick match: how many, and when it starts (now_ms, 0: not yet)
  bool in_game;
} RrNet;
extern RrNet rn;
void rn_event(RnEvent e, const char *text);        // the game's own: what has happened
void rn_quick(bool bs);
void rn_create(bool bs);
void rn_join(const char *code);
void rn_leave(void);
void rn_update(void);                              // every frame
void rn_send(const char *ev, json_t *p);           // takes p (NULL: nothing to say)
json_t *rn_take(const char *ev, const char *ev2);   // the next message called this, taken out of the post; NULL: not yet
json_t *rn_take_from(const char *ev, const char *who);
json_t *rn_turn(int s);                             // the host's word on turn s
bool rn_gone(const char *id);                       // they've left since the game started
bool rn_start(void);                                // the host starts the game
void rn_new_game(void);
void rn_end(void);                                  // a party game is over
void rn_again(void);
bool rn_both_again(void);
bool rn_alone(void);
void rn_ready(int *ready, int *total);
