#include "rrgame.h"
#include "pack.h"
#include "rules.h"
#include "input.h"
#include "net.h"
#include <malloc.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define AFK 30

Hud H; Buck B; RrState rr_state; bool rr_paused;
static float gt; static int rounds; static bool online;       // game time; turns so far; against real people
void snd(const char *n, float g) {
  static const struct { const char *n; int t; } B[] = {{"near", 36}, {"boom", 16}, {"shot", 16}, {"dry", 3}, {"zap", 20}};
  for (int i = 0; i < 5; i++) if (!strcmp(n, B[i].n)) for (int k = 0; k < 4; k++) rumble(k, B[i].t);
  pack_sfx(n, clampf(g, 0, 1) * 255 * R.vol / 100);
}

// ---------- a script that can wait: it has a stack of its own ----------
static jmp_buf out_, in_; static u8 *stack; static int running; static void (*script)(void);
static void __attribute__((noreturn)) enter(void) { script(); running = 0; longjmp(out_, 1); __builtin_unreachable(); }
static void __attribute__((noinline)) leap(void) {
  u32 *sp = (u32 *)((u32)(stack + 96 * 1024 - 64) & ~15u); sp[0] = sp[1] = 0;
  asm volatile("mr 1,%0; mtctr %1; bctrl" : : "b"(sp), "r"(enter) : "ctr", "lr", "memory"); __builtin_unreachable();
}
static void run(void (*f)(void)) { if (!stack) stack = memalign(32, 96 * 1024); script = f; running = stack ? 1 : 0; }
static void __attribute__((noinline)) go_on(void) { if (!running) return; if (setjmp(out_)) return; if (running == 1) { running = 2; leap(); } longjmp(in_, 1); }
static void __attribute__((noinline)) yield(void) { if (!setjmp(in_)) longjmp(out_, 1); }
static void wait_(float s) { const float a = gt + s; while (gt < a) yield(); }

// ---------- what goes on meanwhile ----------
typedef enum { LINEAR, IN_OUT, OUT_, IN_ } Ease;
typedef void (*Step)(float k, float r, void *c);
typedef struct { bool on; float t0, dur; Ease e; Step f; u8 c[112] __attribute__((aligned(8))); int id; } Tween;
typedef struct { bool on; float at; void (*f)(void *); void *a; } Later;
static Tween tws[64]; static Later later[32]; static int ids;
static float ease(Ease e, float t) { switch (e) { case IN_OUT: return t < .5f ? 4 * t * t * t : 1 - powf(-2 * t + 2, 3) / 2; case OUT_: return 1 - powf(1 - clampf(t, 0, 1), 3); case IN_: return powf(clampf(t, 0, 1), 3); default: return t; } }
static int tween(float dur, Step f, const void *c, int n, Ease e) {
  for (int i = 0; i < 64; i++) if (!tws[i].on) { Tween *t = &tws[i]; t->on = true; t->t0 = gt; t->dur = dur < .001f ? .001f : dur; t->f = f; t->e = e; t->id = ++ids; if (n) memcpy(t->c, c, n); f(ease(e, 0), 0, t->c); return t->id; }
  return 0;
}
static void done(int id) { for (;;) { bool on = false; for (int i = 0; i < 64; i++) if (tws[i].on && tws[i].id == id) on = true; if (!on) return; yield(); } }
static void after(float s, void (*f)(void *), void *a) { for (int i = 0; i < 32; i++) if (!later[i].on) { later[i] = (Later){true, gt + s, f, a}; return; } }
static void step_time(void) {
  for (int i = 0; i < 32; i++) if (later[i].on && gt >= later[i].at) { later[i].on = false; later[i].f(later[i].a); }
  for (int i = 0; i < 64; i++) if (tws[i].on) { Tween *t = &tws[i]; const float k = clampf((gt - t->t0) / t->dur, 0, 1); if (k >= 1) t->on = false; t->f(ease(t->e, k), k, t->c); }
}
static void stop_all(void) { running = 0; memset(tws, 0, sizeof tws); memset(later, 0, sizeof later); H.opts = 0; H.chips = false; H.hold = false; }

typedef struct { Node *n; Pose a, b; } CMove;
static void s_move(float k, float r, void *c) { CMove *m = c; (void)r; m->n->p = vlerp(m->a.p, m->b.p, k); m->n->q = q_slerp(m->a.q, m->b.q, k); }
static int move(Node *n, Pose b, float d, Ease e) { const CMove m = {n, {n->p, n->q}, b}; return tween(d, s_move, &m, sizeof m, e); }
typedef struct { float *v, a, b; } CNum;
static void s_num(float k, float r, void *c) { CNum *m = c; (void)r; *m->v = lerpf(m->a, m->b, k); }
static int slide(float *v, float a, float b, float d, Ease e) { const CNum m = {v, a, b}; return tween(d, s_num, &m, sizeof m, e); }

// ---------- what's said ----------
static void say(float secs, const char *f, ...) { va_list a; va_start(a, f); char b[260]; vsnprintf(b, sizeof b, f, a); va_end(a); H.saying = b[0]; if (b[0]) strcpy(H.say, b); H.say_t = secs; }
static void banner(const char *big, const char *small, int col, float secs) { snprintf(H.big, sizeof H.big, "%s", big); snprintf(H.small, sizeof H.small, "%s", small); H.big_col = col; H.big_t = secs; H.bigging = true; }
static void opp(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(H.opp, sizeof H.opp, f, a); va_end(a); }
static const char *pick(const char *const *l) { int n = 0; while (l[n]) n++; return l[rnd_n(n)]; }
#define PICK(...) ((const char *const[]){__VA_ARGS__, NULL})
static void hurt(u32 col, float a, float dur) { H.flash_col = col; H.flash = a; H.flash_v = a / dur; }
static void black(float to, float secs) { H.black_to = to; if (secs <= 0) H.black = to; else H.black_v = 1 / secs; }
static int ask(const char *label, int n, const Choice *o, bool chips, float afk) {      // afk: it picks the first by itself after this long
  snprintf(H.ask, sizeof H.ask, "%s", label); memcpy(H.opt, o, n * sizeof *o); H.opts = n; H.chips = chips; H.answer = -1; H.ask_t = 0;
  const float t = gt + afk;
  while (H.answer < 0) { if (afk > 0 && gt > t) { H.answer = 0; break; } yield(); }
  H.opts = 0; H.chips = false; snd("ui", 1); return H.answer;
}
static void upper(char *o, const char *s) { do *o++ = *s >= 'a' && *s <= 'z' ? *s - 32 : *s; while (*s++); }
static void counts(void) { H.online = online; H.streak = online ? R.onWins : R.bs ? R.bsStreak : R.streak; H.best = online ? R.onGames : R.bs ? R.bsBest : R.best; }

// ---------- hands and guns ----------
enum { HP_REST, HP_SHOW, HP_TEMPLE, HP_FACE, HP_LIMP, HP_GUN, HP_POSE };
enum { AT_CENTER, AT_YOU, AT_HIM, AT_HAND, AT_FLOOR };
static int gun_at; static struct { bool on; V3 v, w; } fall;
static const V3 SEAT = {0, 1.24f, .8f}, MUZZLE = {0, .013f, .166f};
static Pose table_pose(int at) {                  // lying on its left side
  static const struct { V3 p; float yaw; } S[] = {{{-.15f, TOP + .021f, .04f}, .3f}, {{.07f, TOP + .021f, .2f}, -.25f}, {{-.1f, TOP + .021f, -.17f}, .15f}};
  const bool y = at == AT_YOU; if (at > AT_HIM) at = AT_HIM;
  return (Pose){S[at].p, q_mul(q_axis(UP, S[at].yaw), q_basis(v3(0, -1, 0), v3(0, 0, y ? -1 : 1), v3(y ? 1 : -1, 0, 0)))};
}
static Pose hand_pose(Npc *n, Arm *a, int name) {
  const float s = a->side;
  switch (name) {
    case HP_REST: return arm_rest(a);
    case HP_SHOW: return (Pose){v3(s * .08f, 1, -.47f), q_from(v3(.86f, .5f, .05f), v3(-.5f, .86f, 0))};
    case HP_TEMPLE: { const V3 t = to_world(&n->head, v3(-.09f, .03f, .02f)); const Qt h = world_q(&n->head); const V3 f = q_rot(h, v3(1, 0, 0)); const Qt q = q_from(f, q_rot(h, UP)); return seat_pose(n, (Pose){vmad(vsub(t, q_rot(q, MUZZLE)), f, -.004f), q}); }
    case HP_FACE: return (Pose){seat_pt(n, to_world(&n->head, v3(s * .035f, -.035f, .125f))), q_from(v3(-s * .5f, .15f, -.85f), UP)};
    case HP_LIMP: return (Pose){s < 0 ? v3(.02f, .5f, NPC_Z + .08f) : v3(.52f, .3f, NPC_Z + .05f), q_from(v3(0, -1, .2f), v3(0, 0, s < 0 ? 1 : -1))};
    default: { const Pose t = table_pose(gun_at); return (Pose){vadd(t.p, v3(0, .05f, 0)), q_from(v3(-s * .4f, 0, .2f), v3(0, 0, 1))}; }
  }
}
typedef struct { Npc *n; Arm *a; int name; Pose from, to; } CHand;
static void s_hand(float k, float r, void *c) { CHand *h = c; (void)r; const Pose b = h->name == HP_POSE ? h->to : hand_pose(h->n, h->a, h->name); h->a->pos = vlerp(h->from.p, b.p, k); h->a->q = q_slerp(h->from.q, b.q, k); }
static int hand_to(Npc *n, Arm *a, int name, float d, Ease e) { const CHand h = {n, a, name, {a->pos, a->q}, {{0, 0, 0}, Q1}}; return tween(d, s_hand, &h, sizeof h, e); }
static int hand_at(Npc *n, Arm *a, Pose p, float d, Ease e) { const CHand h = {n, a, HP_POSE, {a->pos, a->q}, p}; return tween(d, s_hand, &h, sizeof h, e); }
static void arm_home(Arm *a) { const Pose p = arm_rest(a); a->pos = p.p; a->q = p.q; }
static void place_gun(int at) { const Pose t = table_pose(at); W.tgun.g.up = NULL; W.tgun.g.p = t.p; W.tgun.g.q = t.q; W.tgun_on = true; gun_at = at; }
static void turn_cyl(Gun *g, float a) { g->cyl.q = q_axis(v3(0, 0, 1), a); }
static float stress_for(float b) { return clampf(b + fminf(.3f, rounds * .04f), 0, 1); }

// the gun held up in front of you
static Pose my, sg_cur, sf_cur, cig_cur; static bool sg_driven;
enum { MY_OFF, MY_FRONT, MY_TEMPLE };
static Pose my_pose(int name) {
  const float asp = gW / GH, t = tanf(W.real_fov * PI_ / 360); 
#define FIT(x, z) fminf(x, (z) * t * asp * .72f)
  if (name == MY_OFF) return (Pose){v3(.3f, -.5f, -.3f), q_yxz(.6f, -2.2f, .4f)};
  if (name == MY_FRONT) return (Pose){v3(FIT(.07f, .3f), -.105f, -.3f), q_yxz(.25f, -2, .15f)};
  return (Pose){v3(FIT(.165f, .25f), -.005f, -.25f), q_yxz(-.02f, -.72f, .18f)};
}
typedef struct { Pose *w, a; Pose (*f)(int); int name; } CHeld;
static void s_held(float k, float r, void *c) { CHeld *h = c; (void)r; const Pose b = h->f(h->name); h->w->p = vlerp(h->a.p, b.p, k); h->w->q = q_slerp(h->a.q, b.q, k); }
static int held(Pose *w, Pose (*f)(int), int name, float d, Ease e) { const CHeld h = {w, *w, f, name}; return tween(d, s_held, &h, sizeof h, e); }
static int my_to(int name, float d, Ease e) { return held(&my, my_pose, name, d, e); }

