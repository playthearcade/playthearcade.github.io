#include "rr3d.h"
#include <stdio.h>
#include "pack.h"
#include <malloc.h>
#include <ogc/cache.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

World W;
Npc npcs[5], *npc = npcs;
enum { N_SKIN, N_SKIN2, N_SHIRT, N_HAIR, N_HAT, N_WAIST, N_IRIS, N_COLS };      // Npc.col
#define ROWS 128
#define NPC_ROW 48
#define EMAX 2.6f                                 // the most light there is
#define SW 256
static const u8 *models;
static u8 *ramp, *shade; static GXTexObj o_ramp, o_shade;
static Tex t_cap[9], t_map[4], t_light[2][8], t_clock, t_heads, t_tails, t_smoke, t_glow, t_bwall, t_bpool, t_btable, t_grain, t_splat;
#define BULB 1.08f                                // how far the lamp hangs down
static const V3 LAMP_AT = {0, 3, -.05f};

void node_mtx(const Node *n, Mtx m) {
  const Qt q = n->q; const V3 s = n->s;
  Mtx o = {{(1 - 2 * (q.y * q.y + q.z * q.z)) * s.x, 2 * (q.x * q.y - q.w * q.z) * s.y, 2 * (q.x * q.z + q.w * q.y) * s.z, n->p.x},
           {2 * (q.x * q.y + q.w * q.z) * s.x, (1 - 2 * (q.x * q.x + q.z * q.z)) * s.y, 2 * (q.y * q.z - q.w * q.x) * s.z, n->p.y},
           {2 * (q.x * q.z - q.w * q.y) * s.x, 2 * (q.y * q.z + q.w * q.x) * s.y, (1 - 2 * (q.x * q.x + q.y * q.y)) * s.z, n->p.z}};
  if (n->up) { Mtx u; node_mtx(n->up, u); guMtxConcat(u, o, m); } else memcpy(m, o, sizeof o);
}

// ---------- colours: what each one looks like in every light from none to all, as the page's camera sees it ----------
static float enc(float c) { return c <= .0031308f ? 12.92f * c : 1.055f * powf(c, 1 / 2.4f) - .055f; }
static void film(float c[3]) {
  float a[3] = {.59719f * c[0] + .35458f * c[1] + .04823f * c[2], .076f * c[0] + .90834f * c[1] + .01566f * c[2], .0284f * c[0] + .13383f * c[1] + .83777f * c[2]};
  for (int i = 0; i < 3; i++) { const float v = a[i] / .6f; a[i] = (v * (v + .0245786f) - .000090537f) / (v * (.983729f * v + .432951f) + .238081f); }
  c[0] = 1.60475f * a[0] - .53108f * a[1] - .07367f * a[2]; c[1] = -.10208f * a[0] + 1.10813f * a[1] - .00605f * a[2]; c[2] = -.00327f * a[0] - .07276f * a[1] + 1.07602f * a[2];
  for (int i = 0; i < 3; i++) c[i] = enc(clampf(c[i], 0, 1));
}
static void row(int y, u32 rgb) {
  const float a[3] = {(rgb >> 16 & 255) / 255.0f, (rgb >> 8 & 255) / 255.0f, (rgb & 255) / 255.0f};
  static const float L[3] = {1, .7f, .41f}, H[3] = {.012f, .012f, .012f};
  for (int x = 0; x < 256; x++) {
    float c[3]; for (int i = 0; i < 3; i++) c[i] = a[i] * (L[i] * x / 255 * EMAX + H[i]);
    film(c);
    u8 *t = ramp + ((y >> 2) * 64 + (x >> 2)) * 64 + ((y & 3) * 4 + (x & 3)) * 2;
    t[0] = 255; t[1] = c[0] * 255 + .5f; t[32] = c[1] * 255 + .5f; t[33] = c[2] * 255 + .5f;
  }
}
static void rows_done(void) { DCFlushRange(ramp, 256 * ROWS * 4); GX_InvalidateTexAll(); }
static void npc_rows(Npc *n) { const int i = n - npcs; for (int k = 0; k < N_COLS; k++) row(NPC_ROW + i * 8 + k, n->col[k]); rows_done(); }

bool rr3_load(void) {
  int n;
  models = pack_data("models", &n); if (!models) return false;
  DCFlushRange((void *)models, n);
  static const char *const cap[] = {"cap_steel", "cap_steelDk", "cap_bright", "cap_brass", "cap_coin", "cap_glass", "cap_beer", "cap_fsteel", "cap_fsteelDk"}, *const map[] = {"m_table", "m_wall", "m_floor", "m_ceil"}, *const li[] = {"table", "wall0", "wall1", "wall2", "wall3", "floor", "ceil", "door"};
  for (int i = 0; i < 9; i++) pack_tex(&t_cap[i], cap[i]);
  for (int i = 0; i < 4; i++) pack_tex(&t_map[i], map[i]);
  for (int p = 0; p < 2; p++) for (int i = 0; i < 8; i++) { char b[16]; sprintf(b, "l_%s%c", li[i], 'a' + p); pack_tex(&t_light[p][i], b); }
  pack_tex(&t_clock, "clock"); pack_tex(&t_heads, "heads"); pack_tex(&t_tails, "tails"); pack_tex(&t_smoke, "smoke"); pack_tex(&t_glow, "glow");
  pack_tex(&t_bwall, "b_wall"); pack_tex(&t_bpool, "b_pool"); pack_tex(&t_btable, "b_table"); pack_tex(&t_grain, "grain"); pack_tex(&t_splat, "spat");
  if (!ramp) ramp = memalign(32, 256 * ROWS * 4);
  if (!shade) shade = memalign(32, SW * SW);
  if (!ramp || !shade) { rr3_free(); return false; }
  memset(ramp, 0, 256 * ROWS * 4); memset(shade, 0, SW * SW); DCFlushRange(shade, SW * SW);
  GX_InitTexObj(&o_ramp, ramp, 256, ROWS, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE); GX_InitTexObjFilterMode(&o_ramp, GX_NEAR, GX_NEAR);
  for (int i = 0; i < RC_N; i++) row(i, rr_col[i]);
  rows_done();
  return true;
}
void rr3_free(void) { free(ramp); free(shade); ramp = shade = NULL; models = NULL; }
void mask_tex(Tex **g, Tex **s) { *g = &t_grain; *s = &t_splat; }

// ---------- guns ----------
static V3 gpt(float x, float y, float z) { return vadd(q_rot(q_axis(v3(1, 0, 0), .28f), v3(x, y, z)), v3(0, -.022f, -.04f)); }
void gun_cock(Gun *g, float c) { g->cock = c; g->hammer.q = q_axis(v3(1, 0, 0), -.75f * c); }
void gun_pull(Gun *g, float p) { g->pull = p; g->trig.q = q_axis(v3(1, 0, 0), .45f * p); }
void gun_new(Gun *g) {
  memset(g, 0, sizeof *g);
  node(&g->g, NULL); node(&g->cyl, &g->g); node(&g->hammer, &g->g); node(&g->trig, &g->g);
  g->hammer.p = v3(0, .022f, -.042f); g->trig.p = v3(0, -.026f, .006f);
}
void sg_saw(Shotgun *g, bool on) { g->cut = on ? .55f : 1; g->barrel.s.z = g->cut; g->aP.p = v3(0, .011f, .17f + .17f * g->cut); g->aF.p = v3(0, .035f, .17f + .43f * g->cut); }
void shotgun_new(Shotgun *g) {
  node(&g->g, NULL); node(&g->barrel, &g->g); node(&g->aR, &g->g); node(&g->aP, &g->g); node(&g->aF, &g->g); node(&g->trig, &g->aR);
  g->barrel.p = v3(0, .035f, .17f); g->aR.p = v3(0, .014f, .034f); g->trig.p = v3(0, -.026f, .006f); sg_saw(g, false);
}

