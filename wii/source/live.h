// The website's update notes as they are right now, so they show up on the Wii the moment they're on the website.
// Until they've been fetched (or if they can't be), the ones built into this version are shown.
#pragma once
#include "catalog.h"
void live_frame(void);                        // once a frame: fetches them at the start, then now and then
int  game_nnews(const GameInfo *g);
News game_news(const GameInfo *g, int i);
bool live_newer(const char *game);            // the website's copy of this game has changed since this version of the app
