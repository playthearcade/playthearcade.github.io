// The player's Arcade account on this Wii, and their chess Elo, which the server keeps.
#pragma once
#include <stdbool.h>

typedef enum { AC_IDLE, AC_BUSY, AC_OK, AC_BAD } AccState;
extern volatile AccState acc_state;
extern char acc_error[120];
void account_login(const char *name, const char *password);   // watch acc_state
void account_logout(void);

typedef struct { bool known; double r, rd; int n; volatile bool busy; char line[96]; bool down; } Elo;
extern Elo elo;
void elo_fetch(void);
void elo_start(const char *game, const char *opp, int n, const char *tc);                     // both sides have moved
void elo_report(const char *game, const char *opp, const char *res, int n, const char *tc);   // w l d quit left