static void look_npc(void) { W.look_to = v3(0, 1.2f, NPC_Z + .1f); }
#define RATCHET snd("ratchet", .8f)
typedef struct { Gun *g; float a, b; int last; } CSpin;
static void s_spin(float k, float r, void *c) { CSpin *s = c; (void)r; s->g->angle = lerpf(s->a, s->b, k); turn_cyl(s->g, s->g->angle); const int st = floorf(s->g->angle / (PI_ / 3)); if (st != s->last) { s->last = st; RATCHET; } }
static void spin_cyl(Gun *g, bool live, float d) {
  const int k = rnd_n(6), bullet = rnd_n(6), fire = live ? bullet : (bullet + 1 + rnd_n(5)) % 6;
  const float end = -(fire + 1) * PI_ / 3 - PI_ * 2 * (3 + k % 2);
  const CSpin s = {g, g->angle, end, (int)floorf(g->angle / (PI_ / 3))};
  done(tween(d, s_spin, &s, sizeof s, OUT_)); g->angle = fmodf(end, PI_ * 2); turn_cyl(g, g->angle);
}
// every pull is exactly one chance in six: the bullet's chamber against the one the spin stops at
static int rand6(void) { u8 b; do rand_bytes(&b, 1); while (b >= 252); return b % 6; }
static bool roll(void) {
#ifdef TRACE
  if (any.held & (B_DOWN | B_UP)) return true;             // the bullet's in there, for the tests
#endif
  return rand6() == rand6();
}
static json_t *hear(const char *a, const char *b) { json_t *m; while (!(m = rn_take(a, b))) yield(); return m; }
static const char *jstr(json_t *m, const char *k) { const char *s = json_string_value(json_object_get(m, k)); return s ? s : ""; }

