// What the channel remembers. As a channel it's the title's own save data on the Wii (so Data Management can delete it);
// run from the Homebrew Channel it's a file on the SD card.
#pragma once
#include <gctypes.h>
#include <stdbool.h>

#define SAVE_MAGIC 0x41524331u   // ARC1
typedef struct {
  u32 magic, size;
  u8 music, sound, pad0[2];
  char name[20];          // the Arcade account that's signed in
  char token[128];
  char dev[24];           // this Wii's random device id, like a browser's
  s32 best2048, score2048;
  u8 cells[16];           // 2048 in progress, as powers of two
  u8 won, keep, level[2];   // level: the computer's, for chess and checkers
  s32 tris_best, tris_lines;
  s32 online[2][3];       // won, drawn, lost online at each
  s32 tc;                 // the chess clock last picked
  // settings; 0 is how it comes
  u8 desk;                // the website's desktop look instead of the Wii one
  u8 big;                 // bigger text to read
  u8 ptr;                 // pointer: 0 normal, 1 small, 2 big
  u8 still, no_rumble, filter, no_updates;
  u8 no_turn;             // two players here: don't turn the board round for each go
  struct {                // Krill Dive: days are counted from its first, and the dive kept is the last daily one
    char id[12];
    s32 best, played, total, streak, last, practice, xbest, xplayed, day, score;
    s16 answer[7];
    u8 pts[7], sent, pad[2];
  } kd;
  struct { s32 games, wins, rounds, played; u8 sort, pad[3]; } uno;
} Save;
extern Save save;
extern bool gIsChannel;   // started from the Wii Menu, not the Homebrew Channel

void save_load(void);
void save_write(void);     // in the background
void save_finish(void);    // wait for that, before leaving
// a game's own file next to it, for what doesn't fit in there. name: up to 8 letters
int  file_read(const char *name, void *b, int max);             // how many bytes, or -1 if there's no good one
void file_write(const char *name, const void *b, int n);         // copied, and written in the background
static inline bool signed_in(void) { return save.token[0] != 0; }
