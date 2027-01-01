// Wii Remotes (pointing, or held sideways), Classic and GameCube controllers, all as one set of buttons.
#pragma once
#include <gctypes.h>
#include <stdbool.h>

enum { B_A = 1, B_B = 2, B_UP = 4, B_DOWN = 8, B_LEFT = 16, B_RIGHT = 32, B_PLUS = 64, B_MINUS = 128, B_HOME = 256, B_1 = 512, B_2 = 1024 };

typedef struct {
  bool on;              // a controller is connected
  bool ptr;             // it's pointing at the screen
  bool ir;              // and that's with a real Wii Remote pointer
  bool remote;          // it's a bare Wii Remote, so it can be turned sideways
  bool side;            // it's being held sideways, not pointed at the TV (only worked out for games that ask, see below)
  float x, y;           // where the hand is
  float roll;           // how far the remote is twisted, in radians
  u32 down, held;
  u32 repeat;           // like down, but directions fire again while held
} Pad;

extern Pad pads[4];
extern Pad any;         // every controller's buttons together
extern bool gQuit, gPowerOff;

void input_init(void);
void input_update(void);
void input_sideways(bool on);   // this game can be played with the Wii Remote sideways: turn the directions while it isn't pointing at the TV
void input_draw_hands(void);
void input_warp(int pad, float x, float y);   // put the hand somewhere (moving between buttons with the D-pad)
void rumble(int pad, int frames);
