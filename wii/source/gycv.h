// Gamble Your Life Away: a page's canvas, for the cards, wheels, signs and screens its code draws for itself.
#pragma once
#include "gfx.h"
typedef struct Cv Cv;
typedef struct { bool lin, rad; float x0, y0, r0, x1, y1, r1; int n; float at[8]; u32 c[8]; } Grad;
typedef struct { u32 col; Grad g; } Paint;
typedef struct { float m[6], lw, blur, ga, dash[2], px; Paint fill, line; u32 glow; u8 font, al, base; bool out; } CvSt;
struct Cv {
  int w, h, pw, ph, sp;                 // what the page thinks it is, and what it really is
  float sx, sy; u8 *px; void *gx; GXTexObj obj; bool dirty, solid, wrap; u32 idle; struct Cv *next, *prev;
  CvSt s, old[6];
};
bool cv_setup(void);                              // once the pack is there
Cv *cv_new(int w, int h);
void cv_free(Cv *c);
void cv_font(Cv *c, const char *css);
u32 css_col(const char *s);                       // RRGGBBAA
void cv_begin(void); void cv_move(Cv *c, float x, float y); void cv_line(Cv *c, float x, float y); void cv_close(void);
void cv_arc(Cv *c, float x, float y, float r, float a0, float a1, bool ccw); void cv_arc_to(Cv *c, float x1, float y1, float x2, float y2, float r);
void cv_fill(Cv *c); void cv_stroke(Cv *c);
void cv_rect(Cv *c, float x, float y, float w, float h); void cv_rect_line(Cv *c, float x, float y, float w, float h); void cv_clear(Cv *c, float x, float y, float w, float h);
void cv_text(Cv *c, const char *t, float x, float y, bool line); float cv_width(Cv *c, const char *t);
void cv_shift(Cv *c, float x, float y); void cv_turn(Cv *c, float a); void cv_scale(Cv *c, float x, float y);
void cv_save(Cv *c); void cv_back(Cv *c);
GXTexObj *cv_tex(Cv *c);                          // ready to draw with
void cv_tidy(void);                              // lets go of the picture it was drawn in, if nothing's been drawn for a while
int emoji_at(u32 cp);                             // its place among the pack's emoji, or -1
u32 utf8(const char **s);