// ---------- people ----------
V3 seat_pt(const Npc *n, V3 v) { return to_local(&n->root, v); }
Pose seat_pose(const Npc *n, Pose p) { return (Pose){to_local(&n->root, p.p), q_mul(q_inv(n->root.q), p.q)}; }
Pose world_pose(const Npc *n, Pose p) { return (Pose){to_world(&n->root, p.p), q_mul(n->root.q, p.q)}; }
Pose arm_rest(const Arm *a) { return (Pose){v3(a->side * .17f, TOP + .09f, -.33f), q_from(v3(-a->side * .2f, 0, 1), UP)}; }
void arm_grip(Arm *a, int g) { a->grip = g; }
static V3 wrist_of(const Arm *a) { const float *w = rr_wrist[3 + a->grip][0]; return v3(w[0], w[1], w[2]); }
void npc_new(Npc *n) {
  static int last_name = -1, last_shirt = -1, last_hair = -1, last_style = -1;
  int i;
  memset(n, 0, sizeof *n); n->on = n->alive = true;
  do i = rnd_n(RR_NAMES); while (i == last_name); last_name = i; snprintf(n->name, sizeof n->name, "%s", rr_names[i]);
  const u32 skin = rr_skins[rnd_n(RR_SKINS)];
  n->col[N_SKIN] = skin; n->col[N_SKIN2] = (u32)((skin >> 16 & 255) * .8f) << 16 | (u32)((skin >> 8 & 255) * .8f) << 8 | (u32)((skin & 255) * .8f);
  do i = rnd_n(RR_SHIRTS); while (i == last_shirt); last_shirt = i; n->col[N_SHIRT] = rr_shirts[i];
  do i = rnd_n(RR_HAIRS); while (i == last_hair); last_hair = i; n->col[N_HAIR] = rr_hairs[i];
  do i = rnd_n(8); while (i == last_style); last_style = i; n->style = i;
  static const u32 W_[] = {0x1d1f22, 0x2b2118, 0x22262a, 0x3a2a1a, 0x1a2a1a}, I_[] = {0x3b2a1a, 0x2b3a4a, 0x3a4a2a, 0x1a1410}, H_[] = {0x3a3328, 0x2a2e33, 0x4a3a22};
  n->waist = rnd_n(2); n->col[N_WAIST] = W_[rnd_n(5)]; n->col[N_IRIS] = I_[rnd_n(4)]; n->col[N_HAT] = H_[rnd_n(3)];
  i = rnd_n(5); n->facial = i < 2 ? 0 : i - 1;                     // none, stubble, beard, moustache
  n->nerve = rnd(.15f, 1);
  node(&n->root, NULL); node(&n->torso, &n->root); node(&n->neck, &n->torso); node(&n->head, &n->torso); node(&n->mouth, &n->head);
  n->torso.p = v3(0, .5f, NPC_Z); n->neck.p = v3(0, .62f, .01f); n->head.p = v3(0, .75f, .02f); n->head.s = v3(1.12f, 1.12f, 1.12f); n->mouth.p = v3(0, -.05f, .096f);
  for (int s = 0; s < 2; s++) { node(&n->eye[s], &n->head); node(&n->pupil[s], &n->eye[s]); node(&n->brow[s], &n->head); n->eye[s].p = v3((s ? 1 : -1) * .033f, .022f, .086f); n->pupil[s].p.z = .0082f; n->brow[s].p = v3((s ? 1 : -1) * .035f, .05f, .096f); }
  for (int s = 0; s < 2; s++) { Arm *a = s ? &n->L : &n->R; a->side = s ? 1 : -1; node(&a->H, &n->root); if (s) a->H.s.x = -1; a->curl = true; const Pose p = arm_rest(a); a->pos = p.p; a->q = p.q; }
  node(&n->cig, &n->R.H);
  n->blink = rnd(1, 3); n->look = v3(0, 1.24f, .8f); n->sway_ph = rnd(0, 6.28f); n->breath_ph = rnd(0, 6.28f); n->brow_asym = rnd(-1, 1);
  for (i = 0; i < 2; i++) { n->sweat_t[i] = i * 1.7f; n->sweat_x[i] = rnd(-.05f, .05f); }
  for (i = 0; i < 11; i++) {
    const float x = rnd(-.06f, .15f), y = rnd(.3f, .53f), R = y > .48f ? .176f : .197f, r = rnd(.025f, .06f), z = .645f * sqrtf(fmaxf(0, R * R - x * x)) - .002f;
    n->stain_at[i][0] = x; n->stain_at[i][1] = y; n->stain_at[i][2] = z; n->stain_at[i][3] = r; n->stain_at[i][4] = atan2f(x, z) * .8f;
  }
  for (i = 0; i < 5; i++) n->streak_len[i] = rnd(.08f, .14f);
  npc_rows(n);
}
void npc_shirts(void) {
  for (int i = 0; i < 5; i++) for (int j = 0; j < i; j++) if (npcs[i].on && npcs[j].on && npcs[i].col[N_SHIRT] == npcs[j].col[N_SHIRT]) {
    for (int c = 0; c < RR_SHIRTS; c++) { bool used = false; for (int k = 0; k < i; k++) if (npcs[k].on && npcs[k].col[N_SHIRT] == rr_shirts[c]) used = true; if (!used) { npcs[i].col[N_SHIRT] = rr_shirts[c]; npc_rows(&npcs[i]); break; } }
    break;
  }
}
static V3 shoulder(const Npc *n, const Arm *a) { return seat_pt(n, to_world(&n->torso, v3(a->side * .195f, .48f + n->shrug * .03f, 0))); }
static V3 elbow[5][2], hand_end[5][2], should[5][2];
static void solve(Npc *n, Arm *a, float t) {
  const float L1 = .31f, L2 = .33f; const int i = n - npcs, k = a->side > 0;
  const V3 S = shoulder(n, a), wr = wrist_of(a);
  a->H.p = a->pos; a->H.q = a->q;
  if (a->tremor > 0) a->H.p = vadd(a->H.p, vmul(v3(sinf(t * 31) * .6f + sinf(t * 17.3f), sinf(t * 27.1f + 1) + sinf(t * 13.7f) * .5f, sinf(t * 23.9f + 2)), a->tremor * .004f));
  V3 w = seat_pt(n, to_world(&a->H, wr)); float d = vlen(vsub(w, S));
  if (d > L1 + L2 - .005f) { a->H.p = vsub(a->H.p, vmul(vsub(w, S), 1 - (L1 + L2 - .005f) / d)); w = seat_pt(n, to_world(&a->H, wr)); d = vlen(vsub(w, S)); }
  const V3 dir = vunit(vsub(w, S)); const float q = (L1 * L1 - L2 * L2 + d * d) / (2 * d), h = sqrtf(fmaxf(0, L1 * L1 - q * q));
  V3 pole = vunit(v3(a->side * .6f, -1, -.35f)); pole = vunit(vmad(pole, dir, -vdot(pole, dir)));
  should[i][k] = S; elbow[i][k] = vmad(vmad(S, dir, q), pole, h); hand_end[i][k] = w;
}
void npc_update(Npc *n, float dt, float t) {
#define EASE(k) (1 - expf(-dt * (k)))
  if (n->alive) {
    const float a = vlen(vsub(n->R.pos, shoulder(n, &n->R))), b = vlen(vsub(n->L.pos, shoulder(n, &n->L))), f = n->fear;
    n->lean_to = clampf(((a > b ? a : b) - .46f) * 1.5f, 0, .42f) + n->lean_extra;
    n->lean += (n->lean_to - n->lean) * EASE(4);
    n->shrug += (n->shrug_to - n->shrug) * EASE(3);
    n->flinch = fmaxf(0, n->flinch - dt * 2.2f); const float fl = n->flinch * n->flinch;
    const float sway = sinf(t * .45f + n->sway_ph) * .012f * (.6f + f) + sinf(t * .17f + n->sway_ph * 2) * .008f;
    if (n->hold_breath) n->breathK = fminf(1, n->breathK + dt * 2);
    else { n->breathK = fmaxf(0, n->breathK - dt * 2.5f); n->breath_ph += dt * (1.6f + f * 2.8f) * (n->flinch > 0 ? 2 : 1); }
    const float breath = sinf(n->breath_ph) * (.012f + f * .022f) * (1 - n->breathK) + .025f * n->breathK;
    n->torso.q = q_xyz(n->lean + breath + n->shrug * .06f - .08f * fl, sway * .6f, sway); n->torso.p.y = .5f;
    const V3 want = vsub(seat_pt(n, n->look), seat_pt(n, to_world(&n->head, v3(0, 0, 0))));
    n->headX += (clampf(-atan2f(want.y, hypotf(want.x, want.z)), -.5f, .5f) - n->lean - n->headX) * EASE(5);
    n->headY += (clampf(atan2f(want.x, want.z), -.6f, .6f) - n->headY) * EASE(5);
    const float jit = f > .3f ? (sinf(t * 9) + sinf(t * 14.3f) * .5f) * f * .006f : 0;
    n->dead_rot[0] = n->headX + n->shrug * .12f - .14f * fl; n->dead_rot[1] = n->headY + .05f * fl; n->dead_rot[2] = sinf(t * .7f) * .03f + jit - n->away * .1f - .22f * fl;
    n->blink -= dt; float lid = 1; if (n->blink < .12f) lid = fabsf(n->blink - .06f) / .06f;
    if (n->blink < 0) n->blink = (rnd(0, 1) < f * .3f ? rnd(.15f, .3f) : rnd(.6f, 3.5f)) * (1 - f * .6f);
    n->wince = fmaxf(0, n->wince - dt * 1.6f);
    if (n->shut) lid = 0;
    lid = clampf(lid, .08f, 1) * (1 - n->wince * .85f);
    n->glance_t -= dt;
    if (n->glance_t < 0) { const bool dart = rnd(0, 1) < .25f + f * .6f; n->glance_to[0] = dart ? rnd(-1, 1) : 0; n->glance_to[1] = dart ? rnd(-.7f, .4f) : 0; n->glance_t = dart ? rnd(.15f, .9f) : rnd(.6f, 2.5f) * (1 - f * .5f); }
    for (int i = 0; i < 2; i++) n->glance[i] += (n->glance_to[i] - n->glance[i]) * EASE(18);
    const float wide = clampf(f - .3f, 0, .7f), w = .12f + f * .5f, asym = n->brow_asym * f * .12f;
    for (int i = 0; i < 2; i++) {
      n->eye[i].s = v3(1 + wide * .18f, fmaxf(.08f, lid) * (1 + wide * .3f), 1); n->pupil[i].p = v3(n->glance[0] * .0045f, n->glance[1] * .004f, .0082f); const float k = 1 + f * .3f; n->pupil[i].s = v3(k, k, k);
      n->brow[i].q = q_axis(v3(0, 0, 1), i ? -(w - asym) : w + asym); n->brow[i].p = v3((i ? 1 : -1) * (.035f - f * .004f), .05f + f * .008f + (i ? -1 : 1) * asym * .03f, .096f);
    }
    const float jaw = f > .55f ? fabsf(sinf(t * 21)) * (f - .55f) * 1.2f : 0, mut = n->mutter > 0 ? .4f + fabsf(sinf(t * 13)) * 1.6f : 0;
    n->mouth.s = v3(1 - n->lip * .2f + n->mouth_open * .1f, fmaxf(.35f, 1 + n->mouth_open * 2.5f + f * .8f + jaw + mut - n->lip * 1.2f), 1);
    if (n->swallow > 0) { n->swallow += dt * 2.2f; if (n->swallow >= 1) n->swallow = 0; } else if (f > .4f && rnd(0, 1) < dt * f * .25f) n->swallow = .01f;
    n->neck.p.y = .62f + sinf(n->swallow * PI_) * .014f;
    if (f > .4f) for (int i = 0; i < 2; i++) { n->sweat_t[i] += dt * .4f; if (fmodf(n->sweat_t[i], 1) < .02f) n->sweat_x[i] = rnd(-.055f, .055f); }
  } else {
    const float k = smoothf(n->slump);
    n->torso.q = q_xyz(n->lean * (1 - k) - .28f * k, .1f * k, -.4f * k); n->torso.p.y = .5f - .04f * k;
    n->dead_rot[0] += (-.45f * k - n->dead_rot[0]) * .1f; n->dead_rot[1] *= .95f; n->dead_rot[2] += (-.7f * k - n->dead_rot[2]) * .1f;
    n->mouth.s.y = 1 + 2 * k; n->eye[0].s.y = n->eye[1].s.y = .08f;
    n->drip_t -= dt;
    if (n->drip_t <= 0 && n->wound) { n->drip_t = rnd(.15f, .5f); drip(to_world(&n->head, v3(rnd(.02f, .09f), -.06f, rnd(-.02f, .04f)))); }
  }
  n->head.q = q_xyz(n->dead_rot[0], n->dead_rot[1], n->dead_rot[2]);
  solve(n, &n->R, t); solve(n, &n->L, t);
}