// ---------- Russian Roulette ----------
static void blood_gone(void) { H.blood.on = false; }
static void hud_off(void) { H.on = false; }
static void end_screen(bool win, const char *again, int n, ...) {
  va_list a; va_start(a, n);
  rr_state = ST_END; H.on = false; H.end.on = true; H.end.win = win; H.end.off = false; strcpy(H.end.title, win ? "YOU SURVIVED" : "GAME OVER"); snprintf(H.end.again, sizeof H.end.again, "%s", again);
  H.end.n = n; for (int i = 0; i < n; i++) { H.end.st[i].v = va_arg(a, int); H.end.st[i].l = va_arg(a, const char *); } va_end(a);
}
static void online_end(bool win, bool by_leaving) {
  R.onGames++; if (win) R.onWins++; rr_keep();
  if (by_leaving) snprintf(H.end.text, sizeof H.end.text, CU_ "%s\4 left the table. You win.", rn.opp.name); else if (win) snprintf(H.end.text, sizeof H.end.text, "The bullet was " CU_ "%s\4's.", rn.opp.name); else strcpy(H.end.text, "The chamber was loaded.");
  end_screen(win, rn_alone() ? "Find a new match" : "Play again", 2, R.onWins, "Online wins", R.onGames, "Online games");
}
static void hush(void) { H.saying = false; H.bigging = false; }
static void s_mist(float k, float r, void *c) { (void)k; (void)c; W.mist = .08f + r * .7f; W.mist_op = .85f * (1 - r); }
static void wall_in(void *a) { (void)a; slide(&W.wall_op, 0, 1, .5f, OUT_); }
static void gore(Npc *n, V3 back, bool here) {    // here: he sits in the usual chair
  W.mist_at = back; W.mist_on = true; W.pool_on = true; W.pool_s = .05f; W.pool_at = to_world(&n->root, v3(.3f, .003f, NPC_Z + .05f)); W.flick_t = .6f;
  tween(.7f, s_mist, NULL, 0, LINEAR); slide(&W.pool_s, .05f, 1, 8, OUT_);
  if (here) { W.wall_on = true; W.wall_op = 0; after(.12f, wall_in, NULL); W.table_on = true; slide(&W.table_op, 0, 1, 1.6f, OUT_); slide(&W.table_s, .5f, 1, 1.6f, OUT_); H.blood.on = true; H.blood.op = .85f; H.blood.fade = 0; }
  n->wound = true; n->streak = n->stain = 0; slide(&n->stain, 0, 1, 5, OUT_); slide(&n->streak, 0, 1, 2.6f, OUT_);
}
static void you_die(void) {
  snd("near", 1); W.hold = 0; gun_cock(&W.fgun, 0); black(1, 0); hud_off(); W.rig_on = false; W.stress_to = W.stress = 0; hush();
  if (online) { wait_(2.2f); online_end(false, false); return; }
  const int lost = R.streak; R.streak = 0; R.in_game = 0; rr_keep();
  wait_(2.2f);
  if (lost) snprintf(H.end.text, sizeof H.end.text, "The chamber was loaded. Your streak of " CU_ "%d\4 is over.", lost); else strcpy(H.end.text, "The chamber was loaded.");
  end_screen(false, "Try again", 4, R.streak, "Streak", R.best, "Best", R.wins, "Wins", R.games, "Games");
}
static void he_dies(void) {
  snd("shot", 1); gun_cock(&W.tgun, 0);
  const V3 tp = to_world(&npc->head, v3(-.09f, .03f, .02f)), ex = to_world(&npc->head, v3(.1f, .03f, .02f));
  W.flash_at = tp; W.flash = 6; W.kick = .35f; lamp_kick(.35f); hurt(0xffffff, .35f, .35f);
  burst(ex, vunit(vsub(ex, tp))); snd("splat", 1); W.dark_to = 1; gore(npc, ex, true);
  npc->alive = false; npc->slump = 0; npc->R.tremor = 0; npc->fear = 0; npc->drip_t = 0; npc->dead_rot[2] -= .5f; npc->dead_rot[0] -= .15f;
  slide(&npc->slump, 0, 1, .9f, OUT_);
  hang(&W.tgun.g, NULL); gun_at = AT_FLOOR; fall.on = true; fall.v = v3(rnd(-.6f, -.2f), .4f, rnd(.1f, .4f)); fall.w = v3(rnd(-8, 8), rnd(-4, 4), rnd(-8, 8));
  hand_to(npc, &npc->R, HP_LIMP, .6f, IN_); hand_to(npc, &npc->L, HP_LIMP, .8f, IN_); W.stress_to = .1f;
  wait_(.5f); snd("body", 1); wait_(.9f);
  say(0, "The chamber was loaded. %s is dead.", npc->name);
  bool nb = false;
  if (online) H.streak = R.onWins + 1; else { R.streak++; R.wins++; nb = R.streak > R.best; if (nb) R.best = R.streak; R.in_game = 0; rr_keep(); counts(); }
  H.bump = .6f; wait_(2.4f); hush(); hud_off(); wait_(2);
  H.blood.fade = .8f; wait_(.8f); blood_gone();
  if (online) { online_end(true, false); return; }
  snprintf(H.end.text, sizeof H.end.text, nb ? "New best streak: " CU_ "%d\4" : "Win streak: " CU_ "%d\4", R.streak);
  end_screen(true, "Next stranger", 4, R.streak, "Streak", R.best, "Best", R.wins, "Wins", R.games, "Games");
}
static bool online_spin(bool mine) {              // the host rolls every spin
  if (rn.host) { if (!mine) json_decref(hear("spinreq", NULL)); const bool l = roll(); rn_send("spin", json_pack("{s:b}", "live", l)); return l; }
  if (mine) rn_send("spinreq", NULL);
  json_t *m = hear("spin", NULL); const bool l = json_is_true(json_object_get(m, "live")); json_decref(m); return l;
}
static void slide_gun(int to, float d, Ease e) { snd("scrape", 1); done(move(&W.tgun.g, table_pose(to), d, e)); gun_at = to; }
static bool your_turn(void) {
  const char *N = npc->name;
  opp("%s · Round %d", N, rounds); banner("YOUR TURN", "Spin the cylinder", 1, 1.8f);
  W.stress_to = stress_for(.35f); npc->look = SEAT; npc->lean_extra = .06f;
  if (online) npc->fear = .2f; else { npc->shrug_to = .3f * (1 - npc->nerve); npc->fear = .15f + (1 - npc->nerve) * .25f; }
  if (rounds < 2) say(3, "The revolver is yours."); else if (online) say(3, "%s watches you.", N); else say(3, "%s", pick(rr_watchyou));
  if (gun_at != AT_YOU) slide_gun(AT_YOU, .7f, IN_OUT);
  W.look_to = vadd(W.tgun.g.p, v3(0, .1f, -.1f)); wait_(.5f);
  done(move(&W.tgun.g, (Pose){vadd(W.tgun.g.p, v3(.05f, .12f, .12f)), W.tgun.g.q}, .35f, IN_));
  W.tgun_on = false; W.fgun.angle = W.tgun.angle; turn_cyl(&W.fgun, W.fgun.angle); gun_cock(&W.fgun, 0); gun_pull(&W.fgun, 0); W.my_trig = 0; my = my_pose(MY_OFF); W.rig_on = true;
  look_npc(); W.look_to.y -= .12f; done(my_to(MY_FRONT, .8f, OUT_));
  ask("Your turn", 1, (Choice[]){{"Spin the cylinder", 1}}, false, online ? AFK : 0);
  const bool live = online ? online_spin(true) : roll();
  W.stress_to = stress_for(.5f); spin_cyl(&W.fgun, live, 1.6f);
  say(2.4f, "One bullet. Six chambers."); wait_(.5f);
  look_npc(); W.roll_to = -.06f; snd("gasp", .7f); npc->fear = online ? .45f : .3f + (1 - npc->nerve) * .3f; npc->lip = .6f;
  done(my_to(MY_TEMPLE, 1, IN_OUT)); W.stress_to = stress_for(.72f); W.holding = true;
  if (online) say(0, "Squeeze the trigger. %s is watching.", N); else say(0, "Squeeze the trigger.");
  H.hold = true; H.down = H.auto_ = false; H.hold_p = 0; float last = 0, sent = 0, lp = -1, t0 = gt;
  while (H.hold_p < 1) {                          // the hammer comes back as you squeeze; the cylinder turns one chamber
    const float p = H.hold_p; W.hold = p; gun_cock(&W.fgun, smoothf(p / .92f)); gun_pull(&W.fgun, p); W.my_trig = p; turn_cyl(&W.fgun, W.fgun.angle + smoothf(p / .9f) * PI_ / 3);
    if (p > .55f && last < .55f) RATCHET;
    last = p;
    if (online) { const float q = roundf(p * 20) / 20; if (q != lp && gt - sent > .15f) { sent = gt; lp = q; rn_send("hold", json_pack("{s:f}", "p", (double)q)); } if (gt - t0 > AFK) H.auto_ = true; }
    yield();
  }
  H.hold = false; W.hold = 0; W.holding = false; if (online) rn_send("pulled", NULL);
  H.saying = false;
  if (live) { you_die(); return true; }
  gun_cock(&W.fgun, 0); snd("dry", 1); W.kick = .25f; npc->flinch = .8f; npc->wince = .7f; npc->lip = 0; npc->lean_extra = 0; npc->shrug_to = 0;
  banner("BLANK", "The shot was blank.", 1, 2.4f); W.stress_to = stress_for(.25f); W.roll_to = 0;
  wait_(.9f); snd("exhale", 1); W.fgun.angle += PI_ / 3; turn_cyl(&W.fgun, W.fgun.angle); gun_pull(&W.fgun, 0); W.my_trig = 0;
  if (!online) say(2.5f, "%s", pick(rr_afteryou));
  wait_(.6f); done(my_to(MY_OFF, .6f, IN_)); W.rig_on = false;
  place_gun(AT_YOU); W.tgun.angle = W.fgun.angle; turn_cyl(&W.tgun, W.tgun.angle); snd("thud", .7f); wait_(.25f);
  slide_gun(AT_HIM, .8f, OUT_); wait_(.6f);
  return false;
}
typedef struct { float a, b; } CPull;
static void s_pull(float k, float r, void *c) { CPull *q = c; (void)r; const float p = lerpf(q->a, q->b, k); gun_cock(&W.tgun, p); gun_pull(&W.tgun, p); npc->R.trig = p; }
static void s_last(float k, float r, void *c) { const float s = *(float *)c, p = clampf(k + (s > .4f ? sinf(k * 19) * .03f * s : 0), 0, 1); (void)r; gun_cock(&W.tgun, p); gun_pull(&W.tgun, p); npc->R.trig = p; turn_cyl(&W.tgun, W.tgun.angle + p * PI_ / 3); }
static void s_show(float k, float r, void *c) { CPull *q = c; (void)r; const float p = lerpf(q->a, q->b, k); gun_cock(&W.tgun, smoothf(p / .92f)); gun_pull(&W.tgun, p); npc->R.trig = p; turn_cyl(&W.tgun, W.tgun.angle + smoothf(p / .9f) * PI_ / 3); }
static void s_shake(float k, float r, void *c) { const float s = *(float *)c; (void)r; npc->R.tremor = .25f + s * .6f + k * (.5f + s * 1.1f); }
static void hesitate(float scared) {               // in his own way, depending on his nerves and on how long the game has gone on
  const float hes = rnd(.7f, 1.5f) + scared * 1.8f + fminf(1.6f, rounds * .22f);
  tween(hes + 2, s_shake, &scared, sizeof scared, LINEAR);
  enum { SWALLOW, FALTER, LOWER, EYES, MUTTER, WIPE, STARE }; int t[7], n = 0;
#define CHANCE(p) (rnd(0, 1) < (p))
  if (CHANCE(.3f + scared * .5f)) t[n++] = SWALLOW;
  if (scared > .35f && CHANCE(.65f)) t[n++] = FALTER;
  if (scared > .45f && rounds > 1 && CHANCE(.5f)) t[n++] = LOWER;
  if (CHANCE(.4f)) t[n++] = EYES;
  if (scared > .3f && CHANCE(.45f)) t[n++] = MUTTER;
  if (scared > .25f && CHANCE(.35f)) t[n++] = WIPE;
  if (CHANCE(.35f)) t[n++] = STARE;
  for (int i = n - 1; i > 0; i--) { const int j = rnd_n(i + 1), q = t[i]; t[i] = t[j]; t[j] = q; }
  const int most = scared > .7f && rounds > 2 ? 3 : scared > .4f ? 2 : 1; if (n > most) n = most;
  if (!n) { say(0, "%s", pick(rr_hesitate)); wait_(hes); }
  const float t0 = gt;
  for (int i = 0; i < n && gt - t0 <= 6; i++) {
    wait_(rnd(.2f, .5f) + hes * .12f);
    switch (t[i]) {
      case SWALLOW: npc->swallow = .01f; say(0, "He swallows hard."); wait_(.9f); break;
      case STARE: say(0, "%s", pick(rr_stare)); npc->lip = 1; npc->look = SEAT; wait_(rnd(.9f, 1.5f)); npc->lip = 0; break;
      case EYES: say(0, "He closes his eyes."); npc->shut = true; wait_(rnd(.8f, 1.4f)); if (CHANCE(.5f)) { npc->shut = false; say(0, "He opens them again."); wait_(.5f); } break;
      case MUTTER: say(0, "%s", pick(rr_mutter)); npc->mutter = 1; npc->look = v3(0, .6f, NPC_Z + .3f); wait_(rnd(1, 1.6f)); npc->mutter = 0; npc->look = SEAT; break;
      case FALTER: for (int k = 0, m = scared > .7f && CHANCE(.4f) ? 2 : 1; k < m; k++) {
        say(0, "His finger tightens on the trigger…"); npc->hold_breath = true; done(tween(rnd(.4f, .7f), s_pull, &(CPull){0, .35f}, sizeof(CPull), IN_OUT)); wait_(rnd(.3f, .6f));
        say(0, "…and eases off again."); npc->hold_breath = false; snd("gasp", .7f); npc->mouth_open = .4f; done(tween(.5f, s_pull, &(CPull){.35f, 0}, sizeof(CPull), OUT_)); npc->mouth_open = 0; wait_(.3f); } break;
      case LOWER: say(0, "He lowers the gun…"); npc->away = 0; done(hand_to(npc, &npc->R, HP_SHOW, .7f, IN_OUT)); npc->mouth_open = .5f; snd("gasp", .7f); wait_(rnd(.8f, 1.3f)); say(0, "…and raises it again."); npc->mouth_open = 0; npc->away = 1; done(hand_to(npc, &npc->R, HP_TEMPLE, .8f, IN_OUT)); break;
      case WIPE: say(0, "He wipes his face with his free hand."); done(hand_to(npc, &npc->L, HP_FACE, .7f, IN_OUT)); wait_(.5f); done(hand_to(npc, &npc->L, HP_REST, .7f, IN_OUT)); break;
    }
  }
  say(0, "%s", pick(rr_last)); npc->hold_breath = true; npc->lip = 1; npc->fear = 1; npc->look = vadd(SEAT, v3(0, .05f, 0));
  if (CHANCE(.5f)) npc->shut = false;
  wait_(rnd(.4f, .9f) + scared * .4f);
  done(tween(.4f + scared * .45f, s_last, &scared, sizeof scared, IN_));
}
static bool his_turn(void) {
  const char *N = npc->name;
  opp("%s · Round %d", N, rounds);
  if (online) { char b[32]; upper(b, N); strcat(b, "'S TURN"); banner(b, "Watch", 0, 1.8f); } else { banner("HIS TURN", N, 0, 1.8f); if (rounds > 1) H.saying = false; else say(2.5f, "%s reaches for the revolver.", N); }
  look_npc(); W.look_to.y -= .05f; W.stress_to = stress_for(.3f);
  if (gun_at != AT_HIM && gun_at != AT_CENTER) slide_gun(AT_HIM, .8f, OUT_);
  wait_(.6f); npc->look = W.tgun.g.p; npc->fear = .25f;
  done(hand_to(npc, &npc->R, HP_GUN, .9f, IN_OUT));
  hang(&W.tgun.g, &npc->R.H); npc->R.curl = false; done(move(&W.tgun.g, (Pose){{0, 0, 0}, Q1}, .3f, IN_OUT)); gun_at = AT_HAND; npc->look = SEAT;
  done(hand_to(npc, &npc->R, HP_SHOW, .8f, IN_OUT));
  if (online) say(0, "%s is about to spin the cylinder…", N);
  const bool live = online ? online_spin(false) : roll();
  if (online) H.saying = false;
  npc->look = npc->R.H.p; spin_cyl(&W.tgun, live, 1.4f);
  const float scared = 1 - npc->nerve; npc->fear = online ? .6f : .5f + scared * .3f; W.stress_to = stress_for(.5f); wait_(.4f);
  npc->look = SEAT; npc->shrug_to = online ? .6f : .5f + scared * .5f; npc->away = 1; npc->lean_extra = 0;
  done(hand_to(npc, &npc->R, HP_TEMPLE, 1, IN_OUT)); npc->R.tremor = online ? .5f : .25f + scared * .6f; W.stress_to = stress_for(.62f);
  if (!online) hesitate(scared);
  else {                                          // follow their finger as they squeeze
    say(0, "%s puts the gun to their head.", N); float p0 = 0;
    for (;;) {
      json_t *m = hear("hold", "pulled"); const bool pulled = !strcmp(jstr(m, "ev"), "pulled"); const float p = clampf(json_number_value(json_object_get(m, "p")), 0, 1); json_decref(m);
      if (pulled) break;
      if (p > .3f) { say(0, "Their finger tightens on the trigger…"); npc->hold_breath = true; npc->lip = 1; npc->fear = 1; }
      tween(.14f, s_show, &(CPull){p0, p}, sizeof(CPull), LINEAR); p0 = p;
    }
    done(tween(.12f, s_show, &(CPull){p0, 1}, sizeof(CPull), LINEAR));
  }
  H.saying = false;
  if (live) { he_dies(); return true; }
  gun_cock(&W.tgun, 0); snd("dry", 1); W.kick = .12f; W.tgun.angle += PI_ / 3; turn_cyl(&W.tgun, W.tgun.angle);
  npc->flinch = npc->wince = 1; npc->hold_breath = false; npc->lip = 0; npc->shut = false; npc->away = 0;
  { char b[60]; snprintf(b, sizeof b, "%s survives.", N); banner("BLANK", b, 0, 2.4f); }
  npc->R.tremor = .6f; npc->fear = .6f; W.stress_to = stress_for(.25f); wait_(.6f); snd("exhale", 1); npc->mouth_open = .5f; npc->shrug_to = 0;
  if (!online) { npc->look = v3(0, .7f, NPC_Z + .35f); say(2.6f, "%s", pick(rr_relief)); }
  gun_pull(&W.tgun, 0); npc->R.trig = 0; npc->nerve = fmaxf(.05f, npc->nerve - rnd(.04f, .14f));
  wait_(.5f); npc->mouth_open = .15f; npc->look = SEAT;
  gun_at = AT_HIM; done(hand_to(npc, &npc->R, HP_GUN, .9f, IN_OUT)); hang(&W.tgun.g, NULL); npc->R.curl = true;
  done(move(&W.tgun.g, table_pose(AT_HIM), .3f, IN_OUT)); snd("thud", .8f); npc->R.tremor = 0; npc->mouth_open = 0; npc->fear = .2f;
  hand_to(npc, &npc->R, HP_REST, .8f, IN_OUT); slide_gun(AT_YOU, .8f, OUT_); wait_(.5f);
  return false;
}
static void coin_gone(void *a) { (void)a; W.coin.phase = COIN_HIDDEN; hand_to(npc, &npc->L, HP_REST, .6f, IN_OUT); }
static const Choice SIDES[] = {{"Heads", 0}, {"Tails", 0}}, ORDER[] = {{"Go first", 0}, {"Go second", 0}};
static void roulette(void) {
  rounds = 0; rr_state = ST_GAME; H.on = true; H.bs = false; counts();
  if (online) strcpy(npc->name, rn.opp.name);
  const char *N = npc->name; const bool host = rn.host;
  opp(online ? "%s · Online" : "%s", N); W.stress_to = .15f; look_npc(); W.fov_to = 62; wait_(.5f);
  if (online) say(0, "Your opponent is " CU_ "%s\4. A real person, somewhere out there.", N); else say(0, "Your opponent tonight is " CU_ "%s\4.", N);
  npc->look = SEAT; wait_(online ? 2 : 1.8f);
  if (!online) say(0, "%s spins a coin on the table. Call it while it spins.", N); else if (host) say(0, "A coin spins on the table. %s calls it.", N); else say(0, "A coin spins on the table. Call it while it spins.");
  done(hand_at(npc, &npc->L, (Pose){v3(COIN_X + .06f, TOP + .05f, COIN_Z - .08f), q_from(v3(-1, 0, .3f), v3(0, 0, 1))}, .7f, IN_OUT));
  W.coin.phase = COIN_SPIN; W.coin.phi = rnd(0, 6); W.coin.w = 26; W.coin.theta = PI_ / 2; snd("flick", 1);
  W.look_to = v3(COIN_X, TOP + .03f, COIN_Z); W.fov_to = 28; npc->look = v3(COIN_X, TOP, COIN_Z); hand_to(npc, &npc->L, HP_REST, .6f, IN_OUT); wait_(.5f);
  bool tails, call, won;                          // call: tails
  if (online && host) {
    say(0, "%s is calling it…", N); json_t *m = hear("call", NULL); call = !strcmp(jstr(m, "c"), "tails"); json_decref(m);
    tails = rand6() & 1; won = call != tails; rn_send("toss", json_pack("{s:s,s:s,s:s}", "r", tails ? "tails" : "heads", "c", call ? "tails" : "heads", "w", won ? rn.me : rn.opp.id));
    say(0, "%s calls " CU_ "%s\4.", N, call ? "tails" : "heads");
  } else {
    call = ask("Call it", 2, SIDES, false, online ? 20 : 0); if (online) rn_send("call", json_pack("{s:s}", "c", call ? "tails" : "heads"));
    say(0, "You call " CU_ "%s\4.", call ? "tails" : "heads");
    if (online) { json_t *m = hear("toss", NULL); tails = !strcmp(jstr(m, "r"), "tails"); won = !strcmp(jstr(m, "w"), rn.me); json_decref(m); } else { tails = rand6() & 1; won = call == tails; }
  }
  W.coin.target = tails ? PI_ : 0; W.coin.k = 0; W.coin.phase = COIN_FALL; wait_(2.4f);
  { char b[60]; if (!online) strcpy(b, won ? "You called it" : "You called it wrong"); else if (won) strcpy(b, "You won the toss"); else snprintf(b, sizeof b, "%s won the toss", N); banner(tails ? "TAILS" : "HEADS", b, won, 2.4f); }
  wait_(1.8f);
  if (!online) { R.in_game = 1; R.games++; rr_keep(); }      // from here on the game counts: walking away now is a loss
  W.fov_to = 62; look_npc(); npc->look = SEAT;
  bool mine;
  if (won) {
    say(0, "You won the toss. Do you want to shoot first or second?"); mine = ask("Your choice", 2, ORDER, false, online ? 20 : 0) == 0;
    if (online) rn_send("first", json_pack("{s:s}", "id", mine ? rn.me : rn.opp.id));
  } else if (online) { say(0, "%s won the toss and is choosing…", N); json_t *m = hear("first", NULL); mine = !strcmp(jstr(m, "id"), rn.me); json_decref(m); }
  else { say(0, "%s won the toss. He chooses…", N); wait_(1.4f); mine = !CHANCE(.35f); say(0, "%s", mine ? pick(PICK("“You first.”", "“After you.”", "“You go first, friend.”")) : pick(PICK("“I will go first.”", "“Me first. Let us get this over with.”"))); }
#ifdef TRACE
  if (any.held & B_UP) mine = false;
#endif
  if (won || online) { if (mine) say(0, "You will pull the trigger first."); else say(0, "%s will pull the trigger first.", N); }
  hand_at(npc, &npc->L, (Pose){v3(COIN_X + .04f, TOP + .05f, COIN_Z), q_from(v3(-1, 0, .3f), v3(0, 0, 1))}, .6f, IN_OUT); after(.61f, coin_gone, NULL);
  wait_(2.2f);
  for (;;) { rounds++; if (mine ? your_turn() : his_turn()) return; mine = !mine; }
}

