// 2D drawing on the Wii's GPU. The screen is always 480 units tall; gW is how wide it is (640, or 854 on a 16:9 TV).
#pragma once
#include <gccore.h>
#include <stdbool.h>

typedef u32 Col;                                  // 0xRRGGBBAA
typedef struct { u16 ch, x, y, w, h; s8 xo, yo; float adv; } Glyph;
typedef struct { GXTexObj obj; u16 w, h; void *pix; GXTlutObj lut; } Tex;      // pix: a tex_pal's own memory
typedef enum { FS, FM, FL, FX, FY } Font;         // small, medium, large, and two of a game's own (see font_pack)
typedef enum { AL, AC, AR } Align;
typedef enum { T_I8, T_RGB565, T_RGBA8, T_IA8 = 5 } TexFmt;

#define GH 480.0f
extern float gW;
extern u32 gFrame;

void gfx_init(void);
void gfx_begin(Col clear);
void gfx_end(void);

const void *unz(const void *z);                      // what assets.py packed (thumb_…, pc_…, wood_…, hand…, font_…), unpacked once and kept
void tex_load(Tex *t, const void *data, int w, int h, TexFmt f);
Col  alpha(Col c, float a);                       // the same colour, a times as solid
Col  lerpc(Col a, Col b, float t);

// everything after gfx_push is moved, scaled and faded until gfx_pop
void gfx_push(float ox, float oy, float scale, float a);
void gfx_pop(void);

// draws into a square of n x n pixels on the side and reads it back as RGB. Only before anything else in the frame.
void gfx_snap(int n, void (*draw)(void), u8 *rgb);
void gfx_solid(float x, float y, float w, float h);      // 3D, here on the screen: a game sets the chip up itself from now
void gfx_flat(void);                              // and back to 2D
void gfx_grab(void *to, int w, int h, Col left);  // the picture in the top left corner, as I8 (its reds), and that corner is this colour again. Only before anything else in the frame
void gfx_once(bool on);                           // what's drawn while this is on covers each spot once, however much of it overlaps: for see-through shapes made of several pieces
void gfx_clip(float y0, float y1);                // only draw between these heights (0, GH: everywhere)
extern float gClip0, gClip1;                          // where that is now: nothing outside it can be pressed (ui_over)

void gfx_clip_x(float x0, float x1);               // or from here to there (gfx_clip ends this too)

void rect(float x, float y, float w, float h, Col c);
void vgrad(float x, float y, float w, float h, Col top, Col bot);
void grad4(float x, float y, float w, float h, Col tl, Col tr, Col br, Col bl);
void rrect(float x, float y, float w, float h, float r, Col top, Col bot);
void circle(float cx, float cy, float r, Col c);
void slab(float x0, float x1, float t0, float t1, float b, Col top, Col bot);   // a column with a sloping top, for curves
void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c);
void tex_draw(Tex *t, float x, float y, float w, float h, Col c);
void tex_cover(Tex *t, float x, float y, float w, float h, Col c);   // keeps its proportions: what doesn't fit is cut off
void tex_turn(Tex *t, float x, float y, float ox, float oy, float w, float h, float a, bool mask, Col c);   // turned a radians about its point (ox, oy), which lands on (x, y)
void tex_part(Tex *t, float p[4][2], float s0, float t0, float s1, float t1, Col c);     // part of a picture (0 to 1), onto these four corners
void tex_duo(Tex *t, float p[4][2], Col dark, Col light);      // a T_IA8 picture in two colours: one for its black, one for its white
void tex_duo_part(Tex *t, float p[4][2], float s0, float t0, float s1, float t1, Col dark, Col light);      // part of one (0 to 1)
void stroke(const float (*p)[2], int n, float w, Col c, const Col *each);     // a thick line with round ends and corners; each: a colour for every point's part of it
void tri3(const float p[3][2], const Col c[3]);               // a triangle with a colour at each corner
typedef struct { float x, y, w, h, s0, t0, s1, t1; Col c; } Quad;
void tex_pieces(Tex *t, const Quad *p, int n);               // many parts of one picture at once (no picture: plain boxes)
void duo_pieces(Tex *t, const Quad *p, int n, Col light);    // the same of a T_IA8 picture, c being its dark colour
void tex_pal(Tex *t, const void *sheet, bool repeat);         // pixel art from a pack (a .pal picture), made twice the size so it stays sharp. Not once something's been drawn in this frame
void tex_pal_free(Tex *t);
void tex_ci8(Tex *t, const void *px, const void *pal, int w, int h);      // a picture of 256 colours already in the Wii's order, with its palette (RGB5A3); both stay where they are
void tex_tile(Tex *t, bool sharp);                            // a loaded picture starts again past its edges
void mask_part(Tex *t, float x, float y, float w, float h, float s0, float t0, float s1, float t1, Col c);   // part of one (0 to 1)
void mask_draw(Tex *t, float x, float y, float w, float h, Col c);   // an I8 texture, as a stencil of colour c

void font_pack(Font f, const Tex *t, const void *glyphs);     // FX or FY becomes this font from a game's pack
float text_w(Font f, float px, const char *s);
void  text(Font f, float px, float x, float y, Align a, Col c, const char *s);   // y is the middle of the line
void  textf(Font f, float px, float x, float y, Align a, Col c, const char *fmt, ...) __attribute__((format(printf, 7, 8)));
int   text_lines(Font f, float px, float w, const char *s);          // how many lines text_wrap would need
void  text_fit(Font f, float px, float x, float y, float w, Align a, Col c, const char *s);  // smaller if it has to be
int   text_wrap_mid(Font f, float px, float x, float y, float w, float line, int maxlines, Col c, const char *s);  // each line centred on x
int   text_wrap(Font f, float px, float x, float y, float w, float line, int maxlines, Col c, const char *s);