// ---------- drawing ----------
static Mtx view; static bool flat;                // flat: the shadows' turn
static float glim;                                // how bright what's already lit is
static int cur_how, cur_cap, cur_row, cur_alpha, cur_cull;
enum { H_RAMP, H_CAP, H_VTX, H_FLAT };
typedef struct { u8 how, cap, alpha; u32 col; } Look;
static Look look_of(int rc) {
  switch (rc) {
    case RC_STEEL: return (Look){H_CAP, 0, 255}; case RC_STEELDK: return (Look){H_CAP, 1, 255}; case RC_BRIGHT: return (Look){H_CAP, 2, 255}; case RC_BRASS: return (Look){H_CAP, 3, 255}; case RC_COIN: return (Look){H_CAP, 4, 255};
    case RC_CLEARGLASS: return (Look){H_CAP, 5, 90}; case RC_BEERRED: return (Look){H_CAP, 6, 255}; case RC_STUBBLE: return (Look){H_RAMP, 0, 140};
    case RC_BORE: return (Look){H_FLAT, 0, 255, 0x050505ff}; case RC_VTX: return (Look){H_VTX, 0, 255};
  }
  return (Look){H_RAMP, 0, 255};
}
static void konst(float r, float g, float b, float a) { GX_SetTevColor(GX_TEVREG0, (GXColor){clampf(r, 0, 1) * 255, clampf(g, 0, 1) * 255, clampf(b, 0, 1) * 255, clampf(a, 0, 1) * 255}); }
static void stages(int n) { GX_SetNumTevStages(n); for (int i = 0; i < n; i++) { GX_SetTevColorOp(GX_TEVSTAGE0 + i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GX_SetTevAlphaOp(GX_TEVSTAGE0 + i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GX_SetTevAlphaIn(GX_TEVSTAGE0 + i, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0); } }
static void unlit(void) { GX_SetNumChans(1); GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE); }
static void mode(int how) {
  if (how == cur_how) return;
  cur_how = how; cur_cap = cur_row = cur_alpha = -1;
  GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
  if (how == H_VTX) GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT); else GX_SetVtxDesc(GX_VA_NRM, GX_DIRECT);
  if (flat) return;
  stages(1);
  switch (how) {
    case H_RAMP:
      GX_SetNumChans(1); GX_SetNumTexGens(1);
      GX_SetChanCtrl(GX_COLOR0, GX_ENABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT0 | GX_LIGHT1 | GX_LIGHT2 | GX_LIGHT3, GX_DF_CLAMP, GX_AF_SPOT); GX_SetChanCtrl(GX_ALPHA0, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
      GX_SetChanMatColor(GX_COLOR0A0, (GXColor){255, 255, 255, 255});
      GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_SRTG, GX_TG_COLOR0, GX_IDENTITY); GX_LoadTexObj(&o_ramp, GX_TEXMAP0);
      GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0); GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC); break;
    case H_CAP: {
      static const Mtx ball = {{.49f, 0, 0, .5f}, {0, -.49f, 0, .5f}, {0, 0, 0, 1}};
      unlit(); GX_SetNumTexGens(1); GX_LoadTexMtxImm((MtxP)ball, GX_TEXMTX0, GX_MTX2x4);
      GX_SetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_NRM, GX_TEXMTX1, GX_TRUE, GX_DTTIDENTITY);
      GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLORNULL); GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_C0, GX_CC_TEXC, GX_CC_ZERO); break; }
    case H_VTX: unlit(); GX_SetNumTexGens(0); GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0); GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_C0, GX_CC_ZERO); GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_A0, GX_CA_ZERO); konst(glim, glim, glim, 1); break;
    default: unlit(); GX_SetNumTexGens(0); GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLORNULL); GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
  }
}
static void paint(int rc, const Npc *n, bool hand) {
  Look l = look_of(rc);
  if (W.rig_on || W.srig_on) if (n == (void *)1) { if (rc == RC_STEEL) l.cap = 7; if (rc == RC_STEELDK) l.cap = 8; }
  mode(l.how);
  if (flat) return;
  if (l.how == H_RAMP) {
    int y = rc;
    if (n > (Npc *)1) { const int b = NPC_ROW + (n - npcs) * 8; y = rc == RC_SKIN ? b + (hand ? N_SKIN2 : N_SKIN) : rc == RC_SHIRT ? b + N_SHIRT : rc == RC_HAIR ? b + N_HAIR : rc == RC_HAT ? b + N_HAT : rc == RC_WAIST ? b + N_WAIST : rc == RC_IRIS ? b + N_IRIS : rc; }
    if (y != cur_row) { cur_row = y; GX_SetChanAmbColor(GX_COLOR0A0, (GXColor){0, y * 2 + 1, 0, 0}); }
    if (l.alpha != cur_alpha) { cur_alpha = l.alpha; konst(0, 0, 0, l.alpha / 255.0f); }
  } else if (l.how == H_CAP) { if (cur_cap != l.cap) { cur_cap = l.cap; GX_LoadTexObj(&t_cap[l.cap].obj, GX_TEXMAP0); konst(glim, glim, glim, l.alpha / 255.0f); } }
  else if (l.how == H_FLAT) konst((l.col >> 24) / 255.0f, (l.col >> 16 & 255) / 255.0f, (l.col >> 8 & 255) / 255.0f, 1);
}
static void use(Mtx m) {
  Mtx e, n;
  guMtxConcat(view, m, e); GX_LoadPosMtxImm(e, GX_PNMTX0);
  const float det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
  const int cull = flat ? GX_CULL_NONE : det < 0 ? GX_CULL_BACK : GX_CULL_FRONT;      // the models go round the other way from what the GPU expects
  if (cull != cur_cull) GX_SetCullMode(cur_cull = cull);
  if (flat) return;
  for (int c = 0; c < 3; c++) { const float l = e[0][c] * e[0][c] + e[1][c] * e[1][c] + e[2][c] * e[2][c], k = l > 1e-12f ? 1 / sqrtf(l) : 0; for (int r = 0; r < 3; r++) n[r][c] = e[r][c] * k; }
  n[0][3] = n[1][3] = n[2][3] = 0;
  GX_LoadNrmMtxImm(n, GX_PNMTX0);
  Mtx t; static const Mtx ball = {{.49f, 0, 0, .5f}, {0, -.49f, 0, .5f}, {0, 0, 0, 1}};
  guMtxConcat((MtxP)ball, n, t); GX_LoadTexMtxImm(t, GX_TEXMTX1, GX_MTX3x4);
}
static void model(int rm, Mtx m, const Npc *n, bool hand) {
  use(m);
  for (int i = 0; i < rr_models[rm].n; i++) {
    const RrPart *p = &rr_parts[rr_models[rm].first + i]; const RrList *l = &rr_lists[p->list];
    paint(rm == RM_SHELL && p->mat == RC_LIVE && hand ? RC_BLANK : p->mat, n, hand);
    GX_SetVtxAttrFmt(p->mat == RC_VTX ? GX_VTXFMT2 : GX_VTXFMT1, GX_VA_POS, GX_POS_XYZ, GX_S16, l->frac);
    GX_CallDispList((void *)(models + l->at), l->len);
  }
}
static void at(int rm, const Node *nd, const Npc *n) { Mtx m; node_mtx(nd, m); model(rm, m, n, false); }
// a bone or sleeve of length one, put between two points
static void bone(int rm, const Mtx up, V3 a, V3 b, float fat, const Npc *n, bool hand) {
  const V3 d = vsub(b, a), y = vunit(d); V3 x = fabsf(y.y) > .99f ? vcross(v3(0, 0, 1), y) : vcross(y, v3(0, 1, 0)); x = vmul(vunit(x), fat); const V3 z = vcross(x, y), c = vlerp(a, b, .5f);
  Mtx m = {{x.x, d.x, z.x, c.x}, {x.y, d.y, z.y, c.y}, {x.z, d.z, z.z, c.z}}, r;
  if (up) { guMtxConcat((MtxP)up, m, r); model(rm, r, n, hand); } else model(rm, m, n, hand);
}
static void spot(int rm, const Mtx up, V3 p, const Npc *n, bool hand) { Mtx m = {{1, 0, 0, p.x}, {0, 1, 0, p.y}, {0, 0, 1, p.z}}, r; if (up) { guMtxConcat((MtxP)up, m, r); model(rm, r, n, hand); } else model(rm, m, n, hand); }
static void hand(Mtx m, const Npc *n, int grip, bool curl, float p) {
  const bool his = n > (Npc *)1; const float S = his ? 1.08f : 1;
  model(grip == GRIP ? (his ? RM_HAND_N : RM_HAND) : grip == PUMP ? (his ? RM_PUMP_N : RM_PUMP) : his ? RM_BAR_N : RM_BAR, m, n, true);
  if (grip != GRIP) return;
  V3 j[4] = {gpt(-.03f * S, -.006f * S, .012f * S), {-.021f, -.028f, .032f}, {-.009f, -.0352f + p * .001f, .03f - p * .007f}, {-.0035f, -.036f - p * .0015f, .016f - p * .0085f}};
  if (curl) { j[1] = gpt(-.024f * S, -.009f * S, .03f * S); j[2] = gpt(-.004f * S, -.011f * S, .034f * S); j[3] = gpt(.014f * S, -.012f * S, .027f * S); }
  for (int i = 0; i < 3; i++) bone((his ? RM_BONE0_N : RM_BONE0) + i, m, j[i], j[i + 1], 1, n, true);
  for (int i = 0; i < 4; i++) spot((his ? RM_JOINT0_N : RM_JOINT0) + i, m, j[i], n, true);
}
static void gun(const Gun *g, const Npc *n) { at(RM_GUN, &g->g, n); at(RM_GUN_CYL, &g->cyl, n); at(RM_GUN_HAMMER, &g->hammer, n); at(RM_GUN_TRIG, &g->trig, n); }
static void shotgun(const Shotgun *g, const Npc *n) { at(RM_SG, &g->g, n); at(RM_SG_BARREL, &g->barrel, n); at(RM_SG_TRIG, &g->trig, n); }
static void ball_at(const Node *up, V3 p, V3 s, float ry, int rm) { Node b; node(&b, (Node *)up); b.p = p; b.s = s; b.q = q_axis(UP, ry); at(rm, &b, NULL); }
static void cigarette(const Node *on, bool lit, const Npc *n) {
  at(RM_CIG, on, n); Mtx m; node_mtx(on, m); use(m); const RrPart *p = &rr_parts[rr_models[RM_EMBER].first]; mode(H_FLAT); if (!flat) { if (lit) konst(1, .35f, .08f, 1); else konst(.16f, .12f, .1f, 1); }
  GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_POS, GX_POS_XYZ, GX_S16, rr_lists[p->list].frac); GX_CallDispList((void *)(models + rr_lists[p->list].at), rr_lists[p->list].len);
}
static void person(Npc *n) {
  const int i = n - npcs; Mtx m, r;
  node_mtx(&n->root, r);
  if (!flat) {
    at(RM_TORSO, &n->torso, n); if (n->waist) at(RM_WAIST, &n->torso, n);
    at(RM_NECK, &n->neck, n); at(RM_HEAD, &n->head, n); at(RM_HAIR_SHORT + n->style, &n->head, n);
    for (int k = 0; k < 2; k++) { at(RM_EYE, &n->eye[k], n); at(RM_PUPIL, &n->pupil[k], n); at(RM_BROW, &n->brow[k], n); }
    at(RM_MOUTH, &n->mouth, n);
    if (n->facial) at(n->facial == 1 ? RM_STUBBLE : n->facial == 2 ? RM_BEARD : RM_MOUSTACHE, &n->head, n);
    if (n->alive && n->fear > .4f) for (int k = 0; k < 2; k++) { const float q = fmodf(n->sweat_t[k], 1); ball_at(&n->head, v3(n->sweat_x[k] + sinf(q * 5) * .004f, .06f - q * .13f, .083f + sinf(q * PI_) * .015f - (q > .5f ? (q - .5f) * .05f : 0)), v3(.3f, .45f, .3f), 0, RM_EYE); }
    if (n->wound) {
      ball_at(&n->head, v3(-.088f, .03f, .02f), v3(.0056f, .0168f, .0168f), 0, RM_BALL); ball_at(&n->head, v3(.086f, .035f, 0), v3(.0099f, .0286f, .0286f), 0, RM_BALL);
      static const float S[5][5] = {{-.09f, .028f, .025f, .004f, .01f}, {-.087f, .02f, .04f, .004f, .008f}, {.088f, .03f, .01f, .004f, .014f}, {-.05f, .03f, .08f, .007f, .004f}, {.06f, .03f, .07f, .007f, .004f}};
      for (int k = 0; k < 5; k++) { const float l = .0001f + n->streak * n->streak_len[k]; ball_at(&n->head, v3(S[k][0], S[k][1] - l / 2, S[k][2]), v3(S[k][3], l, S[k][4]), 0, RM_CUBE); }
      for (int k = 0; k < 11; k++) { const float q = clampf(n->stain * 1.8f - k * .08f, .0001f, 1), R = n->stain_at[k][3]; if (q > .001f) ball_at(&n->torso, v3(n->stain_at[k][0], n->stain_at[k][1], n->stain_at[k][2]), v3(R * q, R * q * 1.6f, R * q * .14f), n->stain_at[k][4], RM_BALL); }
    }
  }
  for (int k = 0; k < 2; k++) {
    Arm *a = k ? &n->L : &n->R;
    bone(RM_ARM_UP, r, should[i][k], elbow[i][k], 1, n, false); bone(RM_ARM_FO, r, elbow[i][k], hand_end[i][k], 1, n, false);
    spot(RM_ARM_SH, r, should[i][k], n, false); spot(RM_ARM_EL, r, elbow[i][k], n, false);
    node_mtx(&a->H, m); hand(m, n, a->grip, a->curl, a->trig);
  }
  if (n->smoking) cigarette(&n->cig, n->lit, n);
}
static void shell(const Shell *s) {
  Node b; node(&b, NULL); b.p = s->p; b.q = q_xyz(s->r.x, s->r.y, s->r.z); b.s = v3(s->s, s->s, s->s);
  Mtx m; node_mtx(&b, m); model(RM_SHELL, m, NULL, !s->live);
}
static void on_the_table(void) {
  if (W.tgun_on) gun(&W.tgun, NULL);
  if (W.sg_on) shotgun(&W.sg, NULL);
  for (int i = 0; i < 8; i++) if (W.shown[i].on) shell(&W.shown[i]);
  for (int i = 0; i < SHELLS; i++) if (W.flying[i].on) shell(&W.flying[i]);
  for (int k = 0; k < 6; k++) for (int i = 0; i < 8; i++) if (W.item[k][i].on) { Node b; node(&b, NULL); b.p = W.item[k][i].p; b.q = q_axis(UP, W.item[k][i].ry); Mtx m; node_mtx(&b, m); model(RM_IT_GLASS + W.item[k][i].kind, m, NULL, false); }
}
static void coin_mtx(Mtx m) {
  Node b; node(&b, NULL); const float st = fabsf(sinf(W.coin.theta)), ct = fabsf(cosf(W.coin.theta)); const float t = gFrame / 60.0f;
  b.p = v3(COIN_X, TOP + .034f * st + .002f * ct + .0005f, COIN_Z); if (W.coin.phase == COIN_SPIN) { b.p.x += sinf(t * 1.3f) * .012f; b.p.z += cosf(t * 1.1f) * .01f; }
  b.q = q_mul(q_axis(UP, W.coin.phi), q_axis(v3(1, 0, 0), W.coin.theta)); node_mtx(&b, m);
}

