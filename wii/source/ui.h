// Buttons, panels and the on-screen keyboard, in the Wii's own style: white, light grey and a soft sky blue.
#pragma once
#include "gfx.h"
#include "input.h"

#define WHITE 0xffffffffu
#define INK   0x4d5862ffu
#define INK2  0x8a96a0ffu
#define SKY   0x34beedffu        // the blue round whatever you point at
#define SKY_L 0xb5e6f8ffu
#define LINE  0xb9c1c6ffu        // the grey frame round everything else
#define RED   0xd8434effu

typedef enum { BT_WHITE, BT_BLUE, BT_OFF } BtnStyle;

void ui_begin(void);                          // before a frame's buttons
void ui_end(void);                            // after them: moves the hand with the D-pad if nobody is pointing
void ui_nav(bool on);                         // off while a game uses the D-pad itself
void ui_block(bool on);                       // buttons drawn now are behind a window: draw them, ignore them
int  ui_over(float x, float y, float w, float h);       // a mask of the pads pointing here
bool ui_hot(float x, float y, float w, float h, float *grow, bool *hover);  // a clickable area: true when clicked
void ui_area(float x, float y, float w, float h);      // somewhere the D-pad can move the hand to, that isn't a button
bool ui_button(float x, float y, float w, float h, const char *label, BtnStyle st);
void ui_panel(float x, float y, float w, float h, float r);
void ui_shadow(float x, float y, float w, float h, float r);
void ui_background(void);
void ui_header(const char *title);
void ui_footer(void);                         // the grey strip along the bottom, for Back and so on
void ui_tile(float x, float y, float w, float h, Tex *t, float glow, Col wash);     // a channel: a picture in a rounded grey frame
bool ui_round(float x, float y, float r, float *glow);                     // one of the round buttons; draw the picture on top
void ui_logo(float x, float y, float size);
void ui_spinner(float x, float y, float r, Col c);
// a window with up to three buttons: returns the one clicked (0..), or -1. B is the last button.
int  ui_dialog(const char *title, const char *body, const char *b0, const char *b1, const char *b2);

typedef enum { KB_TEXT, KB_NAME, KB_SECRET, KB_CODE } KbMode;
void kb_open(const char *title, const char *initial, int max, KbMode m);
int  kb_frame(char *out);                     // (out: 204 bytes) 0 still typing, 1 done (out is filled in), -1 cancelled

// screens: each is a function that draws one frame and handles its input
typedef void (*Scene)(void);
void scene_go(Scene s);                       // fade to another screen
void shop_home(void);
