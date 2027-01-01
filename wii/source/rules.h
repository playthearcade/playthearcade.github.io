// What a two-player board game has to provide. Plain C: also built on a PC to check it against the website's own engines.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MAXMOVES 256
typedef struct {
  uint8_t from, to;
  uint8_t cap;            // takes something
  char pr;                // 'q' 'r' 'b' 'n' when a pawn is promoted
  char s[44];             // the move as it goes over the network
} BMove;

enum { R_NONE, R_WHITE, R_BLACK, R_DRAW };

typedef struct {
  const char *id, *title;
  const char *base, *lobby;       // the website's channel names
  const char *white, *black;      // what the two sides are called
  bool timed, rated;              // has chess clocks and Elo
  uint32_t light, dark;           // the squares
  void (*reset)(void);
  int  (*moves)(BMove *out);                       // every legal move for the side to play
  void (*play)(const BMove *m);
  bool (*white_to_move)(void);
  int  (*piece)(int sq);                           // 0 = empty; 1-6 white PNBRQK, 7-12 black; draughts: 1 2 red man, king; 7 8 black
  int  (*result)(const char **why);
  int  (*check_sq)(void);                          // the king in check, or -1
  void (*note)(const BMove *m, char *out);         // the move as it's written down: Nf3, exd5, O-O
  bool (*think)(int level, uint32_t seed, volatile bool *stop, char *out);   // the computer's move (level 0-4); runs on a copy
} Rules;

extern const Rules chess_rules, checkers_rules;
uint32_t now_ms(void);