static void rough(bool col, int tex) {            // corners sent one at a time: VTXFMT3
  GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); if (col) GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT); for (int i = 0; i < tex; i++) GX_SetVtxDesc(GX_VA_TEX0 + i, GX_DIRECT);
  GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_POS, GX_POS_XYZ, GX_F32, 0); GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0); GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0); GX_SetVtxAttrFmt(GX_VTXFMT3, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
  cur_how = -1; cur_cull = -1;
}
static void plain_view(void) { GX_LoadPosMtxImm(view, GX_PNMTX0); }
// what the page lit for us: a picture of the light, and one of how the surface differs from its average
static void surface(Tex *map, Tex *li, bool shaded) {
  GX_SetCullMode(GX_CULL_NONE); cur_cull = -1;
  unlit(); GX_SetNumTexGens(3); GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY); for (int i = 1; i < 3; i++) GX_SetTexCoordGen(GX_TEXCOORD0 + i, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY);      // one each: the two pictures aren't the same size
  GX_LoadTexObj(&li->obj, GX_TEXMAP1); if (map) GX_LoadTexObj(&map->obj, GX_TEXMAP0); GX_LoadTexObj(&o_shade, GX_TEXMAP2);
  const int n = 2 + (map != NULL) + shaded; int s = 0;
  stages(n);
  GX_SetTevOrder(s, GX_TEXCOORD1, GX_TEXMAP1, GX_COLORNULL); GX_SetTevColorIn(s++, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
  if (shaded) { GX_SetTevOrder(s, GX_TEXCOORD2, GX_TEXMAP2, GX_COLORNULL); GX_SetTevColorIn(s++, GX_CC_CPREV, GX_CC_ZERO, GX_CC_TEXC, GX_CC_ZERO); }
  if (map) { GX_SetTevOrder(s, GX_TEXCOORD0, GX_TEXMAP0, GX_COLORNULL); GX_SetTevColorIn(s, GX_CC_ZERO, GX_CC_CPREV, GX_CC_TEXC, GX_CC_ZERO); GX_SetTevColorOp(s++, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV); }
  GX_SetTevOrder(s, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLORNULL); GX_SetTevColorIn(s, GX_CC_ZERO, GX_CC_CPREV, GX_CC_C0, GX_CC_ZERO);
  konst(glim, glim, glim, 1);
}
static void quad(V3 c, V3 r, V3 u, bool two) {    // its middle, and half its width and height
  static const s8 K[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
  GX_Begin(GX_QUADS, GX_VTXFMT3, 4);
  for (int i = 0; i < 4; i++) { const V3 p = vmad(vmad(c, r, K[i][0]), u, K[i][1]); GX_Position3f32(p.x, p.y, p.z); for (int k = 0; k <= two; k++) GX_TexCoord2f32((K[i][0] + 1) / 2.0f, (1 - K[i][1]) / 2.0f); }
  GX_End();
}
static void room(void) {
  Tex *l = t_light[W.party]; const float hw = 2.6f, hd = 2.7f;
  rough(false, 2); plain_view();
  surface(&t_map[2], &l[5], false); quad(v3(0, 0, 0), v3(hw, 0, 0), v3(0, 0, -hd), true);
  surface(&t_map[3], &l[6], false); quad(v3(0, 3, 0), v3(hw, 0, 0), v3(0, 0, hd), true);
  surface(&t_map[1], &l[1], false); quad(v3(0, 1.5f, -hd), v3(hw, 0, 0), v3(0, 1.5f, 0), true);
  surface(&t_map[1], &l[2], false); quad(v3(0, 1.5f, hd), v3(-hw, 0, 0), v3(0, 1.5f, 0), true);
  surface(&t_map[1], &l[3], false); quad(v3(-hw, 1.5f, 0), v3(0, 0, -hd), v3(0, 1.5f, 0), true);
  surface(&t_map[1], &l[4], false); quad(v3(hw, 1.5f, 0), v3(0, 0, hd), v3(0, 1.5f, 0), true);
  surface(NULL, &l[7], false); quad(v3(-1.25f, 1.025f, -hd + .051f), v3(.45f, 0, 0), v3(0, 1.025f, 0), true);
  surface(NULL, &t_clock, false); quad(v3(hw - .03f - .036f, 2.1f, -.9f), v3(0, 0, .15f), v3(0, .15f, 0), true);
  surface(&t_map[0], &l[0], true);
  if (!W.party) quad(v3(0, TOP, 0), v3(.65f, 0, 0), v3(0, 0, -.42f), true);
  else {
    GX_Begin(GX_QUADS, GX_VTXFMT3, 28 * 4);       // in slices from side to side
    for (int i = 0; i < 28; i++) for (int c = 0; c < 4; c++) { const float a = (i + (c == 1 || c == 2)) * PI_ / 28, x = c < 2 ? -sinf(a) : sinf(a), z = -cosf(a); GX_Position3f32(x * W.R, TOP, z * W.R); GX_TexCoord2f32(.5f + z / 2, .5f - x / 2); GX_TexCoord2f32(.5f + x / 2, .5f + z / 2); }
    GX_End();
  }
  cur_how = -1;
}

// ---------- shadows on the table, seen from the bulb ----------
static V3 bulb(void) { return vadd(LAMP_AT, q_rot(q_xyz(W.lamp_ax, 0, W.lamp_az), v3(0, -BULB, 0))); }
void rr3_shadows(void) {
  if (!shade) return;
  const V3 B = bulb(); const float w = W.party ? W.R : .65f, d = W.party ? W.R : .42f, h = B.y - TOP, n = .15f, k = n / h; const int H = W.party ? 256 : 160;
  Mtx44 p; Mtx keep; memcpy(keep, view, sizeof keep);
  guFrustum(p, (d + B.z) * k, -(d - B.z) * k, (-w - B.x) * k, (w - B.x) * k, n, h - .001f);
  const Mtx v = {{1, 0, 0, -B.x}, {0, 0, -1, B.z}, {0, 1, 0, -B.y}}; memcpy(view, v, sizeof view);
  flat = true; cur_how = -1; cur_cull = -1;
  GX_SetViewport(0, 0, SW, H, 0, 1); GX_SetScissor(0, 0, SW, H); GX_LoadProjectionMtx(p, GX_PERSPECTIVE);
  GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE); GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR); GX_SetCullMode(GX_CULL_NONE);
  GX_SetCurrentMtx(GX_PNMTX0);
  unlit(); GX_SetNumTexGens(0); stages(1); GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLORNULL); GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0); konst(0, 0, 0, 1);
  rough(false, 0); { Mtx i; guMtxIdentity(i); use(i); GX_Begin(GX_QUADS, GX_VTXFMT3, 4); GX_Position3f32(-w * 2, TOP + .002f, -d * 2); GX_Position3f32(w * 2, TOP + .002f, -d * 2); GX_Position3f32(w * 2, TOP + .002f, d * 2); GX_Position3f32(-w * 2, TOP + .002f, d * 2); GX_End(); }
  GX_SetScissor(2, 2, SW - 4, H - 4); konst(.74f, .74f, .74f, 1); cur_how = -1;
  GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_NRM, GX_NRM_XYZ, GX_S8, 6); GX_SetVtxAttrFmt(GX_VTXFMT2, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
  for (int i = 0; i < 5; i++) if (npcs[i].on) person(&npcs[i]);
  on_the_table();
  if (W.coin.phase) { Mtx m; coin_mtx(m); model(RM_COIN, m, NULL, false); }
  GX_InitTexObj(&o_shade, shade, SW, H, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
  gfx_grab(shade, SW, H, 0x050403ff);
  flat = false; memcpy(view, keep, sizeof view); cur_how = -1;
}

// ---------- drops, smoke and dust ----------
typedef struct { V3 p, v; float life, s; } Drop;
typedef struct { V3 p, v; float t, life, size; bool on; } Puff;
static Drop drops[160]; static Puff puffs[24]; static V3 dust[200]; static float smoke_t[9]; static bool dusty;
void burst(V3 p, V3 d) { for (int i = 0; i < 160; i++) drops[i] = (Drop){p, vadd(vmul(d, rnd(1.5f, 5)), v3(rnd(-1, 1), rnd(-.4f, 1.3f), rnd(-1.6f, .5f))), rnd(.5f, 1.4f), rnd(.6f, 2.6f) * .006f}; }
void drip(V3 p) { for (int i = 0; i < 160; i++) if (drops[i].life <= 0) { drops[i] = (Drop){p, v3(rnd(-.05f, .05f), -.2f, rnd(-.05f, .05f)), 2, .006f}; return; } }
void puff(V3 p, V3 v, float size, float life) { for (int i = 0; i < 24; i++) if (!puffs[i].on) { puffs[i] = (Puff){p, v, 0, life, size, true}; return; } }
void clear_bits(void) { memset(drops, 0, sizeof drops); memset(puffs, 0, sizeof puffs); }
bool on_table(V3 p) { return W.party ? hypotf(p.x, p.z) < W.R : fabsf(p.x) < .65f && fabsf(p.z) < .42f; }
static V3 right_, up_;
static void card(V3 p, float w, float h, Col c) {
  const V3 r = vmul(right_, w / 2), u = vmul(up_, h / 2); static const s8 K[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
  for (int i = 0; i < 4; i++) { const V3 q = vmad(vmad(p, r, K[i][0]), u, K[i][1]); GX_Position3f32(q.x, q.y, q.z); GX_Color1u32(c); GX_TexCoord2f32((K[i][0] + 1) / 2.0f, (1 - K[i][1]) / 2.0f); }
}
static void cards(Tex *t, bool add) {             // colour from each corner, the picture says how much
  rough(true, 1); plain_view(); GX_SetCullMode(GX_CULL_NONE); unlit(); GX_SetNumTexGens(1); GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY); GX_LoadTexObj(&t->obj, GX_TEXMAP0); stages(1);
  GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0); GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC); GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA, GX_CA_ZERO);
  GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, add ? GX_BL_ONE : GX_BL_INVSRCALPHA, GX_LO_CLEAR); GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
}
static void decal(Tex *t, V3 c, V3 r, V3 u, u32 rgb, float a) {
  if (a <= 0) return;
  cards(t, false); const Col k = rgb << 8 | (int)(clampf(a, 0, 1) * 255); static const s8 K[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
  GX_Begin(GX_QUADS, GX_VTXFMT3, 4); for (int i = 0; i < 4; i++) { const V3 q = vmad(vmad(c, r, K[i][0]), u, K[i][1]); GX_Position3f32(q.x, q.y, q.z); GX_Color1u32(k); GX_TexCoord2f32((K[i][0] + 1) / 2.0f, (1 - K[i][1]) / 2.0f); } GX_End();
}
static void bits(float dt, float t) {
  int n = 0;
  right_ = q_rot(W.cam.q, v3(1, 0, 0)); up_ = q_rot(W.cam.q, UP);
  if (W.wall_on) decal(&t_bwall, v3(.55f, 1.3f, -2.69f), v3(.8f, 0, 0), v3(0, .8f, 0), 0x52080c, W.wall_op);
  if (W.pool_on) decal(&t_bpool, W.pool_at, v3(.4f * W.pool_s, 0, 0), v3(0, 0, -.4f * W.pool_s), 0x24020a, .9f);
  if (W.table_on) decal(&t_btable, v3(.28f, TOP + .0015f, -.25f), v3(.45f * W.table_s, 0, 0), v3(0, 0, -.45f * W.table_s), 0x470707, W.table_op);
  for (int i = 0; i < 160; i++) if (drops[i].life > 0) n++;
  if (n) {
    cards(&t_bpool, false); GX_Begin(GX_QUADS, GX_VTXFMT3, n * 4);
    for (int i = 0; i < 160; i++) if (drops[i].life > 0) card(drops[i].p, drops[i].s * 2, drops[i].s * 2.4f, i % 3 ? 0x3a0206ff : 0x6a0810ff);
    GX_End();
  }
  for (int i = 0; i < 160; i++) { Drop *d = &drops[i]; if (d->life <= 0) continue; d->life -= dt; d->v.y -= 9.8f * dt; d->p = vmad(d->p, d->v, dt); if ((d->p.y < TOP + .003f && d->p.y > TOP - .1f && on_table(d->p)) || d->p.y < .01f) d->life = 0; }
  if (!W.party) {                                 // the cigarette in the ashtray
    const V3 o = v3(.44f + .03f + .0579f, TOP + .0162f, -.2f - .0316f);
    cards(&t_smoke, false); GX_Begin(GX_QUADS, GX_VTXFMT3, 36);
    for (int i = 0; i < 9; i++) { smoke_t[i] = fmodf(smoke_t[i] + dt, 4); const float k = fmodf(smoke_t[i] / 4 + i / 9.0f, 1); card(vadd(o, v3(sinf(k * 7 + t * .5f) * .04f * k, k * .7f, cosf(k * 5) * .03f * k)), .03f + k * .22f, .03f + k * .22f, 0xa89d8d00u | (int)(sinf(k * PI_) * .18f * glim * 255)); }
    GX_End();
  }
  n = 0; for (int i = 0; i < 24; i++) n += puffs[i].on;
  if (n) {
    cards(&t_smoke, false); GX_Begin(GX_QUADS, GX_VTXFMT3, n * 4);
    for (int i = 0; i < 24; i++) if (puffs[i].on) { Puff *f = &puffs[i]; const float k = f->t / f->life; card(f->p, f->size * (1 + k * 4), f->size * (1 + k * 4), 0xc8beaf00u | (int)(sinf(fminf(1, k) * PI_) * .5f * 255)); }
    GX_End();
    for (int i = 0; i < 24; i++) if (puffs[i].on) { Puff *f = &puffs[i]; f->t += dt; f->p = vmad(f->p, f->v, dt); f->v = vmul(f->v, 1 - dt * .8f); f->v.y += dt * .05f; if (f->t >= f->life) f->on = false; }
  }
  if (W.mist_on && W.mist_op > 0) { cards(&t_smoke, false); GX_Begin(GX_QUADS, GX_VTXFMT3, 4); card(W.mist_at, W.mist, W.mist, 0x78000600u | (int)(W.mist_op * 255)); GX_End(); }
  if (!dusty) { dusty = true; for (int i = 0; i < 200; i++) { const float a = rnd(0, 6.283f), y = rnd(.85f, 1.95f), r = sqrtf(rnd(0, 1)) * (2 - y) * .9f; dust[i] = v3(cosf(a) * r, y, sinf(a) * r - .05f); } }
  cards(&t_glow, true); GX_Begin(GX_QUADS, GX_VTXFMT3, 804);
  for (int i = 0; i < 200; i++) { dust[i].y += sinf(t * .3f + i) * .0004f; dust[i].x += cosf(t * .2f + i * 1.3f) * .0003f; card(dust[i], .012f, .012f, 0xffd9a800u | (int)(.4f * glim * 255)); }
  card(bulb(), .5f, .5f, 0xffe0a800u | (int)(clampf(.8f * W.flick, 0, 1) * 255));
  GX_End();
  if (W.flame_on) { GX_Begin(GX_QUADS, GX_VTXFMT3, 4); card(W.flame, .03f, .05f, 0xffa040ff); GX_End(); }
}

// ---------- the whole picture ----------
static void lights(void) {
  GXLightObj l; V3 b = bulb(), d = q_rot(q_xyz(W.lamp_ax, 0, W.lamp_az), v3(0, -1, 0)), p; const float k = W.flick * (1 - W.dark * .45f) * (1 - W.dark * .3f);
#define VIEW(v) guVecMultiply(view, (guVector *)&(v), (guVector *)&p)
  memset(&l, 0, sizeof l);
  VIEW(b); GX_InitLightPos(&l, p.x, p.y, p.z); guVector dv; guVecMultiplySR(view, (guVector *)&d, &dv); GX_InitLightDir(&l, dv.x, dv.y, dv.z);
  GX_InitLightColor(&l, (GXColor){clampf(3.4f / EMAX * k, 0, 1) * 255, 0, 0, 255});
  const float over = fmaxf(1, 3.4f / EMAX * k);   // brighter than a light can be: it shines through a wider gap instead
  if (W.party) GX_InitLightAttn(&l, -3.301f * over, 8.205f * over, -3.874f * over, 1, .22f, .1f); else GX_InitLightAttn(&l, -6.914f * over, 14.915f * over, -6.98f * over, 1, .22f, .1f);
  GX_LoadLightObj(&l, GX_LIGHT0);
  b.y += .06f; VIEW(b); GX_InitLightPos(&l, p.x, p.y, p.z); GX_InitLightColor(&l, (GXColor){.2f / EMAX * k * 255, 0, 0, 255}); GX_InitLightAttn(&l, 1, 0, 0, 1, .22f, .1f); GX_LoadLightObj(&l, GX_LIGHT1);
  VIEW(W.flash_at); GX_InitLightPos(&l, p.x, p.y, p.z); GX_InitLightColor(&l, (GXColor){clampf(W.flash / EMAX, 0, 1) * 255, 0, 0, 255}); GX_InitLightAttn(&l, 1, 0, 0, 1, .5f, 1); GX_LoadLightObj(&l, GX_LIGHT2);
  GX_InitLightPos(&l, .15f, .25f, -.2f); GX_InitLightColor(&l, (GXColor){.35f / EMAX * 255, 0, 0, 255}); GX_InitLightAttn(&l, 1, 0, 0, 1, 0, 9); GX_LoadLightObj(&l, GX_LIGHT3);
}
static void my_arm(const Node *on, bool mirror, int grip, V3 e, bool bar) {
  const float *a = rr_wrist[grip][0], *b = rr_wrist[grip][1]; (void)bar;
  V3 w = v3(mirror ? -a[0] : a[0], a[1], a[2]), w0 = v3(mirror ? -b[0] : b[0], b[1], b[2]);
  w = to_local(&W.cam, to_world(on, w)); w0 = to_local(&W.cam, to_world(on, w0));
  const V3 d = vunit(vsub(e, w)), c0 = vmad(w, d, .03f); Mtx m; node_mtx(&W.cam, m);
  bone(RM_MY_ARM, m, w0, c0, 1, (Npc *)1, false); bone(RM_MY_CUFF, m, c0, vmad(w, d, .075f), 1, (Npc *)1, false); bone(RM_MY_SLEEVE, m, vmad(w, d, .07f), e, 1, (Npc *)1, false);
}
void rr3_camera(float dt, float t) {
  W.look = vlerp(W.look, W.look_to, EASE(3.2f)); W.roll += (W.roll_to - W.roll) * EASE(3); W.fov += (W.fov_to - W.fov) * EASE(2.5f);
  const V3 p = W.mode == CAM_TITLE ? v3(1.7f + sinf(t * .13f) * .25f, 1.75f + sinf(t * .21f) * .05f, 1.45f + cosf(t * .13f) * .2f) : W.pos;
  W.cam.p = p; const V3 b = vunit(vsub(p, W.look)), r = vunit(vcross(UP, b)); Qt q = q_mul(q_basis(r, vcross(b, r), b), q_axis(v3(0, 0, 1), W.roll));
  const float A = W.shake * (.0012f + W.stress * W.stress * .012f + W.hold * .01f) + W.kick * .05f;
  const float sx = (sinf(t * 7.3f) + .6f * sinf(t * 13.1f + 1) + .35f * sinf(t * 23.7f + 2)) / 1.95f, sy = (sinf(t * 6.1f + 4) + .6f * sinf(t * 11.7f + 3) + .35f * sinf(t * 21.3f + 5)) / 1.95f, sz = sinf(t * 5.3f + 2) * .5f + sinf(t * 17.9f) * .3f;
  q = q_mul(q_mul(q_mul(q, q_axis(v3(1, 0, 0), sx * A)), q_axis(UP, sy * A)), q_axis(v3(0, 0, 1), sz * A * .6f));
  W.cam.q = q; W.kick = fmaxf(0, W.kick - dt * 2.5f);
  const float base = gW > 700 ? 62 : 2 * atanf(tanf(31 * PI_ / 180) * 1.35f / (640 / 480.0f)) * 180 / PI_;
  W.real_fov = W.fov * (base / 62) - W.hold * 3 - W.stress * 2;
}
void rr3_draw(float dt, float t) {
  Mtx44 p; Mtx c, one;
  glim = powf(clampf(W.flick * (1 - W.dark * .45f) * (1 - W.dark * .3f) + W.flash * .06f, .001f, 1), 1 / 2.2f);
  node_mtx(&W.cam, c); guMtxInverse(c, view);
  gfx_solid(0, 0, gW, GH);
  guPerspective(p, W.real_fov, gW / GH, .02f, 12); GX_LoadProjectionMtx(p, GX_PERSPECTIVE);
  GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE); GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR); GX_SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0); GX_SetCurrentMtx(GX_PNMTX0);
  GX_SetFog(GX_FOG_PERSP_EXP2, 0, 18.1f, .02f, 12, (GXColor){4, 3, 2, 255});
  room(); lights();
  GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_NRM, GX_NRM_XYZ, GX_S8, 6); GX_SetVtxAttrFmt(GX_VTXFMT2, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
  cur_how = cur_cull = -1; guMtxIdentity(one);
  model(W.party ? RM_ROOM_B : RM_ROOM_A, one, NULL, false);
  if (W.party) { Mtx s; guMtxScale(s, W.R / .62f, 1, W.R / .62f); model(RM_ROUND, s, NULL, false); } else model(RM_PROPS_A, one, NULL, false);
  { Node l; node(&l, NULL); l.p = LAMP_AT; l.q = q_xyz(W.lamp_ax, 0, W.lamp_az); at(RM_LAMP, &l, NULL); Node b = l; b.up = &l; b.p = v3(0, -BULB - .01f, 0); b.q = Q1; b.s = v3(.035f, .035f, .035f); Mtx m; node_mtx(&b, m); use(m); mode(H_FLAT); const float li = .25f + .75f * W.flick; konst(li, li * .97f, li * .86f, 1); const RrList *q = &rr_lists[rr_parts[rr_models[RM_BALL].first].list]; GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_POS, GX_POS_XYZ, GX_S16, q->frac); GX_CallDispList((void *)(models + q->at), q->len); }
  { time_t n = time(NULL); const struct tm *h = localtime(&n); const float s = h->tm_sec, mi = h->tm_min + s / 60, ho = h->tm_hour % 12 + mi / 60; Node ck; node(&ck, NULL); ck.p = v3(2.57f, 2.1f, -.9f); ck.q = q_axis(UP, -PI_ / 2);
    const float A[3] = {ho / 12, mi / 60, s / 60}, L[3] = {.09f, .13f, .14f}, F[3] = {.012f, .008f, .003f};
    for (int i = 0; i < 3; i++) { Node g; node(&g, &ck); g.p.z = .04f; g.q = q_axis(v3(0, 0, 1), -A[i] * 2 * PI_); Node b; node(&b, &g); b.p.y = L[i] / 2 - .015f; b.s = v3(F[i], L[i], .004f); Mtx m; node_mtx(&b, m); use(m); mode(H_FLAT); konst(.02f, .015f, .012f, 1); const RrList *q = &rr_lists[rr_parts[rr_models[RM_CUBE].first].list]; GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_POS, GX_POS_XYZ, GX_S16, q->frac); GX_CallDispList((void *)(models + q->at), q->len); } }
  GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
  for (int i = 0; i < 5; i++) if (npcs[i].on) { Node ch; node(&ch, &npcs[i].root); ch.p.z = NPC_Z - .04f; at(RM_CHAIR, &ch, NULL); person(&npcs[i]); }
  on_the_table();
  if (W.coin.phase) {
    Mtx m, e; coin_mtx(m); model(RM_COIN, m, NULL, false);
    guMtxConcat(view, m, e); rough(false, 1); GX_LoadPosMtxImm(e, GX_PNMTX0); GX_SetCullMode(GX_CULL_NONE); unlit(); GX_SetNumTexGens(1); GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY); stages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLORNULL); GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_C0, GX_CC_ZERO);
    for (int s = 0; s < 2; s++) {
      const V3 n = q_rot(q_mul(q_axis(UP, W.coin.phi), q_axis(v3(1, 0, 0), W.coin.theta)), v3(0, s ? -1 : 1, 0)); const float k = glim * (.55f + .5f * fabsf(n.y)); konst(k, k * .97f, k * .9f, 1);
      GX_LoadTexObj(s ? &t_tails.obj : &t_heads.obj, GX_TEXMAP0); GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT3, 38);
      for (int i = -1; i <= 36; i++) { const float a = i * PI_ / 18, x = i < 0 ? 0 : sinf(a), z = i < 0 ? 0 : cosf(a); GX_Position3f32(x * .0338f, s ? -.00215f : .00215f, z * .0338f); GX_TexCoord2f32(.5f + z / 2, .5f - (s ? -x : x) / 2); }
      GX_End();
    }
    cur_how = cur_cull = -1;
  }
  GX_SetVtxAttrFmt(GX_VTXFMT1, GX_VA_NRM, GX_NRM_XYZ, GX_S8, 6);
  if (W.rig_on) {
    Mtx m; gun(&W.fgun, (Npc *)1); node_mtx(&W.rig, m); hand(m, (Npc *)1, GRIP, false, W.my_trig);
    const float asp = gW / GH; my_arm(&W.rig, false, 0, v3(.2f + .12f * fminf(1.8f, asp), -.42f, -.08f), false);
  }
  if (W.srig_on) {
    Mtx m; shotgun(&W.fsg, (Npc *)1); Node l, r; node(&r, W.srig_self ? &W.fsg.aP : &W.fsg.aR); node(&l, W.srig_self ? &W.fsg.aF : &W.fsg.aP); l.s.x = -1;
    node_mtx(&r, m); hand(m, (Npc *)1, W.srig_self ? PUMP : GRIP, false, W.sg_trig); node_mtx(&l, m); hand(m, (Npc *)1, W.srig_self ? BARREL : PUMP, false, 0);
    my_arm(&r, false, W.srig_self ? 1 : 0, v3(.3f, -.6f, .05f), false); my_arm(&l, false, W.srig_self ? 2 : 1, v3(-.26f, -.6f, 0), false);
  }
  if (W.crig_on) { Mtx m; node_mtx(&W.crig, m); hand(m, (Npc *)1, GRIP, true, 0); Node c2; node(&c2, &W.crig); c2.p = v3(-.004f, -.028f, .034f); cigarette(&c2, W.cig_lit, (Npc *)1); my_arm(&W.crig, false, 0, v3(.32f, -.6f, .05f), false); }
  GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE); cur_how = cur_cull = -1;
  model(W.party ? RM_GLASS_B : RM_GLASS_A, one, NULL, false);
  bits(dt, t);
  GX_SetFog(GX_FOG_NONE, 0, 1, .1f, 1, (GXColor){0, 0, 0, 0});
  GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
  gfx_flat();
}
void lamp_kick(float s) { W.lamp_vx += rnd(-s, s); W.lamp_vz += rnd(-s, s); }
