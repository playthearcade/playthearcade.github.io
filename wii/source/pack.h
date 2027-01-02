// A game's own pictures, sounds and data (assets/packs/<game>, squeezed by tools/assets.py). They only take up memory while
// that game is open: opening another one's pack lets go of the last.
#pragma once
#include "gfx.h"
bool pack_use(const void *pack);                       // call every frame: starts unpacking it; true once it's there
const void *pack_data(const char *name, int *len);     // NULL if it isn't in there
bool pack_tex(Tex *t, const char *name);               // a picture, ready to draw
void pack_sfx(const char *name, int vol);              // vol 0..255
