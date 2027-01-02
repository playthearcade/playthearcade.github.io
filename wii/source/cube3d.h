// Cube Tower Defense in 3D: the website's models and land, drawn by the Wii's graphics chip with its own lights, fog and shadows.
#pragma once
#include "cubegame.h"
#include "gfx.h"
void c3_load(void);                               // the pack is there: get ready
void c3_free(void);
void c3_land(void);                               // new trees, rocks and flowers
void c3_shadows(bool on);
void c3_stage(float x, float y, float w, float h);      // where on the screen
typedef struct { int kind, skin; double x, z; bool show, ok, ring; } C3Hand;      // a unit about to be placed. ring: only its range
void c3_draw(const C3Hand *hand, int hands, double ring_x, double ring_z, double ring_r, Col ring);      // first in the frame
bool c3_ground(float x, float y, double *wx, double *wz);      // what's pointed at
void c3_point(double x, double y, double z, float *sx, float *sy);
void c3_fx(int what, const double a[3], const double b[3], double size, unsigned color);
void c3_step(double dt);
void c3_shake(double v);
void c3_clear(void);
