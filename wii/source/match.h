// Finding someone to play and sitting at a table with them: the same channels and messages as the website's games,
// so a Wii and a browser meet in the same lobby.
#pragma once
#include <jansson.h>
#include <stdbool.h>

typedef enum { M_IDLE, M_JOINING, M_QUEUE, M_TABLE_WAIT, M_SEATING, M_PLAYING, M_FAILED } MatchState;
typedef enum { EV_NONE, EV_MATCHED, EV_MOVE, EV_RESIGN, EV_AGAIN, EV_LEFT, EV_LOOK, EV_LOST } MatchEvent;

typedef struct {
  MatchState st;
  char me[8], opp[40], name[20];     // ids, and the other player's name
  bool host, left;
  int waiting;                       // how many are in the queue
  char code[6];                      // a private table's code
  char key[24];                      // this table, for the ratings
  char tc[12], opp_tc[12];           // clocks: ours, and what they say theirs is
  double opp_r, opp_rd;              // their rating, or -1
  char error[120];
} Match;
extern Match match;

void match_rating(double r, double rd);      // what to show the other player (r < 0: nothing)
void match_quick(const char *base, const char *lobby, const char *tc);
void match_create(const char *base, const char *tc);
void match_join(const char *base, const char *tc, const char *code);
MatchEvent match_update(json_t **payload);   // call until it says EV_NONE; payload is borrowed until the next call
void match_send(const char *ev, json_t *payload);
void match_leave(void);