// ---------- Buckshot ----------
static const struct { int hp, items; } ROUND[3] = {{2, 0}, {4, 2}, {5, 4}};
static const char *const KEY[IT_N] = {"glass", "cuffs", "saw", "beer", "cigs"};
static V3 eye, shell_at, shell_dir; static Pose rest; static float fov_; static bool dropped;
#define ALIVE(p) (!(p)->out && !(p)->gone)
static int alive(void) { int n = 0; for (int i = 0; i < B.N; i++) n += ALIVE(&B.P[i]); return n; }
static Player *next_to(Player *p) { for (int i = 1; i <= B.N; i++) { Player *q = &B.P[(p->k + i) % B.N]; if (ALIVE(q)) return q; } return p; }
static Player *by_id(const char *id) { for (int i = 0; i < B.N; i++) if (!strcmp(B.P[i].id, id)) return &B.P[i]; return NULL; }
static V3 head_of(const Player *p) { return p->me ? vadd(eye, v3(0, -.06f, 0)) : to_world(&p->n->head, v3(0, 0, 0)); }
static void looks(const Player *at) { for (int i = 0; i < B.N; i++) { Player *p = &B.P[i]; if (p->n && p->n->alive && !p->gone) p->n->look = p == at || !at ? v3(0, .95f, 0) : head_of(at); } }
static void cam_home(void) { W.look_to = v3(0, .98f, B.round ? -.1f : -.25f); }
static Pose sg_rest(int x) { (void)x; return rest; }
static void sg_put(Pose p) { sg_cur = p; W.sg.g.up = NULL; W.sg.g.p = p.p; W.sg.g.q = p.q; }
enum { HE_READY, HE_SELF }; static Npc *aim_n; static Player *aim_t;
static Pose he_pose(int name) {
  if (name == HE_READY) return world_pose(aim_n, (Pose){v3(-.13f, .93f, NPC_Z + .22f), q_from(v3(.2f, -.12f, 1), UP)});
  const Qt q = q_from(v3(.05f, .42f, -1), UP);
  return world_pose(aim_n, (Pose){vsub(v3(0, 1.2f, NPC_Z + .16f), q_rot(q, v3(0, .035f, sg_muzzle(&W.sg)))), q});
}
static Pose aim_pose(int x) {                     // the gun swings round in front of him towards them
  const V3 tl = seat_pt(aim_n, vadd(head_of(aim_t), v3(0, aim_t->me ? 0 : -.05f, 0))), piv = v3(0, 1, NPC_Z); const float yaw = atan2f(tl.x - piv.x, tl.z - piv.z); (void)x;
  const V3 p = vadd(q_rot(q_axis(UP, yaw * .85f), v3(-.12f, 0, .24f)), piv);
  return world_pose(aim_n, (Pose){p, q_from(vsub(tl, p), UP)});
}
static int sg_to(Pose (*f)(int), int name, float d, Ease e) { sg_driven = true; return held(&sg_cur, f, name, d, e); }
enum { F_OFF, F_HOLD, F_HIM, F_SELF };
static Pose f_pose(int name) {
  if (name == F_OFF) return (Pose){v3(.55f, -.28f, -.25f), q_from(v3(-.4f, .2f, -1), UP)};
  if (name == F_HOLD) return (Pose){v3(.1f, -.2f, -.42f), q_from(v3(-.35f, .16f, -1), UP)};
  if (name == F_HIM) return (Pose){v3(.06f, -.21f, -.38f), q_from(v3(-.07f, .1f, -1), UP)};
  const Qt q = q_from(v3(-.1f, .12f, 1), UP); return (Pose){vsub(v3(.03f, -.06f, -.2f), q_rot(q, v3(0, .035f, sg_muzzle(&W.fsg)))), q};
}
static int f_to(int name, float d, Ease e) { return held(&sf_cur, f_pose, name, d, e); }
static void eject(bool live, V3 from) {
  for (int i = 0; i < SHELLS; i++) if (!W.flying[i].on || (i == SHELLS - 1)) { W.flying[i] = (Shell){true, live, true, from, v3(rnd(.4f, .9f), rnd(1.2f, 1.8f), rnd(-.2f, .2f)), v3(rnd(-12, 12), rnd(-6, 6), rnd(-12, 12)), {0, 0, 0}, 1}; return; }
}
static V3 fire_from(const Shotgun *g) { return to_world(&g->g, v3(.025f, .03f, .06f)); }
static void saw(bool on) { B.saw = on; sg_saw(&W.sg, on); sg_saw(&W.fsg, on); }
static bool next_shell(void) { const bool l = B.shells[0]; memmove(B.shells, B.shells + 1, --B.n); if (l) B.live--; else B.blank--; B.known = -1; return l; }
static void lay(Player *p) {
  for (int i = 0; i < 8; i++) {
    Item *t = &W.item[p->k][i]; t->on = i < p->nitems; if (!t->on) continue;
    const int row = i >> 2, col = i & 3, side = col < 2 ? -1 : 1; static const float X[] = {-.15f, -.05f, .05f, .15f};
    t->kind = p->items[i];
    if (B.round) { t->p = to_world(&p->frame, v3(X[col], TOP, -.11f - row * .1f)); t->ry = PI_ - p->th + PI_ + .2f; }
    else if (p->me) { t->p = v3(side * (.27f + (col & 1) * .12f), TOP, .22f + row * .1f); t->ry = .2f; } else { t->p = v3(-side * (.22f + (col & 1) * .11f), TOP, -.1f - row * .1f); t->ry = PI_ + .2f; }
  }
}
static void lose_item(Player *p, int i) { memmove(p->items + i, p->items + i + 1, --p->nitems - i); lay(p); }
static int has(const Player *p, int k) { for (int i = 0; i < p->nitems; i++) if (p->items[i] == k) return i; return -1; }
int chip_count(int k) { int n = 0; if (B.me) for (int i = 0; i < B.me->nitems; i++) n += B.me->items[i] == k; return n; }
bool chip_off(int k) { return (k == IT_CUFFS && (next_to(B.me)->cuffs || B.n < 2)) || (k == IT_SAW && B.saw) || (k == IT_CIGS && B.me->hp >= B.max); }

