// Buttons, panels and the on-screen keyboard, in the Wii's own style: white, light grey and a soft sky blue.
// With "Force desktop UI" on, the same things in the website's desktop style: near-black, white and thin grey lines.
#pragma once
#include "gfx.h"
#include "input.h"
#include "save.h"

#define WHITE 0xffffffffu
#define gDesk save.desk
static inline Col look(Col wii, Col desk) { return gDesk ? desk : wii; }
#define INK   look(0x4d5862ff, 0xf4f4f5ff)
#define INK2  look(0x8a96a0ff, 0xa1a1aaff)
#define SKY   look(0x34beedff, 0xf4f4f5ff)        // round whatever you point at
#define SKY_L look(0xb5e6f8ff, 0x2f2f37ff)
#define LINE  look(0xb9c1c6ff, 0x2b2b32ff)        // the frame round everything else
#define RULE  look(0xcfd5d9ff, 0x232329ff)        // a thin line between things
#define MARK  look(0x8b959bff, 0xa1a1aaff)        // arrows and small signs
#define PAPER look(0xffffffff, 0x121215ff)        // what's written on
#define DARK  0x050506ffu
#define RED   0xd8434effu

typedef enum { BT_WHITE, BT_BLUE, BT_OFF } BtnStyle;

void ui_begin(void);                          // before a frame's buttons
void ui_end(void);                            // after them: moves the hand with the D-pad if nobody is pointing
void ui_first(void);                          // the button drawn next is the one to start on, for hands moved with the D-pad
void ui_refocus(void);                        // the screen has changed: those hands go to that button (or to the first one)
void ui_nav(bool on);                         // off while a game uses the D-pad itself
void ui_frame(float x);                        // what's drawn next starts this far from the left
bool ui_modal(void);                          // a window or the keyboard is open
float ui_big(float px);                       // the size for text to read: bigger if the player asked for that
void ui_block(bool on);                       // buttons drawn now are behind a window: draw them, ignore them
int  ui_over(float x, float y, float w, float h);       // a mask of the pads pointing here
bool ui_hot(float x, float y, float w, float h, float *grow, bool *hover);  // a clickable area: true when clicked
void ui_scrolled(float dy);                    // what's drawn next has been scrolled by this much (so it's still the same button)
void ui_area(float x, float y, float w, float h);      // somewhere the D-pad can move the hand to, that isn't a button
bool ui_button(float x, float y, float w, float h, const char *label, BtnStyle st);
void ui_panel(float x, float y, float w, float h, float r);
void ui_shadow(float x, float y, float w, float h, float r);
void ui_background(void);
void ui_header(const char *title);
void ui_footer(void);                         // the grey strip along the bottom, for Back and so on
void ui_tile(float x, float y, float w, float h, Tex *t, float glow, Col wash);     // a channel: a picture in a rounded grey frame
bool ui_round(float x, float y, float r, float *glow);                     // one of the round buttons; draw the picture on top
bool ui_card(float x, float y, float w, float h);      // a white card that can be clicked
void ui_heart(float x, float y, float s, Col c);
void ui_up_down(float x, float y, bool up, bool on, float *pos, float step);   // a round arrow that scrolls while it's held
char *ui_readable(const char *s);             // without what the font can't show, like emoji; free it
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
