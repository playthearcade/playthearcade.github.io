// Who's on The Arcade right now, as the website counts it: everyone with it open joins one channel and says which game
// they're on. So players on the website see who's playing on a Wii, and the Wii sees them.
#pragma once
#include <stdbool.h>
#include "ui.h"
void online_frame(const char *where);         // once a frame: a game's id, or "home", "social", "chat"
int  online_total(void);                      // -1: not known
int  online_in(const char *game);             // how many are playing it
bool online_name(const char *name, char *out, int n);      // true if that player is here; out: "Playing Chess" or "Online"
float online_badge(float x, float y, Align a, float px, int n, const char *what);      // a green dot and "12 online"; returns its width