static void take_seats(void) {                     // you at the bottom, the others round the table in turn order
  memset(B.P, 0, sizeof B.P); const int N = B.N = online ? rn.seats : 2; int mk = 0;
  for (int i = 0; i < N; i++) { Player *p = &B.P[i]; if (online) { strcpy(p->id, rn.seat[i].id); strcpy(p->name, rn.seat[i].name); } else { strcpy(p->id, i ? "him" : "you"); strcpy(p->name, i ? npc->name : "You"); } p->k = i; p->me = online ? !strcmp(p->id, rn.me) : !i; if (p->me) mk = i; }
  B.round = W.party = N > 2; W.R = B.round ? .62f + .05f * (N - 3) : .42f; fov_ = N > 4 ? 68 : B.round ? 64 : 62;
  const float off = W.R - .42f; eye = v3(0, SEAT.y, SEAT.z + off); B.on = true;
  int c = 0;
  for (int i = 0; i < N; i++) {
    Player *p = &B.P[i]; p->th = (i - mk + N) % N * PI_ * 2 / N;
    node(&p->frame, NULL); p->frame.q = q_axis(UP, PI_ - p->th); p->frame.p = v3(-sinf(p->th) * off, 0, cosf(p->th) * off);
    if (p->me) { B.me = p; continue; }
    p->n = &npcs[c++]; if (c > 1) npc_new(p->n);
    p->n->root.p = p->frame.p; p->n->root.q = B.round ? p->frame.q : Q1; if (!B.round) p->n->root.p = v3(0, 0, 0); strcpy(p->n->name, p->name);
  }
  npc_shirts();
  rest = (Pose){v3(.02f, TOP + .024f, .04f), q_from(v3(1, 0, .12f), v3(0, 0, -1))}; shell_at = v3(0, TOP, -.16f); shell_dir = v3(1, 0, 0);
  if (B.round) {
    const float a = (N % 2 ? 90 : 180) / (float)N * PI_ / 180; const V3 f = v3(sinf(a), 0, -cosf(a)), u = v3(f.z, 0, -f.x); rest = (Pose){v3(-f.x * .16f, TOP + .024f, -f.z * .16f), q_from(f, u)};
    V3 s = v3(-f.z, 0, f.x); if (s.z < 0) s = vmul(s, -1); shell_at = vmul(s, .15f); shell_at.y = TOP; shell_dir = f;
  }
  sg_put(rest);
}
static void s_drop(float k, float r, void *c) { (void)r; (void)c; for (int i = 0; i < 6; i++) for (int j = 0; j < 8; j++) W.item[i][j].p.y = TOP + (1 - k) * .08f; }
static void load(const bool *sh, int n, u8 add[6][8], const int *nadd) {
  int live = 0; for (int i = 0; i < n; i++) live += sh[i];
  memcpy(B.shells, sh, n); B.n = n; B.live = live; B.blank = n - live; B.known = -1;
  memset(W.flying, 0, sizeof W.flying); memset(W.shown, 0, sizeof W.shown); W.look_to = vadd(shell_at, v3(0, .05f, 0)); W.fov_to = 44; if (online) looks(NULL);
  for (int i = 0; i < n; i++) W.shown[i] = (Shell){true, i < live, false, vmad(shell_at, shell_dir, (i - (n - 1) / 2.0f) * .045f), {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, .001f};
  for (int i = 0; i < n; i++) { slide(&W.shown[i].s, .001f, 1, .25f, OUT_); snd("shell", 1); wait_(.09f); }
  { char b[32]; snprintf(b, sizeof b, "%d LIVE · %d BLANK", live, n - live); banner(b, "Loaded in a random order", 0, 3); }
  say(3, "\2%d live\4 and \3%d blank\4. Remember them.", live, n - live); wait_(2.6f);
  for (int i = 0; i < n; i++) { slide(&W.shown[i].s, 1, .001f, .18f, IN_); slide(&W.shown[i].p.y, TOP, TOP + .05f, .18f, IN_); snd("shell", 1); wait_(.12f); }
  wait_(.05f); memset(W.shown, 0, sizeof W.shown); snd("rack", 1); wait_(.4f);
  const int m = ROUND[B.rnd].items;
  if (m) {
    for (int i = 0; i < B.N; i++) { Player *p = &B.P[i]; for (int k = 0; k < nadd[i] && p->nitems < 8; k++) p->items[p->nitems++] = add[i][k]; lay(p); }
    tween(.3f, s_drop, NULL, 0, OUT_); snd("items", 1); if (B.N > 2) say(2.2f, "Everyone still in gets %d items.", m); else say(2.2f, "You each get %d items.", m); wait_(1.4f);
  }
  W.fov_to = fov_; cam_home();
}
static void roll_load(bool *sh, int *n, u8 add[6][8], int *nadd, const bool *out) {
  const int t = 2 + rnd_n(7); int l = floorf(t / 2.0f + rnd(-1.49f, 1.49f) + .5f); l = l < 1 ? 1 : l > t - 1 ? t - 1 : l;
  for (int i = 0; i < t; i++) sh[i] = i < l;
  for (int i = t - 1; i > 0; i--) { const int j = rnd_n(i + 1); const bool q = sh[i]; sh[i] = sh[j]; sh[j] = q; }
  *n = t;
  for (int i = 0; i < B.N; i++) { nadd[i] = 0; if (out[i]) continue; while (nadd[i] < ROUND[B.rnd].items && B.P[i].nitems + nadd[i] < 8) add[i][nadd[i]++] = rnd_n(IT_N); }
}
static void he_puts_down(Npc *n) {
  if (!B.hold || B.hn != n) return;
  B.self = false; arm_grip(&n->R, GRIP); arm_grip(&n->L, GRIP); n->R.curl = true; B.hold = false; done(sg_to(sg_rest, 0, .8f, IN_OUT));
  sg_driven = false; B.hn = NULL; sg_put(rest); arm_home(&n->R); arm_home(&n->L); snd("thud", .7f);
}
static void gone_(Player *p) {
  if (p->gone) return;
  p->gone = p->out = true; p->cuffs = 0; p->nitems = 0; lay(p);
  if (p->n) { if (B.hn == p->n) { B.hold = B.self = false; B.hn = NULL; sg_driven = false; sg_put(rest); } p->n->on = false; }
  say(2.6f, CU_ "%s\4 left the table.", p->name); snd("thud", .6f); wait_(1.2f);
}
// every turn starts with the host's word: whose it is, who has left, and the next load. NULL: the round is over
static Player *boundary(Player *next) {
  const int s = ++B.step; json_t *m = NULL; bool out[6] = {false}; bool sh[8]; u8 add[6][8]; int n = 0, nadd[6] = {0};
  for (;;) {
    Player *h = NULL; for (int i = 0; i < B.N && !h; i++) if (B.P[i].me || !(B.P[i].gone || rn_gone(B.P[i].id))) h = &B.P[i];
    if (h->me) {
      json_t *o = json_array(); int still = 0;
      for (int i = 0; i < B.N; i++) { Player *p = &B.P[i]; const bool left = !p->me && !p->gone && rn_gone(p->id); if (left) json_array_append_new(o, json_string(p->id)); out[i] = p->out || p->gone || left; still += !out[i]; }
      Player *t = out[next->k] ? NULL : next; for (int i = 1; !t && i <= B.N; i++) if (!out[(next->k + i) % B.N]) t = &B.P[(next->k + i) % B.N];
      m = json_pack("{s:i,s:s,s:o}", "s", s, "t", t && still > 1 ? t->id : "", "o", o);
      if (t && still > 1 && !B.n) {
        roll_load(sh, &n, add, nadd, out); json_t *l = json_array(), *it = json_object(); for (int i = 0; i < n; i++) json_array_append_new(l, json_boolean(sh[i]));
        for (int i = 0; i < B.N; i++) if (nadd[i]) { json_t *a = json_array(); for (int k = 0; k < nadd[i]; k++) json_array_append_new(a, json_string(KEY[add[i][k]])); json_object_set_new(it, B.P[i].id, a); }
        json_object_set_new(m, "l", json_pack("{s:o,s:o}", "s", l, "i", it));
      }
      rn_send("turn", json_copy(m)); break;
    }
    while (!(m = rn_turn(s)) && !rn_gone(h->id)) yield();
    if (m) break;
  }
  json_t *o = json_object_get(m, "o"), *x; size_t i; char ids[6][40]; int k = 0;
  json_array_foreach(o, i, x) if (json_is_string(x) && k < 6) snprintf(ids[k++], 40, "%s", json_string_value(x));
  for (int j = 0; j < k; j++) if (!strcmp(ids[j], rn.me)) { dropped = true; json_decref(m); return NULL; }
  for (int j = 0; j < k; j++) { Player *p = by_id(ids[j]); if (p && !p->me) gone_(p); }
  Player *t = by_id(jstr(m, "t")); json_t *l = json_object_get(m, "l");
  if (!t || !ALIVE(t) || alive() < 2) { json_decref(m); return NULL; }
  if (json_is_object(l)) {
    n = 0; json_array_foreach(json_object_get(l, "s"), i, x) if (n < 8) sh[n++] = json_is_true(x) || json_number_value(x) != 0;
    if (n < 2) { sh[0] = true; sh[1] = false; n = 2; }
    for (int j = 0; j < B.N; j++) { nadd[j] = 0; json_array_foreach(json_object_get(json_object_get(l, "i"), B.P[j].id), i, x) for (int q = 0; q < IT_N; q++) if (json_is_string(x) && !strcmp(json_string_value(x), KEY[q]) && nadd[j] < 8) add[j][nadd[j]++] = q; }
    json_decref(m); load(sh, n, add, nadd);
  } else json_decref(m);
  return t;
}

static void hit_me(int dmg) {
  snd("near", 1); snd("boom", 1); W.kick = 1; lamp_kick(.4f); hurt(0x9a0000, .95f, .9f);
  B.me->hp = B.me->hp > dmg ? B.me->hp - dmg : 0; if (!B.me->hp) return;
  black(1, .15f); W.srig_on = false; wait_(1.2f); snd("zap", 1); hurt(0x9ad4ff, .6f, .6f); black(0, .9f);
  say(2.6f, "The defibrillator jolts you back. You lost " CU_ "%d charge%s\4.", dmg, dmg > 1 ? "s" : ""); wait_(1);
}
static void hit_him(Player *T, int dmg, V3 from) {
  Npc *n = T->n; const V3 hp = to_world(&n->head, v3(0, -.15f, .05f)); V3 d = vsub(hp, from); d.y = 0; if (vdot(d, d) <= .04f) d = q_rot(n->root.q, v3(0, 0, -1));
  burst(hp, vunit(vadd(vunit(d), v3(rnd(-.3f, .3f), .3f, rnd(-.3f, .3f))))); lamp_kick(.3f);
  T->hp = T->hp > dmg ? T->hp - dmg : 0; n->lean = -.45f; n->fear = .8f; n->mouth_open = .8f; snd("body", 1);
  if (dmg > 1) say(2.2f, "Live. The sawn-off barrel does " CU_ "2 damage\4 to %s.", T->name); else say(2.2f, "Live. %s loses a charge.", T->name);
  wait_(.8f); n->mouth_open = .2f;
}
static void sg_lands(void *a) { (void)a; sg_driven = false; sg_put(rest); snd("clatter", 1); }
static void drop_mine(void) { W.srig_on = W.crig_on = false; if (!B.hold) { sg_driven = false; sg_put(rest); W.sg_on = true; } }
static void knocked(Player *p) {                      // out of charges: out of the round, or in the third, dead
  const bool last = B.rnd == 2; p->out = true; p->cuffs = 0;
  if (p->me) {
    black(1, 0); drop_mine(); W.stress_to = .2f; wait_(1.6f);
    if (!online) {
      if (last) return;
      say(0, "You flatline. %s takes round %d.", B.P[1].name, B.rnd + 1); wait_(1.6f); snd("zap", 1); hurt(0x9ad4ff, .7f, .8f); black(0, .9f);
      say(2.8f, "The defibrillator jolts you back to life. " CU_ "On to the next round.\4"); wait_(2.2f); return;
    }
    if (last) say(0, "You're dead. " CU_ "The defibrillator is cut.\4"); else say(0, "You flatline. " CU_ "You're out of round %d.\4", B.rnd + 1);
    wait_(2); W.pos = vadd(eye, v3(0, .42f, .42f)); cam_home(); W.look_to.y = TOP + .1f; W.look = W.look_to; black(0, .9f);
    say(3, last ? "You're out of the game. Watching the rest…" : "You're out of this round. Watching the rest of it…"); wait_(1); return;
  }
  Npc *n = p->n;
  if (B.hold && B.hn == n) { B.hold = B.self = false; B.hn = NULL; arm_grip(&n->R, GRIP); arm_grip(&n->L, GRIP); sg_to(sg_rest, 0, .5f, IN_); after(.51f, sg_lands, NULL); }
  n->alive = false; n->slump = 0; n->fear = 0; n->R.tremor = 0; n->drip_t = 0; slide(&n->slump, 0, 1, .9f, OUT_); hand_to(n, &n->R, HP_LIMP, .6f, IN_); hand_to(n, &n->L, HP_LIMP, .8f, IN_);
  if (last) {
    const V3 face = to_world(&n->head, v3(0, -.02f, .09f)), back = to_world(&n->head, v3(0, .03f, -.1f)); W.kick = fmaxf(W.kick, .3f); lamp_kick(.4f);
    burst(back, vunit(vsub(back, face))); snd("splat", 1); gore(n, back, !B.round); W.dark_to = fminf(1, W.dark_to + (B.round ? .4f : 1));
  }
  W.stress_to = .2f; wait_(.5f); snd("body", 1); wait_(.6f);
  if (!online) say(0, last ? "%s is dead. You survived the last round." : "%s is out of charges. " CU_ "You win round %d.\4", p->name, B.rnd + 1);
  else if (last) say(2.6f, "%s is dead.", p->name); else say(2.6f, "%s is out of charges. " CU_ "Out of round %d.\4", p->name, B.rnd + 1);
  wait_(1.8f);
}

static Pose cig_pose(V3 at, V3 f) { const Qt q = q_from(f, UP); return (Pose){vsub(at, q_rot(q, v3(-.004f, -.028f, .014f))), q}; }
static Pose cig_to; static Pose cig_f(int x) { (void)x; return cig_to; }
static int cig_go(Pose p, float d, Ease e) { cig_to = p; return held(&cig_cur, cig_f, 0, d, e); }
static void you_smoke(void) {
  const V3 fo = vunit(v3(.2f, .25f, -1)); const Pose off = cig_pose(v3(.3f, -.5f, -.3f), fo), at = cig_pose(v3(0, -.085f, -.05f), fo), away = cig_pose(v3(.12f, -.16f, -.32f), vunit(v3(.25f, .45f, -1)));
  cig_cur = off; W.cig_lit = false; W.crig_on = true; say(0, "You put the shotgun down and light a cigarette."); done(cig_go(at, .9f, OUT_));
  snd("cig", 1); W.flame = vadd(to_world(&W.crig, v3(-.004f, -.028f, .11f)), v3(0, .01f, 0)); W.flame_on = true; W.flash_at = W.flame; W.flash = 1.6f; wait_(.7f); W.flame_on = false; W.cig_lit = true;
  W.stress_to = fmaxf(.1f, W.stress_to - .25f); W.roll_to = .03f; wait_(1); done(cig_go(away, .6f, IN_OUT));
  for (int i = 0; i < 6; i++) { const V3 p = to_world(&W.cam, v3(rnd(-.02f, .02f), -.06f, -.12f)), d = vsub(to_world(&W.cam, v3(rnd(-.06f, .06f), .05f, -.4f)), W.cam.p); puff(p, vmul(d, .6f), .05f, rnd(1.6f, 2.4f)); wait_(.07f); }
  snd("exhale", 1); if (B.me->hp < B.max) B.me->hp++; say(2.4f, "You smoke the cigarette. " CU_ "+1 charge\4."); wait_(1); W.roll_to = 0; done(cig_go(off, .6f, IN_)); W.crig_on = false;
}
static void he_smokes(Player *A) {
  Npc *n = A->n; n->cig.p = v3(-.004f, -.028f, .034f); n->smoking = true; n->lit = false; arm_grip(&n->R, GRIP); n->R.curl = true;
  const V3 f = vunit(v3(-.4f, -.3f, 1)); const Qt q = q_from(f, UP);
#define LIPS seat_pt(n, to_world(&n->head, v3(0, -.05f, .1f)))
#define MOUTH(b) ((Pose){vsub(vmad(LIPS, f, b), q_rot(q, v3(-.004f, -.028f, .014f))), q})
#define TIP to_world(&n->R.H, v3(-.004f, -.028f, .112f))
  say(0, "%s puts the gun down and lights a cigarette.", A->name); n->look = to_world(&n->root, v3(0, 1.1f, -.3f)); done(hand_at(n, &n->R, MOUTH(0), .8f, IN_OUT));
  done(hand_at(n, &n->L, (Pose){vadd(seat_pt(n, TIP), v3(.04f, -.07f, .03f)), q_from(v3(-1, .4f, .2f), UP)}, .5f, IN_OUT));
  snd("cig", 1); W.flame = vadd(TIP, v3(0, .012f, 0)); W.flame_on = true; W.flash_at = W.flame; W.flash = 1.6f; wait_(.7f); W.flame_on = false; n->lit = true;
  hand_to(n, &n->L, HP_REST, .6f, IN_OUT); n->shut = true; wait_(1); n->shut = false; done(hand_at(n, &n->R, MOUTH(.12f), .5f, IN_OUT));
  const V3 l = to_world(&n->root, LIPS);
  for (int i = 0; i < 6; i++) { puff(vadd(l, q_rot(n->root.q, v3(rnd(-.01f, .01f), 0, .02f))), q_rot(n->root.q, v3(rnd(-.05f, .05f), rnd(.02f, .08f), rnd(.12f, .25f))), .05f, rnd(1.6f, 2.4f)); wait_(.07f); }
  for (int i = 0; i < 3; i++) puff(TIP, v3(0, .06f, 0), .03f, 2);
  if (A->hp < B.max) A->hp++;
  say(2.4f, "%s smokes a cigarette. " CU_ "+1 charge\4.", A->name); snd("exhale", 1); wait_(1.2f);
  done(hand_at(n, &n->R, (Pose){v3(.38f, TOP + .06f, -.24f), q_from(v3(.2f, -1, .2f), v3(0, 0, -1))}, .7f, IN_OUT)); n->smoking = false; hand_to(n, &n->R, HP_REST, .6f, IN_OUT); wait_(.4f);
}
static void put_down(void) { done(f_to(F_OFF, .45f, IN_)); W.srig_on = false; W.srig_self = false; sg_put(rest); W.sg_on = true; sg_driven = false; snd("thud", .6f); }
static void pick_up(void) { if (W.srig_on) return; W.sg_on = false; W.srig_self = false; sf_cur = f_pose(F_OFF); W.srig_on = true; snd("thud", .4f); done(f_to(F_HOLD, .6f, OUT_)); }
static void grip_self(void *a) { W.srig_self = a != NULL; }
static void he_self(void *a) { B.self = a != NULL; }
static void trig_off(void *a) { (void)a; W.sg_trig = 0; W.fsg.trig.q = Q1; }
static void say_shell(const char *who, bool live) { say(2.5f, "%s a %s\4 shell.", who, live ? "\2live" : "\3blank"); }
static void my_item(int k) {
  Player *me = B.me; const int i = has(me, k); if (i < 0) return;
  if (k == IT_CIGS && W.srig_on) put_down();
  lose_item(me, i);
  switch (k) {
    case IT_GLASS: snd("glass", 1); banner(B.shells[0] ? "LIVE" : "BLANK", "The shell in the chamber", B.shells[0] ? 2 : 3, 2.4f); wait_(1.4f); break;
    case IT_CUFFS: { Player *T = next_to(me); snd("cuffs", 1); T->cuffs = 1; if (online) say(2.4f, "You cuff %s. " CU_ "They skip their next turn.\4", T->name); else say(2.4f, "You cuff %s. He skips his next turn.", T->name); if (T->n) T->n->fear = .5f; wait_(1.2f); break; }
    case IT_SAW: snd("saw", 1); wait_(.5f); saw(true); say(2.6f, "You saw off the barrel. A live shell now does " CU_ "2 damage\4."); wait_(.9f); break;
    case IT_BEER: { snd("beer", 1); wait_(.6f); const bool l = next_shell(); snd("rack", 1); eject(l, fire_from(&W.fsg)); say_shell("You rack out", l); wait_(1.2f); break; }
    case IT_CIGS: you_smoke(); break;
  }
}
static Player *my_turn(void) {
  Player *me = B.me; B.cur = me;
  if (online) { opp("Your turn · Round %d of 3", B.rnd + 1); banner("YOUR TURN", "", 1, 1.4f); } else opp("%s · Round %d of 3", B.P[1].name, B.rnd + 1);
  W.stress_to = clampf(.3f + (B.max - me->hp) * .1f, 0, .8f); cam_home(); if (online) looks(me); else npc->look = SEAT;
  pick_up(); Player *T[6]; int nt = 0, k;
  for (;;) {
    Choice o[7]; memset(o, 0, sizeof o); nt = 0;
    for (Player *q = next_to(me); q != me && nt < 5; q = next_to(q)) { snprintf(o[nt].text, sizeof o->text, "Shoot %s", q->name); o[nt].look = 2; T[nt++] = q; }
    strcpy(o[nt].text, "Shoot yourself");
    k = ask(me->nitems ? "Use items, then shoot" : "Your shot", nt + 1, o, true, online ? AFK : 0);
    if (online) rn_send("bsact", k >= ACT_ITEM ? json_pack("{s:s,s:s}", "a", "item", "k", KEY[k - ACT_ITEM]) : json_pack("{s:s,s:s}", "a", "shoot", "t", k < nt ? T[k]->id : me->id));
    if (k < ACT_ITEM) break;
    my_item(k - ACT_ITEM);
    if (!B.n) { if (W.srig_on) put_down(); return me; }
    pick_up();
  }
  const bool live = next_shell(); const int dmg = B.saw ? 2 : 1; rounds++;
  if (k < nt) {
    Player *t = T[k]; W.look_to = vadd(head_of(t), v3(0, -.06f, 0)); t->n->fear = fmaxf(t->n->fear, .6f); if (online) looks(me);
    done(f_to(F_HIM, .55f, IN_OUT)); wait_(rnd(.4f, .8f)); W.sg_trig = 1; W.fsg.trig.q = q_axis(v3(1, 0, 0), .45f); after(.25f, trig_off, NULL);
    if (live) { snd("boom", 1); W.kick = .55f; W.flash_at = to_world(&W.fsg.g, v3(0, .035f, sg_muzzle(&W.fsg))); W.flash = 5; hurt(0xffffff, .3f, .25f); hit_him(t, dmg, eye); }
    else { snd("dry", 1); if (online) say(1.6f, "Blank. %s lives.", t->name); else say(1.6f, "Blank."); t->n->fear = .3f; }
    eject(live, fire_from(&W.fsg)); saw(false); snd("rack", 1); wait_(.8f); put_down();
    if (!t->hp) knocked(t);
    return next_to(me);
  }
  W.stress_to = .85f; cam_home(); { const int id = f_to(F_SELF, .9f, IN_OUT); after(.35f, grip_self, me); done(id); } snd("gasp", .7f); wait_(rnd(.8f, 1.4f));
  if (live) { eject(true, vadd(eye, v3(.15f, -.26f, -.5f))); saw(false); hit_me(dmg); if (me->hp) put_down(); else knocked(me); return next_to(me); }
  snd("dry", 1); W.kick = .2f; eject(false, fire_from(&W.fsg)); saw(false); snd("exhale", 1); say(2, "Blank. " CU_ "You go again.\4"); W.stress_to = .35f; { const int id = f_to(F_HOLD, .6f, IN_OUT); after(.25f, grip_self, NULL); done(id); }
  if (!B.n) put_down();
  return me;
}
// the dealer: what he does next with what he knows
static int knows(void) { return B.known >= 0 ? B.known : !B.live ? 0 : !B.blank ? 1 : -1; }
typedef struct { int item; Player *t; } Act;         // an item, or (-1) who he shoots
static Act dealer(int *st, Player *A) {
  for (;;) switch (*st) {
    case 0: if (has(A, IT_CIGS) >= 0 && A->hp < B.max) return (Act){IT_CIGS, NULL}; ++*st; break;
    case 1: ++*st; if (has(A, IT_GLASS) >= 0 && knows() < 0) return (Act){IT_GLASS, NULL}; break;
    case 2: ++*st; if (knows() < 0 && has(A, IT_BEER) >= 0 && CHANCE(.6f)) return (Act){IT_BEER, NULL}; break;
    case 3: ++*st; if (has(A, IT_CUFFS) >= 0 && !B.me->cuffs && B.n > 1) return (Act){IT_CUFFS, NULL}; break;
    case 4: { const int k = knows(); const bool you = k == 1 || (k < 0 && (B.live > B.blank || (B.live == B.blank && CHANCE(.6f)))); *st = you ? 6 : 5; if (you && (k == 1 || B.live > B.blank) && has(A, IT_SAW) >= 0 && !B.saw) return (Act){IT_SAW, NULL}; break; }
    case 5: return (Act){-1, A};
    default: return (Act){-1, B.me};
  }
}
static void their_item(Player *A, int k) {
  Npc *n = A->n; he_puts_down(n); const int i = has(A, k); if (i < 0) return;
  done(hand_at(n, &n->L, (Pose){vadd(seat_pt(n, W.item[A->k][i].p), v3(0, .05f, 0)), q_from(v3(1, 0, .3f), v3(0, 0, -1))}, .5f, IN_OUT)); lose_item(A, i); hand_to(n, &n->L, HP_REST, .5f, IN_OUT);
  switch (k) {
    case IT_GLASS: snd("glass", 1); if (!online) B.known = B.shells[0]; say(2.2f, "%s looks into the chamber with the magnifying glass…", A->name); wait_(1.4f); break;
    case IT_CUFFS: { Player *T = next_to(A); snd("cuffs", 1); T->cuffs = 1; if (T->me) say(2.6f, "%s cuffs you. " CU_ "You skip your next turn.\4", A->name); else say(2.6f, "%s cuffs %s. " CU_ "They skip their next turn.\4", A->name, T->name); if (T->n) T->n->fear = .5f; wait_(1.3f); break; }
    case IT_SAW: snd("saw", 1); wait_(.5f); saw(true); if (online) say(2.6f, "%s saws off the barrel. The next live shell does " CU_ "2 damage\4.", A->name); else say(2.6f, "%s saws off the barrel. His next live shell does " CU_ "2 damage\4.", A->name); wait_(1); break;
    case IT_BEER: { snd("beer", 1); wait_(.5f); const bool l = next_shell(); snd("rack", 1); eject(l, fire_from(&W.sg)); char b[60]; snprintf(b, sizeof b, "%s drinks a beer and racks out", A->name); say_shell(b, l); wait_(1.3f); break; }
    case IT_CIGS: he_smokes(A); break;
  }
}
static void look_at_T(void *a) { W.look_to = vadd(head_of(a), v3(0, -.08f, 0)); }
static Player *they_shoot(Player *A, Player *T) {
  Npc *n = A->n; const bool self = T == A; aim_n = n; aim_t = T;
  if (!B.hold || B.hn != n) { sg_put(rest); B.hn = n; B.hold = true; B.self = false; done(sg_to(he_pose, HE_READY, .8f, IN_OUT)); }
  if (self) say(0, "%s turns the shotgun on %s.", A->name, online ? "themselves" : "himself"); else say(0, "%s turns the shotgun on %s.", A->name, T->me ? "you" : T->name);
  if (online) looks(A);
  n->look = self && online ? v3(0, .95f, 0) : self ? SEAT : head_of(T); if (!self && T->n) T->n->look = head_of(A);
  { const int id = self ? sg_to(he_pose, HE_SELF, .8f, IN_OUT) : sg_to(aim_pose, 0, .8f, IN_OUT); after(.3f, he_self, self ? A : NULL); done(id); }
  if (T->me) W.stress_to = .9f; else { T->n->fear = .9f; if (!self) after(.5f, look_at_T, T); }
  wait_(rnd(.9f, 1.8f));
  const bool live = next_shell(); const int dmg = B.saw ? 2 : 1; rounds++; H.saying = false; const V3 muz = to_world(&W.sg.g, v3(0, .035f, sg_muzzle(&W.sg)));
  if (T->me) {
    if (live) { eject(true, fire_from(&W.sg)); saw(false); hit_me(dmg); }
    else { snd("dry", 1); W.kick = .15f; eject(false, fire_from(&W.sg)); saw(false); say(2, online ? "Blank." : "Blank. " CU_ "Your turn.\4"); snd("exhale", 1); wait_(.8f); }
    if (!B.me->hp) knocked(B.me);
    he_puts_down(n); return next_to(A);
  }
  if (live) {
    snd("boom", 1); W.kick = self ? .2f : .3f; lamp_kick(.3f); W.flash_at = muz; W.flash = 7; hurt(0xffffff, .2f, .3f); eject(true, fire_from(&W.sg)); saw(false); hit_him(T, dmg, muz);
    if (!T->hp) knocked(T);
    he_puts_down(n); return next_to(A);
  }
  snd("dry", 1); eject(false, fire_from(&W.sg)); saw(false);
  if (!self) { T->n->fear = .3f; say(1.8f, "Blank. %s lives.", T->name); wait_(.9f); he_puts_down(n); return next_to(A); }
  n->fear = .3f; say(2, "Blank. " CU_ "%s goes again.\4", A->name); wait_(1);
  if (!B.n) { he_puts_down(n); return A; }
  B.self = false; done(sg_to(he_pose, HE_READY, .6f, IN_OUT)); return A;
}
static Player *their_turn(Player *A) {
  Npc *n = A->n; int st = 0; B.cur = A;
  if (online) { opp("%s's turn · Round %d of 3", A->name, B.rnd + 1); W.look_to = vadd(head_of(A), v3(0, -.1f, 0)); looks(A); say(0, "%s's turn…", A->name); } else { opp("%s · Round %d of 3", A->name, B.rnd + 1); look_npc(); W.look_to.y -= .06f; }
  if (!B.me->out) W.stress_to = clampf(.35f + (B.max - B.me->hp) * .1f, 0, .8f);
  n->fear = .3f + (B.max - A->hp) * .12f; if (!online) { wait_(.6f); if (A->nitems) he_puts_down(n); }
  for (;;) {
    Act a = {-1, NULL};
    if (!online) a = dealer(&st, A);
    else {
      json_t *m; while (!(m = rn_take_from("bsact", A->id)) && !rn_gone(A->id)) yield();
      if (!m) { he_puts_down(n); gone_(A); return next_to(A); }
      if (!strcmp(jstr(m, "a"), "item")) { for (int k = 0; k < IT_N; k++) if (!strcmp(KEY[k], jstr(m, "k"))) a.item = k; if (a.item >= 0 && has(A, a.item) < 0) a.item = -1; } else if (!strcmp(jstr(m, "a"), "shoot")) a.t = by_id(jstr(m, "t"));
      json_decref(m);
    }
    if (a.item >= 0) { H.saying = false; their_item(A, a.item); if (!B.n) return A; if (online) W.look_to = vadd(head_of(A), v3(0, -.1f, 0)); continue; }
    if (a.t) { H.saying = false; return they_shoot(A, a.t); }
  }
}
static void party_end(bool win, Player *w) {
  R.onGames++; if (win) R.onWins++; rr_keep(); rn_end();
  bool alone = true; for (int i = 0; i < B.N; i++) if (!B.P[i].me && !B.P[i].gone) alone = false;
  if (dropped) strcpy(H.end.text, "You lost your connection to the table."); else if (win && alone) strcpy(H.end.text, "Everyone else left the table. You win."); else if (win) snprintf(H.end.text, sizeof H.end.text, "You were the last one standing. Rounds won: " CU_ "%d/3\4", B.won);
  else if (w) snprintf(H.end.text, sizeof H.end.text, CU_ "%s\4 was the last one standing.", w->name); else strcpy(H.end.text, "Nobody was left standing.");
  end_screen(win, dropped || rn_alone() ? "Find a new match" : "Play again", 2, R.onWins, "Online wins", R.onGames, "Online games");
  if (dropped) rn_leave();
}
static void buckshot(void) {
  rounds = 0; B.won = B.step = 0; dropped = false; take_seats(); rr_state = ST_GAME; H.on = H.bs = true; counts(); B.cur = NULL; B.max = 2; for (int i = 0; i < B.N; i++) B.P[i].hp = 2;
  W.pos = eye; W.fov_to = fov_; W.stress_to = .15f; cam_home(); if (online) { W.look = W.look_to; looks(NULL); } else look_npc();
  if (!online) {
    R.bs_in_game = 1; R.bsGames++; rr_keep(); opp("%s", npc->name); wait_(.5f); npc->look = SEAT;
    say(3.2f, "Buckshot. Your dealer tonight is " CU_ "%s\4. Three rounds. Survive the third and you win.", npc->name); wait_(3);
  } else {
    char l[140] = ""; int n = 0; for (int i = 0; i < B.N; i++) if (!B.P[i].me) { if (n) strcat(l, ++n == B.N - 1 ? " and " : ", "); else n++; strcat(l, B.P[i].name); }
    if (B.N > 2) opp("%d players · Online", B.N); else opp("%s · Online", l);
    wait_(.5f); if (B.N > 2) say(4, "Buckshot with " CU_ "%s\4. Three rounds. Be the last one standing in the third and you win.", l); else say(4, "Buckshot against " CU_ "%s\4, a real person. Three rounds. Survive the third and you win.", l);
    wait_(3.4f);
  }
  Player *winner = NULL;
  for (int r = 0; r < 3; r++) {
    B.rnd = r; B.max = ROUND[r].hp; B.n = B.live = B.blank = 0; B.known = -1; saw(false); int stay = 0;
    for (int i = 0; i < B.N; i++) { Player *p = &B.P[i]; p->nitems = 0; lay(p); p->cuffs = 0; if (!p->gone) { p->hp = B.max; p->out = false; stay++; } }
    if (stay < 2) break;
    { char b[20], s[90]; snprintf(b, sizeof b, "ROUND %d", r + 1); snprintf(s, sizeof s, r == 0 ? "%d charges each. No items." : r == 1 ? "%d charges each. Items with every load." : "%d charges each. The defibrillator is cut. No coming back.", B.max); banner(b, s, 1, 2.8f); }
    B.cur = NULL; if (online) opp("Round %d of 3 · %d players", r + 1, alive()); else opp("%s · Round %d of 3", npc->name, r + 1);
    wait_(2.4f);
    Player *next = online ? &B.P[r % B.N] : B.me; if (!ALIVE(next)) next = next_to(next);
    while (alive() > 1) {
      Player *A = next;
      if (online) { A = boundary(next); if (!A) break; }
      else if (!B.n) { bool sh[8], no[6] = {0}; u8 add[6][8]; int n, nadd[6]; roll_load(sh, &n, add, nadd, no); load(sh, n, add, nadd); A = B.me; }
      if (A->cuffs) {
        A->cuffs = 0; B.cur = A; if (A->me) say(2.4f, "You're cuffed. " CU_ "You skip this turn.\4"); else say(2.4f, online ? "%s is cuffed and " CU_ "skips their turn\4." : "%s is cuffed and " CU_ "skips his turn\4.", A->name);
        snd("cuffs", 1); wait_(2); next = next_to(A); continue;
      }
      next = A->me ? my_turn() : their_turn(A);
    }
    if (dropped) { party_end(false, NULL); return; }
    Player *last = NULL; stay = 0; for (int i = 0; i < B.N; i++) { if (ALIVE(&B.P[i])) last = &B.P[i]; stay += !B.P[i].gone; }
    if (alive() != 1) last = NULL;
    if (last && last->me) B.won++;
    if (r == 2 || stay < 2) { winner = last; if (!winner && stay == 1) for (int i = 0; i < B.N; i++) if (!B.P[i].gone) winner = &B.P[i]; break; }
    B.cur = NULL; W.stress_to = .15f;
    if (!online) {
      if (last && last->me) {
        wait_(.8f); Npc *n = npc; say(0, "The defibrillator shocks him back to life…"); snd("zap", 1); hurt(0x9ad4ff, .55f, .6f); n->alive = true; n->slump = 0; arm_home(&n->R); arm_home(&n->L); n->fear = .4f; n->mouth_open = .6f; wait_(1.6f); n->mouth_open = 0; H.saying = false;
      } else { Npc *n = npc; B.hold = B.self = false; B.hn = NULL; arm_grip(&n->R, GRIP); arm_grip(&n->L, GRIP); arm_home(&n->R); arm_home(&n->L); }
      continue;
    }
    cam_home(); if (!last) say(0, "Round %d is over.", r + 1); else if (last->me) say(0, CU_ "You win round %d.\4", r + 1); else say(0, "%s wins round %d.", last->name, r + 1);
    wait_(2.6f); int outs = 0; Player *one = NULL; for (int i = 0; i < B.N; i++) if (B.P[i].out && !B.P[i].gone) { outs++; one = &B.P[i]; }
    if (outs) {
      if (outs > 1) say(0, "The defibrillator shocks them all back to life…"); else say(0, "The defibrillator shocks %s back to life…", one->me ? "you" : one->name);
      snd("zap", 1); hurt(0x9ad4ff, .55f, .6f);
      for (int i = 0; i < B.N; i++) { Player *p = &B.P[i]; if (p->out && !p->gone && p->n) { Npc *n = p->n; n->alive = true; n->slump = 0; arm_home(&n->R); arm_home(&n->L); n->fear = .4f; n->mouth_open = .6f; } }
      if (B.me->out) { W.pos = eye; cam_home(); W.look = W.look_to; }
      wait_(1.6f); for (int i = 0; i < B.N; i++) if (B.P[i].n) B.P[i].n->mouth_open = 0;
    }
    H.saying = false;
  }
  const bool win = winner && winner->me; B.cur = NULL; W.stress_to = .1f;
  if (!online) {
    if (!win) {
      const int lost = R.bsStreak; R.bsStreak = 0; R.bs_in_game = 0; rr_keep(); hud_off(); hush(); wait_(.6f);
      if (lost) snprintf(H.end.text, sizeof H.end.text, "You ran out of charges in the last round. Your streak of " CU_ "%d\4 is over.", lost); else strcpy(H.end.text, "You ran out of charges in the last round.");
      end_screen(false, "Try again", 4, R.bsStreak, "Streak", R.bsBest, "Best", R.bsWins, "Wins", R.bsGames, "Games"); return;
    }
    R.bsStreak++; R.bsWins++; const bool nb = R.bsStreak > R.bsBest; if (nb) R.bsBest = R.bsStreak; R.bs_in_game = 0; rr_keep(); counts(); H.bump = .6f; wait_(1.4f); hush(); hud_off(); wait_(2); H.blood.fade = .8f; wait_(.8f); blood_gone();
    snprintf(H.end.text, sizeof H.end.text, nb ? "New best streak: " CU_ "%d\4 · Rounds won: " CU_ "%d/3\4" : "Win streak: " CU_ "%d\4 · Rounds won: " CU_ "%d/3\4", R.bsStreak, B.won);
    end_screen(true, "Next dealer", 4, R.bsStreak, "Streak", R.bsBest, "Best", R.bsWins, "Wins", R.bsGames, "Games"); return;
  }
  bool alone = true; for (int i = 0; i < B.N; i++) if (!B.P[i].me && !B.P[i].gone) alone = false;
  if (win) say(0, alone ? "Everyone else has left the table. " CU_ "You win.\4" : CU_ "You're the last one standing.\4"); else if (winner) say(0, CU_ "%s\4 is the last one standing.", winner->name); else say(0, "Nobody is left standing.");
  if (win) { H.streak = R.onWins + 1; H.bump = .6f; }
  if (winner && winner->n) { winner->n->look = eye; winner->n->fear = 0; }
  wait_(3.2f); hush(); hud_off(); wait_(1.2f); H.blood.fade = .8f; wait_(.8f); blood_gone(); party_end(win, winner);
}

// ---------- starting, stopping and a frame ----------
void rr_reset_table(bool face) {
  for (int i = 1; i < 5; i++) npcs[i].on = false;
  memset(&B, 0, sizeof B); B.known = -1; W.party = false; W.R = .42f; rest = (Pose){v3(.02f, TOP + .024f, .04f), q_from(v3(1, 0, .12f), v3(0, 0, -1))}; eye = SEAT; fov_ = 62;
  if (face || !npc->on || !npc->alive) npc_new(npc);
  else { Arm *a[] = {&npc->R, &npc->L}; for (int i = 0; i < 2; i++) { arm_home(a[i]); a[i]->grip = GRIP; a[i]->curl = true; a[i]->tremor = a[i]->trig = 0; } npc->root.p = v3(0, 0, 0); npc->root.q = Q1; npc->fear = npc->mouth_open = npc->shrug_to = npc->lean_extra = npc->away = npc->lip = npc->mutter = 0; npc->shut = npc->hold_breath = npc->smoking = false; npc->look = SEAT; }
  place_gun(AT_CENTER); W.tgun.angle = 0; turn_cyl(&W.tgun, 0); gun_cock(&W.tgun, 0); gun_pull(&W.tgun, 0); fall.on = false; W.tgun_on = !R.bs; W.sg_on = R.bs; saw(false); sg_put(rest); sg_driven = false;
  memset(W.shown, 0, sizeof W.shown); memset(W.flying, 0, sizeof W.flying); memset(W.item, 0, sizeof W.item); memset(&W.coin, 0, sizeof W.coin); clear_bits();
  W.mist_on = W.wall_on = W.pool_on = W.table_on = W.flame_on = false; W.dark = W.dark_to = 0; W.rig_on = W.srig_on = W.crig_on = W.srig_self = false; W.hold = W.my_trig = W.sg_trig = W.flash = 0; W.holding = false;
  W.pos = SEAT; W.roll = W.roll_to = W.kick = 0; W.fov_to = 62; look_npc(); W.look = W.look_to; W.stress = W.stress_to = .1f;
  H.end.on = false; H.blood.on = false; hush(); H.say_a = H.big_a = 0; H.on = H.bs = false;
}
static float soft_t; static void (*then_)(void);
static void fade_in(void) { const bool bs = R.bs; wait_(.65f); rr_reset_table(true); W.mode = CAM_SEAT; W.fov = 62; black(0, .9f); if (bs) buckshot(); else roulette(); }
static void sit(void) {
  const V3 a = W.cam.p, l = W.look; rr_reset_table(true); W.mode = CAM_MOVE; W.pos = a; W.look = W.look_to = l;
  typedef struct { V3 a, l; } C2; const C2 c = {a, l};
  for (float t0 = gt; gt - t0 < 1.8f;) { const float k = ease(IN_OUT, clampf((gt - t0) / 1.8f, 0, 1)); W.pos = vlerp(c.a, SEAT, k); W.look = W.look_to = vlerp(c.l, v3(0, 1.2f, NPC_Z + .1f), k); yield(); }
  W.pos = SEAT; W.mode = CAM_SEAT; if (R.bs) buckshot(); else roulette();
}
void rr_start(void) {
  memset(&W, 0, sizeof W); memset(&H, 0, sizeof H); memset(npcs, 0, sizeof npcs); gt = 0; running = 0; rr_paused = false; online = false; soft_t = 0; then_ = NULL;
  gun_new(&W.tgun); gun_new(&W.fgun); shotgun_new(&W.sg); shotgun_new(&W.fsg); node(&W.cam, NULL); node(&W.rig, &W.cam); node(&W.srig, &W.cam); node(&W.crig, &W.cam); W.fgun.g.up = &W.rig; W.fsg.g.up = &W.srig;
  W.fov = W.real_fov = 62; W.flick = 1; W.shake = 1; stop_all(); rr_reset_table(true); rr_title(); W.look = W.look_to; lamp_kick(.08f); W.cam.p = v3(1.7f, 1.75f, 1.65f);
}
void rr_title(void) {
  if (rn.on) { if (rr_state == ST_GAME && online) { R.onGames++; rr_keep(); } rn_leave(); }
  stop_all(); online = false; rr_state = ST_TITLE; rr_paused = false;
  if (R.in_game) { R.in_game = 0; R.streak = 0; rr_keep(); }
  if (R.bs_in_game) { R.bs_in_game = 0; R.bsStreak = 0; rr_keep(); }
  rr_reset_table(!npc->alive); W.mode = CAM_TITLE; W.look_to = W.look = v3(0, .95f, -.35f); W.stress_to = .05f; black(0, .9f);
}
void rr_sit_down(void) { stop_all(); online = false; run(sit); }
void rr_again(void) { stop_all(); online = false; black(1, .6f); H.end.on = false; run(fade_in); }
void rr_online_start(void) { stop_all(); online = true; if (!rn.party) rn_new_game(); R.bs = rn.bs; black(1, .6f); H.end.on = false; rr_paused = false; run(fade_in); }
void rr_left(void) { if (rr_state == ST_GAME && online && !rn.party) { stop_all(); H.blood.on = false; W.rig_on = false; W.hold = 0; W.holding = false; black(0, .9f); hush(); online_end(true, true); } }

static void noises(float dt) {                     // your heart, your breath, the clock and the bulb
  static float beat, breath, tick, drone;
  if (rr_paused) return;
  const float s = W.stress; const bool dead = H.black > .9f && !H.on;
  if ((drone -= dt) <= 0) { snd("drone", .25f + s * .75f); drone = 2.4f; }
  if (dead) { beat = .3f; return; }
  if ((beat -= dt) <= 0) { snd("beat", (.12f + s * .65f) / .77f); beat = 60 / (58 + s * 92); }
  if (W.holding && (breath -= dt) <= 0) { snd("breath", (.03f + s * .05f) / .08f); breath = 2.6f - s * 1.3f; }
  if (rr_state == ST_GAME && (tick -= dt) <= 0) { snd("tick", .25f); tick = 1; }
}
static void hang_on(float dt) {
  const float tr = W.shake * (.0006f + W.stress * .0025f + W.hold * .002f), t = gt;
  W.rig.p = vadd(my.p, vmul(v3(sinf(t * 19.3f) + sinf(t * 31.7f) * .5f, sinf(t * 23.1f + 1) + sinf(t * 37.3f) * .4f, sinf(t * 17.7f + 2) * .5f), tr)); W.rig.q = my.q;
  const float t2 = W.shake * (.0008f + W.stress * .003f);
  W.srig.p = vadd(sf_cur.p, vmul(v3(sinf(t * 19.3f) + sinf(t * 31.7f) * .5f, sinf(t * 23.1f + 1), sinf(t * 17.7f + 2) * .5f), t2)); W.srig.q = sf_cur.q; W.crig.p = cig_cur.p; W.crig.q = cig_cur.q;
  if (sg_driven) { W.sg.g.p = sg_cur.p; W.sg.g.q = sg_cur.q; }
  if (B.hold && B.hn) {                           // his hands stay on the gun
    Npc *n = B.hn; arm_grip(&n->R, B.self ? PUMP : GRIP); arm_grip(&n->L, B.self ? BARREL : PUMP); if (!B.self) n->R.curl = false;
    const Node *a[2] = {B.self ? &W.sg.aP : &W.sg.aR, B.self ? &W.sg.aF : &W.sg.aP}; Arm *h[2] = {&n->R, &n->L};
    for (int i = 0; i < 2; i++) { const Pose p = seat_pose(n, (Pose){to_world(a[i], v3(0, 0, 0)), world_q(a[i])}); h[i]->pos = p.p; h[i]->q = p.q; }
  }
  for (int i = 0; i < SHELLS; i++) {
    Shell *e = &W.flying[i]; if (!e->on || !e->moves) continue;
    e->v.y -= 9.8f * dt; e->p = vmad(e->p, e->v, dt); e->r.x += e->w.x * dt; e->r.z += e->w.z * dt; const float f = (e->p.y > TOP - .15f && on_table(e->p) ? TOP : 0) + .011f;
    if (e->p.y < f) { e->p.y = f; if (fabsf(e->v.y) > .6f) { e->v.y *= -.35f; e->v.x *= .5f; e->v.z *= .5f; snd("drop", 1); } else { e->moves = false; e->r = v3(PI_ / 2, rnd(0, 6), 0); } }
  }
  if (fall.on) {
    Node *g = &W.tgun.g; fall.v.y -= 9.8f * dt; g->p = vmad(g->p, fall.v, dt); g->q = q_mul(g->q, q_xyz(fall.w.x * dt, fall.w.y * dt, fall.w.z * dt));
    if (g->p.y < .025f) { g->p.y = .025f; if (fabsf(fall.v.y) > .8f) { snd("clatter", 1); fall.v.y *= -.3f; fall.v.x *= .5f; fall.v.z *= .5f; fall.w = vmul(fall.w, .4f); } else fall.on = false; }
  }
}
static void coin(float dt) {
  if (W.coin.phase == COIN_SPIN) { W.coin.phi += W.coin.w * dt; W.coin.theta = PI_ / 2 + sinf(gt * 2.3f) * .05f; }
  else if (W.coin.phase == COIN_FALL) {
    W.coin.k = fminf(1, W.coin.k + dt / 1.9f); const float e = powf(W.coin.k, 2.2f); W.coin.theta = lerpf(PI_ / 2, W.coin.target, e); W.coin.w = 26 + e * 40; W.coin.phi += W.coin.w * dt * (1 - e * .5f);
    if (gt - W.coin.tick > lerpf(.16f, .025f, e)) { W.coin.tick = gt; snd("rattle", .4f + e * .6f); }
    if (W.coin.k >= 1) { W.coin.phase = COIN_REST; W.coin.wob = 1; snd("land", 1); }
  } else if (W.coin.phase == COIN_REST) { W.coin.wob = fmaxf(0, W.coin.wob - dt * 2.2f); W.coin.theta = W.coin.target + sinf(gt * 40) * .05f * W.coin.wob; }
}
void rr_step(float dt) {
  static float rt; rt += dt;
  if (!rr_paused) {
    gt += dt; step_time();
    if (H.hold) H.hold_p = H.down || H.auto_ ? fminf(1, H.hold_p + dt / 1.5f) : fmaxf(0, H.hold_p - dt * 1.4f);
    go_on();
  }
  W.stress += (W.stress_to + W.hold * .25f - W.stress) * (1 - expf(-dt * 1.2f));
  W.lamp_vx += (-W.lamp_ax * 9 - W.lamp_vx * .25f) * dt; W.lamp_vz += (-W.lamp_az * 9 - W.lamp_vz * .25f) * dt; W.lamp_ax += W.lamp_vx * dt; W.lamp_az += W.lamp_vz * dt; if (fabsf(W.lamp_ax) + fabsf(W.lamp_az) < .01f) lamp_kick(.02f);
  float f = 1; if (W.flick_t > 0) { W.flick_t -= dt; f = CHANCE(.5f) ? rnd(.05f, .4f) : 1; } else if (CHANCE(dt * (.06f + W.stress * .25f))) W.flick_t = rnd(.08f, .35f);
  W.flick = f * (.97f + sinf(rt * 50) * .015f); W.flash = fmaxf(0, W.flash - dt * 40); W.dark += (W.dark_to - W.dark) * (1 - expf(-dt * 1.5f));
  if (!rr_paused) {
    for (int i = 0; i < 5; i++) if (npcs[i].on) npc_update(&npcs[i], dt, gt);
    hang_on(dt); coin(dt);
    if (H.say_t > 0 && (H.say_t -= dt) <= 0) H.saying = false;
    if (H.big_t > 0 && (H.big_t -= dt) <= 0) H.bigging = false;
  }
  H.say_a = clampf(H.say_a + (H.saying ? dt : -dt) / .3f, 0, 1); H.big_a = clampf(H.big_a + (H.bigging ? dt : -dt) / .35f, 0, 1); H.ask_t += dt; if (H.bump > 0) H.bump -= dt;
  if (H.black < H.black_to) H.black = fminf(H.black_to, H.black + dt * H.black_v); else if (H.black > H.black_to) H.black = fmaxf(H.black_to, H.black - dt * H.black_v);
  H.flash = fmaxf(0, H.flash - H.flash_v * dt); if (H.blood.fade > 0) { H.blood.op -= dt / .8f; if (H.blood.op < 0) H.blood.op = 0; }
  noises(dt); rr3_camera(dt, rt);
}
