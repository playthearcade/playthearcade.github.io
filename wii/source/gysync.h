// Gamble Your Life Away's save: on this Wii, and with the Arcade account the way the website keeps it, so the money is the same everywhere.
#pragma once
#include <stdbool.h>
void gys_begin(void);                          // read it, and ask the account for its copy
bool gys_ready(void);                          // true once the account has answered (or isn't going to)
const char *gys_kept(void);                    // the save, or NULL
void gys_keep(const char *s, int n);
void gys_frame(bool now);                      // sends what's new now and then; now: straight away
