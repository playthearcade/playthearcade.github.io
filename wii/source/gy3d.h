// Gamble Your Life Away in 3D: the handful of three.js's shapes, materials and groups that its code builds the casino from.
#pragma once
#include "gycv.h"
typedef struct { void *dl; u32 len; } Part;
typedef struct Geo { struct Geo *next; char kind; float p[9]; Part part[6]; int parts; float rad, mid[3]; bool keep; } Geo;      // part: one for each material
typedef struct { Cv *cv; float rx, ry; } Pic;                                     // a canvas on something, this many times over
typedef struct { float col[3], emi[3], ei, op, rough, metal; bool basic, clear, add, nowrite, both, offset, hidden; Pic *pic; } Mat;
typedef struct Node {
  struct Node *par, *kid, *next; u8 kind, vis, dirty, aimed, far; s8 lamp[2];     // kind: 0 a group, 1 a shape, 2 a sprite. aimed: R is used, not rot. far: a label, always the same size
  float pos[3], rot[3], scl[3], R[3][3]; int order; Mtx w; float big;
  Geo *geo; Mat *mat[6]; int mats; void *self, *jmat;       // self, jmat: gyjs.c's
} Node;
void g3_open(void);
void g3_close(void);
Geo *geo_get(char kind, const float *p, int n);              // b(ox) c(ylinder) s(phere) t(orus) p(lane) d(isc) r(ing) o(ctahedron)
Node *node_new(int kind);
void node_add(Node *p, Node *n);
void node_cut(Node *n);
void node_world(Node *n);                          // works its place out, and its parents'
void node_aim(Node *n, const float at[3], bool cam);
typedef struct { float fov, spot[3], spot_to[3], spot_on, lift; bool floor; } View;      // lift: how many lines of the screen the panel covers
extern Node *g3_scene, *g3_cam;
extern View g3_view;
void g3_draw(void);
void g3_ray(float x, float y, float o[3], float d[3]);      // from the eye through this spot on the screen
bool g3_spot(const float w[3], float *x, float *y);          // where that is on the screen
extern int g3_drawn, g3_tris;
