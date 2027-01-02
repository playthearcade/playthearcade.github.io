// Tunes the games make for themselves: a loop of notes, written by the same numbers as on the website, put together in the background.
#pragma once
#include <stdbool.h>
typedef struct { float *o; int n; } Loop;
enum { N_SQUARE, N_TRI, N_SINE, N_KICK, N_CLAP, N_HAT };
typedef struct { int kind; float f, d, vol, rise, end, slide, slide_d, cut; } Note;      // rise: seconds to get that loud. end: how loud it ends. slide: the frequency it's reached after slide_d. cut: a low-pass filter
void tune_note(Loop *l, double at, const Note *n);
typedef double (*Score)(int which, Loop *l);      // how many seconds it lasts; and, if there's a loop to fill, fills it. Not on the main thread
void tune(Score s, int which);                    // NULL: quiet. The one that's already playing carries on
void tune_loud(bool on);                          // the game's own switch for its music (on, until it says otherwise)
void tune_frame(void);                            // once a frame
void tune_end(void);                              // leaving the game
