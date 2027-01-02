// Russian Roulette's room, its people and its guns. Things hang on nodes, like on the website's page, and the same numbers place them.
#pragma once
#include "gfx.h"
#include "rrdata.h"
#include <math.h>
#include <stdbool.h>

typedef struct { float x, y, z; } V3;
typedef struct { float x, y, z, w; } Qt;
typedef struct Node { struct Node *up; V3 p; Qt q; V3 s; } Node;      // moved, turned and sized on top of what it hangs on

#define TOP .78f                                  // the table's top
#define NPC_Z -.76f
#define PI_ 3.14159265f
static inline V3 v3(float x, float y, float z) { return (V3){x, y, z}; }
static inline V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 vmul(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline V3 vmad(V3 a, V3 b, float k) { return v3(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k); }
static inline float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float vlen(V3 a) { return sqrtf(vdot(a, a)); }
static inline V3 vunit(V3 a) { const float l = vlen(a); return l > 1e-9f ? vmul(a, 1 / l) : a; }
static inline V3 vcross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 vlerp(V3 a, V3 b, float k) { return vmad(a, vsub(b, a), k); }
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float lerpf(float a, float b, float k) { return a + (b - a) * k; }
static inline float smoothf(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
#define Q1 ((Qt){0, 0, 0, 1})
#define UP v3(0, 1, 0)
Qt q_mul(Qt a, Qt b);
Qt q_inv(Qt a);
Qt q_axis(V3 a, float r);
Qt q_xyz(float x, float y, float z);              // turned about x, then y, then z, as the page's rotation does
Qt q_yxz(float x, float y, float z);
Qt q_basis(V3 x, V3 y, V3 z);
Qt q_from(V3 f, V3 u);                            // pointing along f, with its top towards u
Qt q_slerp(Qt a, Qt b, float k);
V3 q_rot(Qt q, V3 v);
float rnd(float a, float b);
int rnd_n(int n);

void node(Node *n, Node *up);                     // at home on it
V3 to_world(const Node *n, V3 v);                 // from a node's own frame (NULL: the room)
V3 to_local(const Node *n, V3 v);
Qt world_q(const Node *n);
void hang(Node *n, Node *up);                     // onto something else, without moving

// ---------- guns ----------
typedef struct { Node g, cyl, hammer, trig; float angle, cock, pull; } Gun;
typedef struct { Node g, barrel, trig, aR, aP, aF; float cut; } Shotgun;      // aR, aP, aF: where hands go (the grip, the pump, the barrel's front)
void gun_new(Gun *g);
void gun_cock(Gun *g, float c);
void gun_pull(Gun *g, float p);
void shotgun_new(Shotgun *g);
void sg_saw(Shotgun *g, bool on);
static inline float sg_muzzle(const Shotgun *g) { return .17f + .5f * g->cut; }

// ---------- people ----------
enum { GRIP, PUMP, BARREL };                      // what a hand is shaped round
typedef struct { Node H, up, fo, sh, el; int side, grip; V3 pos; Qt q; float tremor, trig; bool curl; } Arm;
typedef struct Npc {
  bool on, alive; char name[20];
  Node root, torso, neck, head, eye[2], pupil[2], brow[2], mouth, cig;
  Arm R, L;
  int style, facial; bool waist, wound, smoking, lit; u32 col[9];   // the colours: see rr3d.c
  float nerve, lean, lean_to, lean_extra, slump, blink, fear, mouth_open, headX, headY, shrug, shrug_to, flinch, wince, away, sway_ph, breath_ph, breathK,
        glance[2], glance_to[2], glance_t, brow_asym, lip, mutter, swallow, drip_t, sweat_t[2], sweat_x[2], dead_rot[3], streak, stain;
  float stain_at[11][5], streak_len[5];
  bool hold_breath, shut; V3 look;
} Npc;
extern Npc npcs[5], *npc;                          // npc: the one across the table
void npc_new(Npc *n);                              // somebody else
void npc_shirts(void);                             // nobody at the table in the same colour
void npc_update(Npc *n, float dt, float t);
void arm_grip(Arm *a, int grip);
typedef struct { V3 p; Qt q; } Pose;
Pose arm_rest(const Arm *a);
V3 seat_pt(const Npc *n, V3 v);                    // from the room into his own seat's frame
Pose seat_pose(const Npc *n, Pose p);
Pose world_pose(const Npc *n, Pose p);

// ---------- what's in the room ----------
#define SHELLS 24
typedef struct { bool on, live, moves; V3 p, v, w, r; float s; } Shell;
typedef struct { bool on; u8 kind; V3 p; float ry; } Item;
enum { IT_GLASS, IT_CUFFS, IT_SAW, IT_BEER, IT_CIGS, IT_N };
enum { COIN_HIDDEN, COIN_SPIN, COIN_FALL, COIN_REST };
#define COIN_X .12f
#define COIN_Z -.08f
typedef struct {
  Gun tgun, fgun; Shotgun sg, fsg; bool tgun_on, sg_on;
  Node cam, rig, srig, crig;                       // what's held up in front of you: the revolver, the shotgun, a cigarette
  bool rig_on, srig_on, srig_self, crig_on, cig_lit; float my_trig, sg_trig;
  Shell shown[8], flying[SHELLS]; Item item[6][8];
  struct { int phase; float phi, theta, w, k, target, wob, tick; } coin;
  V3 look, look_to, pos; float roll, roll_to, fov, fov_to, real_fov, kick; int mode;      // the camera
  float stress, stress_to, dark, dark_to, hold; bool holding; float shake;
  float lamp_ax, lamp_az, lamp_vx, lamp_vz, flick, flick_t, flash; V3 flash_at;
  float mist, mist_op, wall_op, pool_s, table_op, table_s; V3 mist_at, pool_at; bool mist_on, wall_on, pool_on, table_on;
  bool party; float R; int chairs;
  V3 flame; bool flame_on;
} World;
extern World W;
enum { CAM_TITLE, CAM_MOVE, CAM_SEAT };

bool rr3_load(void);
void rr3_free(void);
void lamp_kick(float s);
void burst(V3 p, V3 dir);
void drip(V3 p);
void puff(V3 p, V3 v, float size, float life);
void clear_bits(void);                             // drops and smoke
bool on_table(V3 p);
void rr3_shadows(void);                            // first thing in a frame
void rr3_draw(float dt, float t);
void rr3_camera(float dt, float t);
void mask_tex(Tex **grain, Tex **splat);
