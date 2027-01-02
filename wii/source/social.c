// Social, as on the website: everyone's posts, likes, comments and profiles, friends, and private messages.
// Videos show their picture; calls, voice notes and uploads stay on the website.
#include "shop.h"
#include "account.h"
#include "audio.h"
#include "catalog.h"
#include "net.h"
#include "online.h"
#include "pic.h"
#include "save.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define BLUE look(0x1d9fceff, 0x4aa3ffff)
#define GREY 0x8b959bff
#define HEART 0xe8506aff
#define EMPTY look(0xb9c1c6ff, 0x5a5a64ff)                      // a heart that isn't filled in

static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static double num(json_t *o, const char *k) { return json_number_value(json_object_get(o, k)); }
static bool me(const char *n) { return signed_in() && !strcasecmp(n, save.name); }
static bool plain_id(const char *s) { if (!*s || strlen(s) > 20) return false; for (; *s; s++) if (!(*s == '_' || (*s >= '0' && *s <= '9') || ((*s | 32) >= 'a' && (*s | 32) <= 'z'))) return false; return true; }
static void lower(char *d, const char *s, int n) { int i = 0; for (; s[i] && i < n - 1; i++) d[i] = s[i] >= 'A' && s[i] <= 'Z' ? s[i] + 32 : s[i]; d[i] = 0; }
static bool online(void) {
  for (int i = 0; i < 400 && net_state() == NET_STARTING; i++) usleep(50000);
  return net_state() == NET_UP;
}
static const char *ago(double at) {
  static char b[16];
  double s = (net_now() - at) / 1000;
  if (s < 60) return "now";
  if (s < 3600) snprintf(b, sizeof b, "%dm", (int)(s / 60));
  else if (s < 86400) snprintf(b, sizeof b, "%dh", (int)(s / 3600));
  else if (s < 604800) snprintf(b, sizeof b, "%dd", (int)(s / 86400));
  else snprintf(b, sizeof b, "%dw", (int)(s / 604800));
  return b;
}
static const char *many(int n, const char *w) { static char b[4][40]; static int i; i = (i + 1) & 3; snprintf(b[i], sizeof b[i], "%d %s%s", n, w, n == 1 ? "" : "s"); return b[i]; }

// ---------- asking the server for something ----------
typedef struct Act Act;
struct Act {
  Act *next;
  const char *method;
  char path[160], a[24], b[24];                // a, b: whatever `then` needs to know
  json_t *body, *r;
  u8 *rgb;                                     // a 360 x 360 picture to send along
  volatile bool done;
  int st;
  void (*then)(Act *);
};
static Act *acts;
static void act_job(void *p) {
  Act *a = p;
  if (a->rgb) {
    char *s = pic_encode(a->rgb, 360, 360);
    free(a->rgb); a->rgb = NULL;
    json_object_set_new(a->body, "poster", json_string(s ? s : ""));
    free(s);
  }
  if (online()) a->st = http_json(a->method, a->path, save.token, a->body, &a->r); else if (a->body) json_decref(a->body);
  a->done = true;
}
static Act *ask_with(const char *path, json_t *body, u8 *rgb, void (*then)(Act *), const char *x, const char *y) {
  Act *a = calloc(1, sizeof *a);
  a->method = body ? "POST" : "GET";
  a->body = body; a->rgb = rgb; a->then = then;
  snprintf(a->path, sizeof a->path, "%s", path);
  snprintf(a->a, sizeof a->a, "%s", x ? x : "");
  snprintf(a->b, sizeof a->b, "%s", y ? y : "");
  a->next = acts; acts = a;
  net_begin();
  job(act_job, a);
  return a;
}
static Act *ask(const char *path, json_t *body, void (*then)(Act *), const char *x, const char *y) { return ask_with(path, body, NULL, then, x, y); }
static void acts_tick(void) {
  for (Act **p = &acts; *p;) {
    Act *a = *p;
    if (!a->done) { p = &a->next; continue; }
    *p = a->next;
    if (a->then) a->then(a);
    json_decref(a->r);
    free(a);
    p = &acts;                                 // `then` can have added some
  }
}

// ---------- messages to the player ----------
enum { D_NONE, D_SAY, D_SIGNIN, D_COMMENT, D_REPORT, D_DELETE, D_UNFRIEND };
static int dlg;
static char dlg_text[160];
static void say(const char *s) { snprintf(dlg_text, sizeof dlg_text, "%s", s); dlg = D_SAY; }
static bool went_wrong(Act *a) {
  if (a->st == 200) return false;
  const char *e = str(a->r, "error");
  say(!a->st ? "Couldn't reach The Arcade. Check your Internet and try again."
      : a->st == 401 ? "Sign in again to do that."
      : !strcmp(e, "banned_link") ? "Links and that word aren't allowed here."
      : !strcmp(e, "slow") ? "Slow down a little and try again."
      : !strcmp(e, "you_blocked") ? "You blocked this player. Unblock them on the website first."
      : !strcmp(e, "no_account") ? "That account doesn't exist any more."
      : !strcmp(e, "too_many") ? "You've reached the limit for that."
      : a->st == 403 ? "The Arcade's server isn't letting Wiis in yet. It needs its small Wii update first."
      : a->st == 404 ? "That isn't there any more." : "Something went wrong. Try again.");
  return true;
}

// ---------- friends and conversations, kept up to date by the server ----------
static json_t *soc;                            // { f: friends, c: conversations, b: blocked }
static char soc_for[20], blocked[64][20];
static volatile int nblocked;
static volatile bool soc_in;
static int soc_bad;
static Chan *live;
static u32 live_again;
static json_t *part(const char *k) { return json_object_get(soc, k); }
static json_t *friend_of(const char *name) { char k[20]; lower(k, name, sizeof k); return json_object_get(part("f"), k); }
static void got_soc(Act *a) {
  if (strcmp(a->a, save.name)) return;          // somebody else has signed in since
  if (a->st != 200) { soc_bad = a->st ? a->st : -1; soc_in = true; return; }
  json_decref(soc);
  soc = json_incref(a->r);
  soc_bad = 0;
  const char *k; json_t *v;
  int n = 0;
  json_object_foreach(part("b"), k, v) if (n < 64) snprintf(blocked[n++], 20, "%s", k);
  nblocked = n;
  soc_in = true;
}
static void load_soc(void) { ask("/acct/social", NULL, got_soc, save.name, NULL); }
static bool is_blocked(const char *n) { for (int i = 0; i < nblocked; i++) if (!strcasecmp(blocked[i], n)) return true; return false; }
static int unread(void) {
  const char *k; json_t *v;
  int n = 0;
  json_object_foreach(part("c"), k, v) n += (int)num(v, "un");
  json_object_foreach(part("f"), k, v) n += !strcmp(str(v, "st"), "in");
  return n;
}

// ---------- faces ----------
typedef struct { char n[20]; int st; Pic *pic; u32 used; } Face;       // 1 wanted, 2 asked for, 3 known
static Face faces[96];
typedef struct { char n[12][20]; Pic *pic[12]; int k; volatile bool done; bool ok; } FaceJob;
static FaceJob *fj;
static void face_job(void *p) {
  FaceJob *j = p;
  char path[320] = "/clips/avatars?n=";
  json_t *r = NULL;
  for (int i = 0; i < j->k; i++) { if (i) strcat(path, ","); strcat(path, j->n[i]); }
  if (online() && http_json("GET", path, NULL, NULL, &r) == 200) {
    j->ok = true;
    for (int i = 0; i < j->k; i++) j->pic[i] = pic_avatar(json_string_value(json_object_get(json_object_get(r, "av"), j->n[i])));
  }
  json_decref(r);
  j->done = true;
}
static void faces_tick(void) {
  if (fj && fj->done) {
    for (int i = 0; i < fj->k; i++) {
      bool put = false;
      for (int f = 0; f < 96; f++) if (faces[f].st == 2 && !strcmp(faces[f].n, fj->n[i])) { faces[f].st = 3; faces[f].pic = fj->pic[i]; put = true; }
      if (!put) pic_free(fj->pic[i]);
    }
    free(fj); fj = NULL;
  }
  if (fj || gFrame % 20) return;
  FaceJob *j = NULL;
  for (int f = 0; f < 96; f++) if (faces[f].st == 1 && (!j || j->k < 12)) {
    if (!j) j = calloc(1, sizeof *j);
    strcpy(j->n[j->k++], faces[f].n);
    faces[f].st = 2;
  }
  if (j) { fj = j; net_begin(); job(face_job, j); }
}
static Col hue(const char *k) {                 // the website's colour for a name: hsl(hue, 55%, 42%)
  int h = 0;
  for (; *k; k++) h = (h * 31 + (u8)*k) % 360;
  float c = .55f * .84f, x = c * (1 - fabsf(fmodf(h / 60.f, 2) - 1)), m = .42f - c / 2, r = 0, g = 0, b = 0;
  switch (h / 60) { case 0: r = c; g = x; break; case 1: r = x; g = c; break; case 2: g = c; b = x; break; case 3: g = x; b = c; break; case 4: r = x; b = c; break; default: r = c; b = x; }
  return (u32)((r + m) * 255) << 24 | (u32)((g + m) * 255) << 16 | (u32)((b + m) * 255) << 8 | 255;
}
static void face(float x, float y, float r, const char *name, bool group) {
  char k[20];
  lower(k, name, sizeof k);
  Face *f = NULL;
  if (!group && plain_id(k)) {
    Face *old = &faces[0];
    for (int i = 0; i < 96 && !f; i++) { if (faces[i].st && !strcmp(faces[i].n, k)) f = &faces[i]; else if (faces[i].st != 2 && (!faces[i].st || faces[i].used < old->used || old->st == 2)) old = &faces[i]; }
    if (!f && old->st != 2 && (!old->st || old->used + 2 < gFrame)) { pic_free(old->pic); memset(old, 0, sizeof *old); strcpy(old->n, k); old->st = 1; f = old; }
    if (f) f->used = gFrame;
  }
  circle(x, y, r + 2, LINE);
  if (f && f->pic) { circle(x, y, r + .5f, WHITE); tex_draw(&f->pic->t, x - r, y - r, r * 2, r * 2, WHITE); return; }
  circle(x, y, r, group ? GREY : hue(k));
  char c[2] = {group ? 'G' : *name >= 'a' && *name <= 'z' ? *name - 32 : *name ? *name : '?', 0};
  text(FM, r * 1.05f, x, y - r * .04f, AC, WHITE, c);
}

// ---------- posts ----------
#define MAXP 60
typedef struct { char id[12], by[20], ll[20], g[32], *t; char k; int lk, vw, cm, rp; bool me, bot; double at; float dur; Pic *pic; } Post;   // k: p hoto, t ext, c lip, v ideo or voice (o)
typedef struct Feed {
  char path[160];
  volatile bool quit, done;
  volatile int status, n;
  Post p[MAXP];
  char *buf, *meta;                            // the post that's coming in, and everything round the posts
  int len, cap, mlen, mcap, depth;
  bool in, instr, esc, seen;                   // `in`: past the start of the list
  json_t *info;
} Feed;
static Feed *old[16];

static bool feed_post(Feed *f) {
  if (f->n >= MAXP) return true;
  json_t *j = json_loadb(f->buf, f->len, 0, NULL);
  Post *p = &f->p[f->n];
  if (j && plain_id(str(j, "id")) && strlen(str(j, "id")) < sizeof p->id && plain_id(str(j, "by")) && !is_blocked(str(j, "by"))) {
    memset(p, 0, sizeof *p);
    const char *k = str(j, "k");
    snprintf(p->id, sizeof p->id, "%s", str(j, "id"));
    snprintf(p->by, sizeof p->by, "%s", str(j, "by"));
    snprintf(p->ll, sizeof p->ll, "%s", str(j, "ll"));
    snprintf(p->g, sizeof p->g, "%s", str(j, "g"));
    p->t = ui_readable(str(j, "t"));
    p->k = !strcmp(k, "photo") ? 'p' : !strcmp(k, "text") ? 't' : !strcmp(k, "voice") ? 'o' : !strcmp(k, "video") ? 'v' : 'c';
    p->lk = num(j, "lk"); p->vw = num(j, "vw"); p->cm = num(j, "cm"); p->at = num(j, "at"); p->dur = num(j, "dur");
    p->me = num(j, "me") != 0; p->bot = num(j, "bot") != 0;
    p->pic = pic_poster(json_string_value(json_object_get(j, "p")));
    f->n++;                                    // now the screen can have it
  }
  json_decref(j);
  return true;
}
static void keep(char **b, int *len, int *cap, char c, int most) {
  if (*len + 2 > *cap) { if (*cap >= most) return; char *n = realloc(*b, *cap = *cap ? *cap * 2 : 1024); if (!n) return; *b = n; }
  (*b)[(*len)++] = c; (*b)[*len] = 0;
}
// the answer is { …, "clips": [ {post}, {post}, … ], … }: each post is used as soon as all of it is here
static bool feed_bytes(void *arg, const char *s, int n) {
  Feed *f = arg;
  for (int i = 0; i < n && !f->quit; i++) {
    char c = s[i];
    if (f->in && (f->depth || c == '{')) {
      if (!f->depth) f->len = 0;
      keep(&f->buf, &f->len, &f->cap, c, 256 * 1024);
      if (f->instr) { if (f->esc) f->esc = false; else if (c == '\\') f->esc = true; else if (c == '"') f->instr = false; }
      else if (c == '"') f->instr = true;
      else if (c == '{') f->depth++;
      else if (c == '}' && !--f->depth) feed_post(f);
    } else if (!f->in || c != ',') {
      if (f->in) { f->in = false; f->seen = true; }               // the list has ended
      keep(&f->meta, &f->mlen, &f->mcap, c, 64 * 1024);
      if (!f->seen && ((f->mlen >= 9 && !memcmp(f->meta + f->mlen - 9, "\"clips\":[", 9)) || (f->mlen >= 7 && !memcmp(f->meta + f->mlen - 7, "\"clip\":", 7)))) f->in = true;
    }
  }
  return !f->quit;
}
static void feed_job(void *arg) {
  Feed *f = arg;
  for (int i = 0; i < 100 && signed_in() && !soc_in && !f->quit; i++) usleep(50000);      // who's blocked has to be known first
  f->status = online() && !f->quit ? http_stream(f->path, feed_bytes, f) : 0;
  if (f->meta && f->status == 200 && !f->quit) f->info = json_loads(f->meta, 0, NULL);
  free(f->buf); free(f->meta);
  f->buf = f->meta = NULL;
  f->done = true;
}
static Feed *feed_open(const char *path) {
  Feed *f = calloc(1, sizeof *f);
  snprintf(f->path, sizeof f->path, "%s%sme=%s", path, strchr(path, '?') ? "&" : "?", signed_in() ? save.name : "");
  net_begin();
  job(feed_job, f);
  return f;
}
static void feed_close(Feed *f) {
  if (!f) return;
  f->quit = true;
  for (;;) { for (int i = 0; i < 16; i++) if (!old[i]) { old[i] = f; return; } usleep(5000); for (int i = 0; i < 16; i++) if (old[i] && old[i]->done) { free(old[i]); old[i] = NULL; } }
}
static void feeds_tick(void) {
  for (int i = 0; i < 16; i++) if (old[i] && old[i]->done) {
    for (int k = 0; k < old[i]->n; k++) { free(old[i]->p[k].t); pic_free(old[i]->p[k].pic); }
    json_decref(old[i]->info);
    free(old[i]); old[i] = NULL;
  }
}

// ---------- where the player is ----------
enum { V_HOME, V_USER, V_POST, V_PEOPLE, V_MSGS, V_CHAT, V_NEW };
typedef struct { int type, i, tab; Feed *f; bool own; float pos, to; char name[44], key[24]; } View;
#define DEEP 8
static View vs[DEEP];
static int vn;
#define TOP (&vs[vn - 1])
enum { K_NONE, K_COMMENT, K_FIND, K_MSG, K_POST };
static int typing;
static char reply[20];
static char draft[204];
static int colour;
static bool sending;

static void pop(void) { if (!vn) return; View *v = &vs[--vn]; if (v->own) feed_close(v->f); memset(v, 0, sizeof *v); }
static View *push(int type) {
  while (vn >= DEEP) { View *v = &vs[1]; if (v->own) feed_close(v->f); memmove(v, v + 1, sizeof *v * (DEEP - 2)); vn--; while (vn > 1 && vs[1].type == V_POST && !vs[1].own) { memmove(&vs[1], &vs[2], sizeof *v * (--vn - 1)); } }
  View *v = &vs[vn++];
  memset(v, 0, sizeof *v);
  v->type = type;
  return v;
}
static const char *const tabs[4] = {"foryou", "following", "new", "top"};
static void home_load(View *v) {
  char p[64];
  if (v->own) feed_close(v->f);
  snprintf(p, sizeof p, "/clips/feed?tab=%s", tabs[v->tab]);
  v->f = feed_open(p); v->own = true; v->pos = v->to = 0;
}
static void user_load(View *v) {
  char p[64];
  if (v->own) feed_close(v->f);
  snprintf(p, sizeof p, "/clips/user?name=%s", v->name);
  v->f = feed_open(p); v->own = true; v->pos = v->to = 0;
}
static void open_user(const char *name) {
  if (!plain_id(name)) return;
  View *v = push(V_USER);
  snprintf(v->name, sizeof v->name, "%s", name);
  user_load(v);
}
static bool needs_account(void) { if (signed_in()) return false; dlg = D_SIGNIN; return true; }

// ---------- who you follow ----------
static json_t *fol;                            // the names, in small letters, as { name: true }
static bool follows(const char *n) { char k[20]; lower(k, n, sizeof k); return json_object_get(fol, k) != NULL; }
static void set_follow(const char *n, bool on) { char k[20]; lower(k, n, sizeof k); if (!fol) return; if (on) json_object_set_new(fol, k, json_true()); else json_object_del(fol, k); }
static void did_follow(Act *a) { if (went_wrong(a)) set_follow(a->a, !*a->b); }
static void follow(const char *n, bool on) {
  if (needs_account()) return;
  if (!fol) fol = json_object();
  set_follow(n, on);
  ask("/clips/follow", json_pack("{s:s,s:b}", "name", n, "on", on), did_follow, n, on ? "1" : "");
}
static void did_friend(Act *a) { if (!went_wrong(a)) load_soc(); }
static void befriend(const char *n, bool on) {
  if (needs_account()) return;
  ask("/acct/friend", json_pack("{s:s,s:s}", "name", n, "op", on ? "add" : "remove"), did_friend, n, NULL);
}

// ---------- likes, comments and views ----------
typedef struct { char i[12], n[20], re[20], *t; int lk; bool me; double at; } Cm;
static struct { char post[12]; bool in, bad; int n; Cm c[200]; } cms;
static int picked_cm;
static float cm_end;                           // after writing one: go to the end
static void each_post(const char *id, int like, int ncm) {        // the same post can be on more than one page
  for (int i = 0; i < vn; i++) if (vs[i].own) for (int k = 0; k < vs[i].f->n; k++) {
    Post *p = &vs[i].f->p[k];
    if (strcmp(p->id, id)) continue;
    if (like >= 0 && p->me != (like != 0)) { p->me = like; p->lk += like ? 1 : -1; if (like) snprintf(p->ll, sizeof p->ll, "%s", save.name); }
    if (ncm >= 0) p->cm = ncm;
  }
}
static void did_like(Act *a) { if (went_wrong(a)) each_post(a->a, *a->b ? 0 : 1, -1); }
static void like(Post *p) {
  if (needs_account()) return;
  bool on = !p->me;
  each_post(p->id, on, -1);
  if (on) sfx(S_MERGE);
  ask("/clips/like", json_pack("{s:s,s:b}", "id", p->id, "on", on), did_like, p->id, on ? "1" : "");
}
static void add_cm(json_t *j) {
  if (is_blocked(str(j, "n"))) return;
  if (cms.n == 200) { free(cms.c[0].t); memmove(cms.c, cms.c + 1, sizeof(Cm) * --cms.n); }
  Cm *c = &cms.c[cms.n++];
  memset(c, 0, sizeof *c);
  snprintf(c->i, sizeof c->i, "%s", str(j, "i")); snprintf(c->n, sizeof c->n, "%s", str(j, "n")); snprintf(c->re, sizeof c->re, "%s", str(j, "re"));
  c->t = ui_readable(str(j, "t")); c->lk = num(j, "lk"); c->me = num(j, "me") != 0; c->at = num(j, "at");
}
static void got_cms(Act *a) {
  if (strcmp(a->a, cms.post)) return;
  cms.in = true; cms.bad = a->st != 200;
  size_t i; json_t *j;
  json_array_foreach(json_object_get(a->r, "list"), i, j) add_cm(j);
}
static void load_cms(const char *id) {
  char p[80];
  for (int i = 0; i < cms.n; i++) free(cms.c[i].t);
  memset(&cms, 0, sizeof cms);
  strcpy(cms.post, id);
  snprintf(p, sizeof p, "/clips/comments?id=%s&me=%s", id, signed_in() ? save.name : "");
  ask(p, NULL, got_cms, id, NULL);
}
static void did_comment(Act *a) {
  if (went_wrong(a)) return;
  each_post(a->a, -1, num(a->r, "cm"));
  if (!strcmp(a->a, cms.post)) { add_cm(json_object_get(a->r, "c")); cm_end = 1; }
}
static void did_cdel(Act *a) {
  if (went_wrong(a)) return;
  each_post(a->a, -1, num(a->r, "cm"));
  for (int i = 0; i < cms.n && !strcmp(a->a, cms.post); i++) if (!strcmp(cms.c[i].i, a->b)) { free(cms.c[i].t); memmove(&cms.c[i], &cms.c[i + 1], sizeof(Cm) * (--cms.n - i)); break; }
}
static void did_clike(Act *a) {
  if (went_wrong(a)) return;
  for (int i = 0; i < cms.n && !strcmp(a->a, cms.post); i++) if (!strcmp(cms.c[i].i, a->b)) { cms.c[i].me = !cms.c[i].me; cms.c[i].lk = num(a->r, "lk"); }
}
static void did_report(Act *a) { if (!went_wrong(a)) say("Thank you. The post has been reported."); }
static void did_delete(Act *a) {
  if (went_wrong(a)) return;
  if (vn && TOP->type == V_POST) pop();
  for (int i = 0; i < vn; i++) { if (vs[i].type == V_HOME) home_load(&vs[i]); if (vs[i].type == V_USER) user_load(&vs[i]); }
}
static char views[200][12];
static int nviews, sent_views;
static void viewed(Post *p) {                   // only pictures and text: a video hasn't been watched here
  if (p->k != 'p' && p->k != 't') return;
  for (int i = 0; i < nviews; i++) if (!strcmp(views[i], p->id)) return;
  if (nviews < 200) strcpy(views[nviews++], p->id);
}
static void send_views(void) {
  if (sent_views == nviews) return;
  json_t *l = json_array();
  char v[40], k[24];
  lower(k, save.name, sizeof k);
  snprintf(v, sizeof v, signed_in() ? "a:%s" : "d:%s", signed_in() ? k : save.dev);
  for (int i = 0; sent_views < nviews && i < 50; i++) json_array_append_new(l, json_pack("[s,i]", views[sent_views++], 1));
  ask("/clips/seen", json_pack("{s:s,s:o}", "v", v, "l", l), NULL, NULL, NULL);
}

// ---------- a conversation ----------
typedef struct { char id[16], by[20], post[12], *t; bool mine; double ts; } Msg;
static struct { char k[24]; bool in; int bad, n; Msg m[120]; } chat;
static void add_msg(json_t *j) {
  for (int i = 0; i < chat.n; i++) if (!strcmp(chat.m[i].id, str(j, "id"))) return;
  if (chat.n == 120) { free(chat.m[0].t); memmove(chat.m, chat.m + 1, sizeof(Msg) * --chat.n); }
  Msg *m = &chat.m[chat.n++];
  memset(m, 0, sizeof *m);
  const char *t = str(j, "t"), *c = strstr(t, "social.html") ? strstr(t, "#c=") : NULL;
  snprintf(m->id, sizeof m->id, "%s", str(j, "id")); snprintf(m->by, sizeof m->by, "%s", str(j, "by"));
  if (c) { snprintf(m->post, 11, "%s", c + 3); if (!plain_id(m->post)) m->post[0] = 0; }
  m->t = m->post[0] ? strdup("Sent a post") : ui_readable(t);
  m->mine = num(j, "f") != 0; m->ts = num(j, "ts");
}
static void got_chat(Act *a) {
  if (strcmp(a->a, chat.k)) return;
  chat.in = true; chat.bad = a->st == 200 ? 0 : a->st ? a->st : -1;
  size_t i; json_t *j;
  json_array_foreach(json_object_get(a->r, "msgs"), i, j) add_msg(j);
  json_t *c = json_object_get(part("c"), chat.k);
  if (c && !chat.bad) json_object_set_new(c, "un", json_integer(0));
  for (int v = 0; v < vn; v++) if (vs[v].type == V_CHAT && !strcmp(vs[v].key, chat.k) && *str(a->r, "n")) snprintf(vs[v].name, sizeof vs[v].name, "%s", str(a->r, "n"));
}
static void chat_path(char *p, int n, const char *k, bool mark) {
  if (!strncmp(k, "g~", 2)) snprintf(p, n, "/acct/group?id=%s%s", k + 2, mark ? "&before=1" : ""); else snprintf(p, n, "/acct/dm?with=%s%s", k, mark ? "&before=1" : "");
}
static void load_chat(const char *k) {
  char p[80];
  for (int i = 0; i < chat.n; i++) free(chat.m[i].t);
  memset(&chat, 0, sizeof chat);
  snprintf(chat.k, sizeof chat.k, "%s", k);
  chat_path(p, sizeof p, k, false);
  ask(p, NULL, got_chat, k, NULL);
}
static void open_chat(const char *k, const char *name) {
  if (needs_account() || me(name) || !plain_id(!strncmp(k, "g~", 2) ? k + 2 : k)) return;
  View *v = push(V_CHAT);
  lower(v->key, k, sizeof v->key);
  snprintf(v->name, sizeof v->name, "%s", name);
  load_chat(v->key);
}
static void got_dm(const char *k, const char *n, json_t *m) {      // one new message, mine or theirs
  bool mine = num(m, "f") != 0, open = vn && TOP->type == V_CHAT && !strcmp(TOP->key, k);
  json_t *c = json_object_get(part("c"), k);
  if (soc && !c) { c = json_object(); json_object_set_new(part("c"), k, c); }
  if (c) {
    json_object_set_new(c, "n", json_string(n)); json_object_set_new(c, "t", json_string(str(m, "t"))); json_object_set_new(c, "ts", json_real(num(m, "ts")));
    json_object_set_new(c, "me", json_integer(mine)); json_object_set_new(c, "by", json_string(str(m, "by")));
    if (!mine && !open) json_object_set_new(c, "un", json_integer((int)num(c, "un") + 1));
  }
  if (!mine) sfx(S_FOUND);
  if (!strcmp(chat.k, k) && chat.in) {
    add_msg(m);
    if (open) TOP->to = 1e6f;
    if (!mine && open) { char p[80]; chat_path(p, sizeof p, k, true); ask(p, NULL, NULL, NULL, NULL); }      // that marks it read
  }
}
static void did_send(Act *a) { if (!went_wrong(a)) got_dm(a->a, str(a->r, "n"), json_object_get(a->r, "m")); }

// ---------- finding players ----------
static char (*names)[20], query[20];
static int nnames;
static bool names_asked;
static void got_names(Act *a) {
  names_asked = false;
  if (went_wrong(a)) return;
  json_t *l = json_object_get(a->r, "players"), *j;
  size_t i;
  free(names);
  names = malloc((json_array_size(l) + 1) * 20); nnames = 0;
  if (names) json_array_foreach(l, i, j) { const char *n = json_string_value(json_array_get(j, 0)); if (n && plain_id(n)) snprintf(names[nnames++], 20, "%s", n); }
}

// ---------- running in the background of every menu ----------
static void social_tick(void) {
  static u32 last;
  if (last == gFrame) return;
  last = gFrame;
  if (strcmp(soc_for, save.name)) {             // signed in, out, or as somebody else
    strcpy(soc_for, save.name);
    json_decref(soc); soc = NULL; json_decref(fol); fol = NULL;
    soc_in = false; soc_bad = 0; nblocked = 0;
    chan_close(live); live = NULL; live_again = 0;
    while (vn) pop();
    if (signed_in()) load_soc();
  }
  if (signed_in() && !live && gFrame >= live_again && !soc_bad) live = chan_open_live(save.token);
  json_t *m;
  while (live && (m = chan_recv(live))) {
    const char *t = str(m, "t");
    if (!strcmp(t, "dm") || !strcmp(t, "gm")) { if (!num(json_object_get(m, "m"), "f") || strcmp(chat.k, str(m, "k"))) got_dm(str(m, "k"), str(m, "n"), json_object_get(m, "m")); else add_msg(json_object_get(m, "m")); }
    else if (!strcmp(t, "read")) { json_t *c = json_object_get(part("c"), str(m, "k")); if (c) json_object_set_new(c, "un", json_integer(0)); }
    else if (!strcmp(t, "social") || !strcmp(t, "friend") || !strcmp(t, "grp")) load_soc();
    json_decref(m);
  }
  if (live && chan_state(live) == CH_LOST) {     // try again in a while, and catch up on what was missed
    bool refused = chan_http(live) != 0;
    chan_close(live); live = NULL;
    live_again = gFrame + (refused ? 60 * 300 : 60 * 20);
    if (soc) load_soc();
  }
  acts_tick(); faces_tick(); feeds_tick();
  if (gFrame % 900 == 0) send_views();
}
void social_badge(float x, float y) {
  social_tick();
  int n = unread();
  if (!n) return;
  circle(x, y, 13, WHITE); circle(x, y, 11, BLUE);
  textf(FM, 14, x, y - .5f, AC, WHITE, n > 99 ? "99" : "%d", n);
}

// ---------- drawing ----------
static void scroll(View *v, float max, float y0, float y1, float ax) {
  if (max < 0) max = 0;
  float mid = (y0 + y1) / 2;
  for (int i = 0; i < 4; i++) {
    Pad *p = &pads[i];
    if (p->ir) { if (p->held & B_DOWN) v->to += 9; if (p->held & B_UP) v->to -= 9; }
    else if (p->ptr && p->y > y0 && p->y < y1) {     // the +Control Pad scrolls once the hand is at the edge
      if (p->repeat & B_DOWN && p->y > mid && v->to < max - 1) { v->to += 110; p->repeat &= ~B_DOWN; }
      if (p->repeat & B_UP && p->y < mid && v->to > 1) { v->to -= 110; p->repeat &= ~B_UP; }
    }
  }
  if (any.repeat & B_PLUS) v->to += y1 - y0 - 60;
  if (any.repeat & B_MINUS) v->to -= y1 - y0 - 60;
  if (max > 1) { ui_up_down(ax, y0 + 24, true, v->pos > 1, &v->to, 9); ui_up_down(ax, y1 - 24, false, v->pos < max - 1, &v->to, 9); }
  if (v->to > max) v->to = max;
  if (v->to < 0) v->to = 0;
  v->pos += (v->to - v->pos) * (save.still ? 1 : .25f);
}
static void nothing(const char *big, const char *small, float y) {
  text(FM, 21, gW / 2, y, AC, INK, big);
  text_wrap_mid(FS, 17, gW / 2, y + 32, gW - 220, 23, 3, INK2, small);
}
static const char *trouble(int st) {
  return st == 403 ? "The Arcade's server isn't letting Wiis in yet. It needs its small Wii update first."
       : net_state() == NET_FAILED ? "This Wii isn't connected to the Internet. Check Wii Settings > Internet." : "Check your Internet and try again.";
}
static void badge(float x, float y, const Post *p) {       // on a video's picture: its length
  char b[24];
  snprintf(b, sizeof b, p->k == 'o' ? "Voice %d:%02d" : "%d:%02d", (int)p->dur / 60, (int)p->dur % 60);
  float w = text_w(FM, 13, b) + 30;
  rrect(x, y, w, 22, 11, 0x20282ec0, 0x20282ec0);
  tri(x + 9, y + 6, x + 18, y + 11, x + 9, y + 16, WHITE);
  text(FM, 13, x + 22, y + 11, AL, WHITE, b);
}
// posts as cards, four across (three on a 4:3 TV). Returns how tall it all is.
static float wall(View *v, float y0, float y1, float skip) {
  Feed *f = v->f;
  int per = gW > 700 ? 4 : 3, n = f->n, hit = -1;
  float cell = (gW - 92) / per, w = cell - 12, ph = w * .6f, h = ph + 38;
  ui_scrolled(v->pos);
  for (int i = 0; i < n; i++) {
    Post *p = &f->p[i];
    float x = 40 + i % per * cell, y = y0 + 10 + skip + i / per * (h + 14) - v->pos;
    if (y > y1 || y + h < y0) continue;
    bool whole = y + h / 2 > y0 && y + h / 2 < y1;
    if (!whole) ui_block(true);
    if (ui_card(x, y, w, h)) hit = i;
    if (!whole) ui_block(dlg != D_NONE);
    if (p->pic) tex_cover(&p->pic->t, x + 6, y + 6, w - 12, ph, WHITE);
    else { vgrad(x + 6, y + 6, w - 12, ph, look(0xdfe5e8ff, 0x1f1f25ff), look(0xcfd6daff, 0x18181dff)); text_wrap_mid(FS, 14, x + w / 2, y + 26, w - 30, 18, 4, INK, p->t); }
    if (p->k != 'p' && p->k != 't') badge(x + 10, y + ph - 22, p);
    char lk[12];
    snprintf(lk, sizeof lk, "%d", p->lk);
    float lw = text_w(FM, 14, lk);
    text(FM, 14, x + w - 10, y + ph + 21, AR, INK2, lk);
    ui_heart(x + w - 20 - lw, y + ph + 21.5f, 15, p->me ? HEART : EMPTY);
    float room = w - 44 - lw - 10, tw = text_w(FM, 15, p->by);
    text(FM, tw > room ? 15 * room / tw : 15, x + 10, y + ph + 21, AL, INK, p->by);
  }
  ui_scrolled(0);
  if (hit >= 0) { View *o = push(V_POST); o->f = f; o->i = hit; load_cms(f->p[hit].id); }
  return 10 + skip + (n + per - 1) / per * (h + 14);
}
static void loading(Feed *f, float y0, float y1, const char *big, const char *small, void (*again)(View *), View *v) {
  float y = (y0 + y1) / 2;
  if (f->n) { if (!f->done) ui_spinner(gW - 24, y0 - 24, 9, SKY); return; }
  if (!f->done) { ui_spinner(gW / 2, y - 12, 24, SKY); text(FM, 17, gW / 2, y + 36, AC, INK2, "Loading…"); return; }
  if (f->status == 200) nothing(big, small, y - 30);
  else { nothing("Couldn't reach Social", trouble(f->status), y - 60); if (ui_button(gW / 2 - 80, y + 40, 160, 42, "Try again", BT_WHITE)) again(v); }
}
// the buttons along the bottom; the first is Back, and B does the same
static int foot(int n, const char *const *s, const BtnStyle *st) {
  float w = (gW - 80 - 12 * (n - 1)) / n, most = 236, x;
  int hit = -1;
  if (w > most) w = most;
  x = gW / 2 - (w * n + 12 * (n - 1)) / 2;
  ui_footer();
  for (int i = 0; i < n; i++) if (ui_button(x + i * (w + 12), 415, w, 46, s[i], st ? st[i] : BT_WHITE)) hit = i;
  if (hit < 0 && !dlg && any.down & B_B) { sfx(S_BACK); hit = 0; }
  return hit;
}
static void row_box(float x, float y, float w, float h) { rrect(x, y, w, h, 10, look(0xf4f6f7ff, 0x0e0e11ff), look(0xeceff1ff, 0x0e0e11ff)); }

static void home_view(View *v) {
  static const char *const names[4] = {"For you", "Following", "New", "Top"};
  text(FM, 27, 40, 42, AL, INK, "Social");
  float x = 148, w = (gW - 46 - x) / 4 - 8;
  for (int i = 0; i < 4; i++) if (ui_button(x + i * (w + 8), 24, w, 36, names[i], v->tab == i ? BT_BLUE : BT_WHITE) && v->tab != i) { v->tab = i; home_load(v); }
  rect(40, 70, gW - 80, 2, RULE);
  float y0 = 72, y1 = 396;
  gfx_clip(y0, y1);
  float h = wall(v, y0, y1, 0);
  gfx_clip(0, GH);
  if (TOP != v) return;
  loading(v->f, y0, y1, v->tab == 1 ? "Nothing here yet" : "No posts yet", v->tab != 1 ? "Be the first: write a post." : signed_in() ? "Follow players to see their posts here." : "Sign in and follow players to see their posts here.", home_load, v);
  scroll(v, h - (y1 - y0), y0, y1, gW - 24);
  char msgs[24] = "Messages";
  const char *const b[5] = {"Back", msgs, "Write", signed_in() ? "My page" : "Sign in", "Find"};
  int n = unread();
  if (n) snprintf(msgs, sizeof msgs, "Messages (%d)", n);
  switch (foot(5, b, NULL)) {
    case 0: send_views(); scene_go(shop_home); break;
    case 1: if (!needs_account()) push(V_MSGS); break;
    case 2: if (!needs_account()) { typing = K_POST; kb_open("Write a post", draft, 200, KB_TEXT); } break;
    case 3: if (!signed_in()) account_scene_from(social_scene); else open_user(save.name); break;
    case 4: typing = K_FIND; kb_open("Find a player", "", 16, KB_NAME); break;
  }
}

static void user_view(View *v) {
  Feed *f = v->f;
  bool mine = me(v->name), known = f->done && f->info;
  if (known && !strcasecmp(str(f->info, "n"), v->name)) snprintf(v->name, sizeof v->name, "%s", str(f->info, "n"));      // with its capitals
  face(78, 62, 36, v->name, false);
  text(FM, 26, 130, 38, AL, INK, v->name);
  char now_[48];
  if (!mine && online_name(v->name, now_, sizeof now_)) { float nw = text_w(FM, 26, v->name) + 148; circle(nw, 39, 5, 0x35c46aff); text_fit(FM, 16, nw + 12, 39, gW - 50 - nw, AL, INK2, now_); }
  if (known) textf(FS, 16, 130, 64, AL, INK2, gW > 700 ? "%s    %s    %d following    %s%s" : "%s  %s  %d following", many(f->n, "post"), many(num(f->info, "followers"), "follower"), (int)num(f->info, "following"), many(num(f->info, "views"), "view"),
                   num(f->info, "followsMe") ? "    Follows you" : "");
  float bx = 130, w = (gW - 40 - bx - 20) / 3;
  if (w > 150) w = 150;
  if (mine) {
    if (ui_button(bx, 80, w, 34, "Write a post", BT_WHITE)) { typing = K_POST; kb_open("Write a post", draft, 200, KB_TEXT); }
    if (ui_button(bx + w + 10, 80, w, 34, "Messages", BT_WHITE)) { push(V_MSGS); return; }
  } else {
    json_t *fr = friend_of(v->name);
    const char *st = str(fr, "st");
    bool on = follows(v->name);
    if (ui_button(bx, 80, w, 34, on ? "Following" : "Follow", on ? BT_BLUE : BT_WHITE)) follow(v->name, !on);
    if (ui_button(bx + w + 10, 80, w, 34, *st == 'f' ? "Friends" : *st == 'i' ? "Accept friend" : *st == 'o' ? "Request sent" : "Add friend", *st == 'f' ? BT_BLUE : BT_WHITE)) {
      if (*st == 'f' || *st == 'o') dlg = D_UNFRIEND; else befriend(v->name, true);
    }
    if (ui_button(bx + 2 * (w + 10), 80, w, 34, "Message", BT_WHITE)) { open_chat(v->name, v->name); if (TOP != v) return; }
  }
  rect(40, 124, gW - 80, 2, RULE);
  float y0 = 126, y1 = 396, skip = 0;
  gfx_clip(y0, y1);
  static char *bio; static Feed *bio_of;
  if (known && bio_of != f) { free(bio); bio = *str(f->info, "bio") ? ui_readable(str(f->info, "bio")) : NULL; bio_of = f; }
  if (known && bio) skip = 8 + 21 * text_wrap(FS, 16, 44, y0 + 22 - v->pos, gW - 110, 21, 6, INK, bio);
  float h = wall(v, y0, y1, skip);
  gfx_clip(0, GH);
  if (TOP != v) return;
  if (f->done && f->status == 400) nothing("No such player", "Check the name and try again.", 230);
  else loading(f, y0, y1, "No posts yet", mine ? "Share your first post with Write a post." : "This player hasn't posted anything.", user_load, v);
  scroll(v, h - (y1 - y0), y0, y1, gW - 24);
  static const char *const b[1] = {"Back"};
  if (foot(1, b, NULL) == 0) pop();
}

static const char *game_title(const char *id) { for (int i = 0; i < ngames; i++) if (!strcmp(games[i].id, id)) return games[i].title; return NULL; }
static void post_view(View *v) {
  static u32 since; static char cur[12];
  Feed *f = v->f;
  if (v->i >= f->n) {                           // a post from a message, still on its way
    if (!f->done) ui_spinner(gW / 2, 210, 24, SKY); else nothing("This post isn't available any more", "It may have been deleted.", 190);
    static const char *const b[1] = {"Back"};
    if (foot(1, b, NULL) == 0) pop();
    return;
  }
  Post *p = &f->p[v->i];
  if (strcmp(cms.post, p->id)) load_cms(p->id);
  if (strcmp(cur, p->id)) { strcpy(cur, p->id); since = gFrame; }
  if (gFrame == since + 60) viewed(p);
  float bw = gW > 700 ? 352 : 240, bh = 348, bx = 40, by = 26;
  // its picture, as big as fits
  float pw = bw, ph = bw;
  if (p->pic) { pw = p->pic->t.w; ph = p->pic->t.h; float k = bw / pw < bh / ph ? bw / pw : bh / ph; pw *= k; ph *= k; }
  float px = bx + (bw - pw) / 2, py = by + (bh - ph) / 2;
  ui_shadow(px - 5, py - 5, pw + 10, ph + 10, 6);
  rect(px - 5, py - 5, pw + 10, ph + 10, look(WHITE, 0x1a1a1fff));
  if (p->pic) tex_draw(&p->pic->t, px, py, pw, ph, WHITE); else vgrad(px, py, pw, ph, look(0xdfe5e8ff, 0x1f1f25ff), look(0xcfd6daff, 0x18181dff));
  if (p->k != 'p' && p->k != 't') {
    badge(px + 8, py + 8, p);
    const char *s = p->k == 'o' ? "Voice notes play on the website" : "Videos play on the website";
    float w = text_w(FS, 14, s) + 24;
    rrect(px + pw / 2 - w / 2, py + ph - 32, w, 24, 12, 0x20282ec0, 0x20282ec0);
    text(FS, 14, px + pw / 2, py + ph - 20, AC, WHITE, s);
  }
  // who posted it
  float x = bx + bw + 24, w = gW - 40 - x, g;
  bool mine = me(p->by);
  float fw = mine ? 0 : 108;
  if (ui_hot(x, 22, w - fw - 8, 44, &g, NULL)) { sfx(S_CLICK); open_user(p->by); return; }
  face(x + 22, 44, 19, p->by, false);
  text_fit(FM, 19, x + 50, 35, w - fw - 58, AL, lerpc(INK, BLUE, g), p->by);
  const char *gt = p->g[0] ? game_title(p->g) : NULL;
  char sub[80];
  snprintf(sub, sizeof sub, "%s · %s", gt ? gt : p->k == 'p' ? "Photo" : p->k == 'v' ? "Video" : p->k == 'o' ? "Voice note" : p->k == 'c' ? "Clip" : "Post", ago(p->at));
  text_fit(FS, 14, x + 50, 56, w - fw - 58, AL, INK2, sub);
  if (!mine) { bool on = follows(p->by); if (ui_button(x + w - 104, 27, 104, 34, on ? "Following" : "Follow", on ? BT_BLUE : BT_WHITE)) follow(p->by, !on); }
  float b2 = (w - 10) / 2;
  if (ui_button(x, 74, b2, 36, p->me ? "Liked" : "Like", p->me ? BT_BLUE : BT_WHITE)) like(p);
  ui_heart(x + b2 / 2 - text_w(FM, 17, p->me ? "Liked" : "Like") / 2 - 16, 92.5f, 17, p->me ? HEART : EMPTY);
  if (ui_button(x + b2 + 10, 74, b2, 36, "Comment", BT_WHITE) && !needs_account()) { reply[0] = 0; typing = K_COMMENT; kb_open("Write a comment", "", 200, KB_TEXT); }
  // what it says, and what everyone said about it
  float y0 = 122, y1 = 384, tw = w - 32 - 30, y = y0 + 20 - v->pos;
  ui_panel(x, y0, w, y1 - y0, 14);
  gfx_clip(y0 + 3, y1 - 3);
  ui_scrolled(v->pos);
  if (p->t[0] && (p->k != 't' || strlen(p->t) > 120)) y += ui_big(21) * text_wrap(FS, ui_big(16), x + 16, y, tw, ui_big(21), 40, INK, p->t) + 4;
  if (p->lk > 1 && p->ll[0] && !me(p->ll)) { char k[64]; snprintf(k, sizeof k, "Liked by %s and %s", p->ll, many(p->lk - 1, "other")); text_fit(FM, 14, x + 16, y, w - 32, AL, INK2, k); }
  else textf(FM, 14, x + 16, y, AL, INK2, p->lk ? "%s%s%s" : "Be the first to like this%.0s%.0s%.0s", many(p->lk, "like"), p->vw ? "  ·  " : "", p->vw ? many(p->vw, "view") : "");
  y += 20;
  rect(x + 16, y, w - 32, 1, RULE); y += 18;
  if (!cms.in) { ui_spinner(x + w / 2, y + 20, 14, SKY); y += 50; }
  else if (!cms.n) { text(FS, 15, x + 16, y, AL, INK2, cms.bad ? "Couldn't load the comments." : "No comments yet."); y += 24; }
  for (int i = 0; i < cms.n; i++) {
    Cm *c = &cms.c[i];
    int ln = text_lines(FS, ui_big(15.5f), tw - 34, c->t);
    float h = ui_big(20) * ln + 34, gl = 0;
    if (y > y0 - 10 && y + h < y1 + 30) {
      if (ui_hot(x + 8, y - 9, tw + 16, h - 2, &gl, NULL)) { picked_cm = i; dlg = D_COMMENT; sfx(S_CLICK); }
      if (gl > .02f) rrect(x + 8, y - 11, tw + 16, h, 10, alpha(SKY_L, gl * .7f), alpha(SKY_L, gl * .7f));
    }
    if (y < y1 && y + h > y0) {
      face(x + 30, y + 10, 13, c->n, false);
      char hd[64];
      snprintf(hd, sizeof hd, "%s%s%s", c->n, c->re[0] ? " to " : "", c->re);
      text_fit(FM, 14, x + 50, y + 1, tw - 90, AL, BLUE, hd);
      text(FS, 13, x + 16 + tw, y + 1, AR, INK2, ago(c->at));
      text_wrap(FS, ui_big(15.5f), x + 50, y + 20, tw - 34, ui_big(20), 30, INK, c->t);
      if (c->lk) { char n[8]; snprintf(n, sizeof n, "%d", c->lk); float nw = text_w(FS, 13, ago(c->at)) + 10; text(FS, 13, x + 16 + tw - nw, y + 1, AR, INK2, n); ui_heart(x + 16 + tw - nw - text_w(FS, 13, n) - 9, y + 1.5f, 11, c->me ? HEART : EMPTY); }
    }
    y += h;
  }
  ui_scrolled(0);
  gfx_clip(0, GH);
  float max = y + v->pos - y1;
  if (cm_end) { v->to = max; cm_end = 0; }
  // + and - go to the next post and the one before, so they don't scroll here
  u32 keep_r = any.repeat;
  any.repeat &= ~(B_PLUS | B_MINUS);
  scroll(v, max, y0, y1, x + w - 20);
  any.repeat = keep_r;
  const char *const b[4] = {"Back", "Previous", "Next", mine ? "Delete" : "Report"};
  BtnStyle st[4] = {BT_WHITE, v->i > 0 ? BT_WHITE : BT_OFF, v->i < f->n - 1 ? BT_WHITE : BT_OFF, BT_WHITE};
  int hit = foot(4, b, st), to = v->i;
  if (hit == 0) { pop(); return; }
  if (hit == 3 && !needs_account()) dlg = mine ? D_DELETE : D_REPORT;
  if (!dlg && (hit == 1 || any.down & B_MINUS) && v->i > 0) to--;
  if (!dlg && (hit == 2 || any.down & B_PLUS) && v->i < f->n - 1) to++;
  if (to != v->i) { v->i = to; v->pos = v->to = 0; if (hit < 0) sfx(S_TURN); load_cms(f->p[to].id); }
}

static void people_view(View *v) {
  ui_header("Players");
  float y0 = 70, y1 = 396;
  if (names_asked) { ui_spinner(gW / 2, 220, 24, SKY); }
  else {
    // names that start with it first
    int n = 0, per = 2;
    float cell = (gW - 92) / per, h = 54;
    char q[20], k[20];
    lower(q, query, sizeof q);
    gfx_clip(y0, y1);
    ui_scrolled(v->pos);
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < nnames && n < 40; i++) {
      lower(k, names[i], sizeof k);
      char *at = strstr(k, q);
      if (!at || (at == k) != (pass == 0) || me(names[i])) continue;
      float x = 40 + n % per * cell, y = y0 + 14 + n / per * (h + 12) - v->pos;
      n++;
      if (y > y1 || y + h < y0) continue;
      if (ui_card(x, y, cell - 12, h) && y + h / 2 > y0 && y + h / 2 < y1) { gfx_clip(0, GH); ui_scrolled(0); open_user(names[i]); return; }
      face(x + 32, y + h / 2, 18, names[i], false);
      text_fit(FM, 18, x + 62, y + h / 2, cell - 90, AL, INK, names[i]);
    }
    ui_scrolled(0);
    gfx_clip(0, GH);
    if (!n) nothing("No players found", "Check how the name is spelled.", 200);
    scroll(v, 14 + (n + 1) / per * (h + 12) - (y1 - y0), y0, y1, gW - 24);
  }
  static const char *const b[2] = {"Back", "Search again"};
  int hit = foot(2, b, NULL);
  if (hit == 0) pop();
  if (hit == 1) { typing = K_FIND; kb_open("Find a player", "", 16, KB_NAME); }
}

typedef struct { const char *k; json_t *v; double at; } Row;
static int newest(const void *a, const void *b) { double d = ((Row *)b)->at - ((Row *)a)->at; return d > 0 ? 1 : d < 0 ? -1 : 0; }
static void msgs_view(View *v) {
  static const char *const names_[2] = {"Messages", "Friends"};
  Row r[160];
  int n = 0, asks = 0;
  const char *k; json_t *j;
  json_object_foreach(part("f"), k, j) asks += !strcmp(str(j, "st"), "in");
  char fr[24] = "Friends";
  if (asks) snprintf(fr, sizeof fr, "Friends (%d)", asks);
  for (int i = 0; i < 2; i++) if (ui_button(40 + i * 170, 24, 160, 36, i ? fr : names_[0], v->tab == i ? BT_BLUE : BT_WHITE) && v->tab != i) { v->tab = i; v->pos = v->to = 0; }
  text_fit(FM, 17, gW - 42, 42, gW - 440, AR, INK2, save.name);
  rect(40, 70, gW - 80, 2, RULE);
  float y0 = 72, y1 = 396, h = 58, w = gW - 96;
  json_object_foreach(part(v->tab ? "f" : "c"), k, j) if (n < 160) {
    const char *st = str(j, "st");
    r[n++] = (Row){k, j, v->tab ? (*st == 'i' ? 3e15 : *st == 'f' ? 2e15 : 1e15) + num(j, "at") : num(j, "ts")};
  }
  qsort(r, n, sizeof *r, newest);
  gfx_clip(y0, y1);
  ui_scrolled(v->pos);
  for (int i = 0; i < n; i++) {
    float y = y0 + 12 + i * (h + 8) - v->pos;
    if (y > y1 || y + h < y0) continue;
    const char *name = str(r[i].v, "n"), *st = str(r[i].v, "st");
    bool grp = !strncmp(r[i].k, "g~", 2), whole = y + h / 2 > y0 && y + h / 2 < y1, in = v->tab && *st == 'i';
    char *nm = ui_readable(name);
    if (in) {                                   // somebody is asking to be friends
      row_box(40, y, w, h);
      if (!whole) ui_block(true);
      bool yes = ui_button(40 + w - 222, y + 11, 104, 36, "Accept", BT_BLUE), no = ui_button(40 + w - 112, y + 11, 104, 36, "No thanks", BT_WHITE);
      if (!whole) ui_block(dlg != D_NONE);
      if (yes || no) befriend(r[i].k, yes);
    } else {
      if (!whole) ui_block(true);
      bool hit = ui_card(40, y, w, h);
      if (!whole) ui_block(dlg != D_NONE);
      if (hit) { char a[24], b[44]; snprintf(a, sizeof a, "%s", r[i].k); snprintf(b, sizeof b, "%s", name); free(nm); ui_scrolled(0); gfx_clip(0, GH); if (v->tab && *st == 'o') open_user(a); else open_chat(a, b); return; }
    }
    face(74, y + h / 2, 20, name, grp);
    char on_[48] = "";
    if (!grp && online_name(name, on_, sizeof on_)) { circle(89, y + h / 2 + 14, 7.5f, PAPER); circle(89, y + h / 2 + 14, 5.5f, 0x35c46aff); }
    text_fit(FM, 18, 106, y + 20, w - (in ? 320 : 180), AL, INK, nm);
    free(nm);
    if (v->tab) text(FS, 14.5f, 106, y + 41, AL, INK2, in ? "Wants to be friends" : *st == 'o' ? "Request sent" : *on_ ? on_ : "Send a message");
    else {
      int un = num(r[i].v, "un");
      const char *t = str(r[i].v, "t"), *by = str(r[i].v, "by");
      char *tx = ui_readable(strstr(t, "social.html") ? "Sent a post" : t), line[128];
      snprintf(line, sizeof line, "%s%s%s", num(r[i].v, "me") ? "You: " : grp ? by : "", grp && *by && !num(r[i].v, "me") ? ": " : "", tx);
      free(tx);
      text_wrap(FS, 15, 106, y + 41, w - 180, 20, 1, un ? INK : INK2, line);
      text(FS, 14, 40 + w - 16, y + 20, AR, INK2, ago(num(r[i].v, "ts")));
      if (un) { circle(40 + w - 26, y + 41, 10, BLUE); textf(FM, 12.5f, 40 + w - 26, y + 40.5f, AC, WHITE, un > 99 ? "99" : "%d", un); }
    }
  }
  ui_scrolled(0);
  gfx_clip(0, GH);
  if (!soc_in) ui_spinner(gW / 2, 220, 24, SKY);
  else if (soc_bad) { nothing("Couldn't load your messages", trouble(soc_bad), 170); if (ui_button(gW / 2 - 80, 280, 160, 42, "Try again", BT_WHITE)) { soc_bad = 0; soc_in = false; load_soc(); } }
  else if (!n) nothing(v->tab ? "No friends yet" : "No messages yet", v->tab ? "Find a player and choose Add friend." : "Find a player and choose Message.", 190);
  scroll(v, 12 + n * (h + 8) - (y1 - y0), y0, y1, gW - 24);
  static const char *const b[2] = {"Back", "Find a player"};
  int hit = foot(2, b, NULL);
  if (hit == 0) pop();
  if (hit == 1) { typing = K_FIND; kb_open("Find a player", "", 16, KB_NAME); }
}

static void chat_view(View *v) {
  bool grp = !strncmp(v->key, "g~", 2);
  if (strcmp(chat.k, v->key)) load_chat(v->key);
  char *nm = ui_readable(v->name);
  char on_[48];
  bool here = !grp && online_name(v->name, on_, sizeof on_);
  face(66, 40, 20, v->name, grp);
  text_fit(FM, 24, 98, here ? 32 : 40, gW - 150, AL, INK, nm);
  if (here) { circle(103, 57, 4.5f, 0x35c46aff); text(FS, 15, 114, 57, AL, INK2, on_); }
  float x = 40, w = gW - 80, y0 = 76, y1 = 384, y = y0 + 16 - v->pos, most = (w - 60) * .68f;
  ui_panel(x, y0, w, y1 - y0, 14);
  gfx_clip(y0 + 3, y1 - 3);
  ui_scrolled(v->pos);
  for (int i = 0; i < chat.n; i++) {
    Msg *m = &chat.m[i];
    bool who = grp && !m->mine && (!i || strcmp(chat.m[i - 1].by, m->by) || chat.m[i - 1].mine);
    if (!i || m->ts - chat.m[i - 1].ts > 3600e3) { if (y > y0 - 20 && y < y1) { double old_ = net_now() - m->ts; textf(FS, 13, x + w / 2, y + 4, AC, INK2, old_ < 60000 ? "Just now" : "%s ago", ago(m->ts)); } y += 24; }
    if (who) { if (y > y0 - 20 && y < y1) text(FM, 13.5f, x + 24, y + 4, AL, BLUE, m->by); y += 18; }
    int ln = text_lines(FS, ui_big(17), most - 28, m->t);
    float h = ln * ui_big(22) + 14, tw = ln > 1 ? most : text_w(FS, ui_big(17), m->t) + 28, bx = m->mine ? x + w - 56 - tw : x + 16;
    if (y + h > y0 && y < y1) {
      if (m->post[0]) {
        if (ui_button(bx, y, tw + 20, h, "See the post", BT_WHITE) && y + h / 2 > y0 && y + h / 2 < y1) {
          char p[64];
          View *o = push(V_POST);
          snprintf(p, sizeof p, "/clips/one?id=%s", m->post);
          o->f = feed_open(p); o->own = true;
          break;
        }
      } else {
        rrect(bx, y, tw, h, 15, m->mine ? look(0xcdeffbff, 0x1f6fd0ff) : look(0xeceff1ff, 0x25252cff), m->mine ? look(0xb5e6f8ff, 0x1f6fd0ff) : look(0xe2e6e9ff, 0x25252cff));
        text_wrap(FS, ui_big(17), bx + 14, y + ui_big(18), most - 28, ui_big(22), 40, INK, m->t);
      }
    }
    y += h + 7;
  }
  ui_scrolled(0);
  gfx_clip(0, GH);
  if (TOP != v) { free(nm); return; }
  if (!chat.in) ui_spinner(gW / 2, 220, 24, SKY);
  else if (chat.bad) { nothing("Couldn't load the messages", chat.bad == 404 ? "That player isn't there any more." : trouble(chat.bad), 190); }
  else if (!chat.n) { char b[80]; snprintf(b, sizeof b, "Say hi to %s!", nm); nothing(b, grp ? "Only the people in this group can see it." : "Only the two of you can see this chat.", 200); }
  free(nm);
  static bool was;                              // start at the newest
  if (chat.in && !was) { v->to = 1e6f; }
  was = chat.in;
  float max = y + v->pos - y1 + 6;
  bool jump = v->to > 1e5f && v->pos == 0;
  scroll(v, max, y0, y1, x + w - 22);
  if (jump) v->pos = v->to;
  const char *const b[3] = {"Back", grp ? "Messages" : "Their page", "Write"};
  const BtnStyle st[3] = {BT_WHITE, BT_WHITE, chat.in && !chat.bad ? BT_BLUE : BT_OFF};
  int hit = foot(3, b, st);
  if (hit == 0 || (hit == 1 && grp)) pop();
  else if (hit == 1) open_user(v->name);
  else if (hit == 2) { typing = K_MSG; kb_open("Write a message", "", 200, KB_TEXT); }
}

// ---------- writing a post: words on a coloured card, drawn the way the website draws it ----------
static const Col card[8][2] = {{0x5b2bffff, 0xff3d8bff}, {0xff7a18ff, 0xff2e63ff}, {0x00b4dbff, 0x0052d4ff}, {0x11998eff, 0x38ef7dff}, {0x232526ff, 0x5a5f66ff}, {0x8e2de2ff, 0x4a00e0ff}, {0xf7971eff, 0xd4a017ff}, {0xe52d27ff, 0xb31217ff}};
static void draw_card(float x, float y, float s, int c) {
  Col mid = lerpc(card[c][0], card[c][1], .5f);
  grad4(x, y, s, s, card[c][0], mid, card[c][1], mid);
  float k = s / 360, px = strlen(draft) < 40 ? 36 : strlen(draft) < 100 ? 30 : 25;
  int n;
  while ((n = text_lines(FM, px, 312, draft)) * px * 1.25f > 312 && px > 13) px -= 2;
  text_wrap_mid(FM, px * k, x + s / 2, y + s / 2 - (n - 1) * px * 1.25f * k / 2, 312 * k, px * 1.25f * k, 20, WHITE, draft);
}
static void snap_card(void) { draw_card(0, 0, 360, colour); }
static void did_post(Act *a) {
  sending = false;
  if (went_wrong(a)) return;
  draft[0] = 0;
  if (vn && TOP->type == V_NEW) pop();
  for (int i = 0; i < vn; i++) { if (vs[i].type == V_HOME) { vs[i].tab = 2; home_load(&vs[i]); } if (vs[i].type == V_USER && me(vs[i].name)) user_load(&vs[i]); }
  sfx(S_WIN);
}
static void new_view(View *v) {
  static bool go;
  if (go) {
    go = false;
    u8 *rgb = malloc(360 * 360 * 3);
    if (rgb) {
      gfx_snap(360, snap_card, rgb);
      ask_with("/clips/new", json_pack("{s:s,s:s,s:i}", "kind", "text", "t", draft, "bg", colour), rgb, did_post, NULL, NULL);
      sending = true;
    }
    ui_background();
  }
  ui_header("New post");
  float s = 292, x = gW > 700 ? 110 : 44;
  ui_shadow(x - 5, 85, s + 10, s + 10, 6);
  rect(x - 5, 85, s + 10, s + 10, look(WHITE, 0x1a1a1fff));
  draw_card(x, 90, s, colour);
  float cx = x + s + 40;
  text(FM, 19, cx, 104, AL, INK, "Colour");
  for (int i = 0; i < 8; i++) {
    float g, a = cx + 26 + i % 4 * 58, b = 150 + i / 4 * 58;
    if (ui_round(a, b, 23, &g)) colour = i;
    circle(a, b, i == colour ? 18 : 15, lerpc(card[i][0], card[i][1], .5f));
    if (i == colour) circle(a, b, 5, WHITE);
  }
  text_wrap(FS, 15.5f, cx, 262, gW - 40 - cx, 21, 5, INK2, "Everyone can see it, here and on the website. Keep it friendly, with no personal details.");
  const char *const b[3] = {"Back", "Change the text", sending ? "Posting…" : "Post"};
  const BtnStyle st[3] = {sending ? BT_OFF : BT_WHITE, sending ? BT_OFF : BT_WHITE, sending ? BT_OFF : BT_BLUE};
  if (sending) ui_block(true);
  int hit = foot(3, b, st);
  if (sending) return;
  if (hit == 0) pop();
  if (hit == 1) { typing = K_POST; kb_open("Write a post", draft, 200, KB_TEXT); }
  if (hit == 2) go = true;
}

// ---------- all of it ----------
static void typed(const char *s) {
  while (*s == ' ') s++;
  int what = typing;
  typing = K_NONE;
  if (!*s) return;
  if (what == K_COMMENT && TOP->type == V_POST && TOP->i < TOP->f->n) {
    const char *id = TOP->f->p[TOP->i].id;
    ask("/clips/comment", json_pack("{s:s,s:s,s:s}", "id", id, "t", s, "re", reply), did_comment, id, NULL);
  } else if (what == K_FIND) {
    snprintf(query, sizeof query, "%s", s);
    if (TOP->type != V_PEOPLE) push(V_PEOPLE);
    TOP->pos = TOP->to = 0;
    if (!names_asked) { names_asked = true; ask("/acct/players", NULL, got_names, NULL, NULL); }
  } else if (what == K_MSG && TOP->type == V_CHAT) {
    bool grp = !strncmp(TOP->key, "g~", 2);
    if (grp) ask("/acct/group", json_pack("{s:s,s:s,s:s}", "op", "say", "id", TOP->key + 2, "text", s), did_send, TOP->key, NULL);
    else ask("/acct/dm", json_pack("{s:s,s:s}", "to", TOP->key, "text", s), did_send, TOP->key, NULL);
  } else if (what == K_POST) {
    snprintf(draft, sizeof draft, "%s", s);
    if (TOP->type != V_NEW) { push(V_NEW); rand_bytes(&colour, sizeof colour); colour &= 7; }
  }
}
static void dialogs(void) {
  int b = -1, d = dlg;
  View *v = TOP;
  Post *p = v->type == V_POST && v->i < v->f->n ? &v->f->p[v->i] : NULL;
  if (d == D_SAY) b = ui_dialog("Social", dlg_text, "OK", NULL, NULL);
  else if (d == D_SIGNIN) b = ui_dialog("Arcade account", "Sign in with your Arcade account to do that.", "Sign in", "Not now", NULL);
  else if (d == D_UNFRIEND) b = ui_dialog(v->name, *str(friend_of(v->name), "st") == 'o' ? "Take back your friend request?" : "Stop being friends?", "Yes", "No", NULL);
  else if (d == D_REPORT) b = ui_dialog("Report this post?", "Report posts that are mean, unsafe or not okay. Posts that several players report are hidden.", "Report", "Cancel", NULL);
  else if (d == D_DELETE) b = ui_dialog("Delete this post?", "It goes from the website too, and can't be brought back.", "Delete", "Cancel", NULL);
  else if (d == D_COMMENT && p && picked_cm < cms.n) {
    Cm *c = &cms.c[picked_cm];
    bool mine = me(c->n), del = mine || me(p->by);
    b = ui_dialog(c->n, c->t, del ? "Delete" : "Reply", c->me ? "Unlike" : "Like", "Close");
    if (b == 0 || b == 1) {
      dlg = D_NONE;
      if (needs_account()) return;
      if (b == 1) ask("/clips/clike", json_pack("{s:s,s:s,s:b}", "id", p->id, "i", c->i, "on", !c->me), did_clike, p->id, c->i);
      else if (del) ask("/clips/cdel", json_pack("{s:s,s:s}", "id", p->id, "i", c->i), did_cdel, p->id, c->i);
      else { char t[40]; snprintf(t, sizeof t, "Reply to %s", c->n); strcpy(reply, c->n); typing = K_COMMENT; kb_open(t, "", 200, KB_TEXT); }
      return;
    }
  } else b = 1;
  if (b < 0) return;
  dlg = D_NONE;
  if (b) return;
  if (d == D_SIGNIN) account_scene_from(social_scene);
  if (d == D_UNFRIEND) befriend(v->name, false);
  if (d == D_REPORT && p) ask("/clips/report", json_pack("{s:s}", "id", p->id), did_report, NULL, NULL);
  if (d == D_DELETE && p) ask("/clips/del", json_pack("{s:s}", "id", p->id), did_delete, NULL, NULL);
}
// for the desktop look's menu: 0 the posts, 1 friends and messages
void social_open(int what) {
  social_tick();
  typing = K_NONE;
  while (vn > 1) pop();
  if (!vn) { push(V_HOME); home_load(TOP); }
  if (what && !needs_account()) push(V_MSGS)->tab = unread() ? 0 : 1;
}
int social_where(void) { return vn && (TOP->type == V_MSGS || TOP->type == V_CHAT); }
void social_scene(void) {
  social_tick();
  music(save.music);
  if (!vn) { push(V_HOME); home_load(TOP); }
  // who you follow comes with every list of posts
  View *v = TOP;
  if (v->own && v->f->done && v->f->info) {
    json_t *l = json_object_get(v->f->info, "following");
    if (v->type == V_HOME && json_is_array(l)) {
      size_t i; json_t *j;
      json_decref(fol); fol = json_object();
      json_array_foreach(l, i, j) if (json_is_string(j)) json_object_set_new(fol, json_string_value(j), json_true());
      json_object_del(v->f->info, "following");
    } else if (v->type == V_USER && json_object_get(v->f->info, "iFollow")) {
      bool on = num(v->f->info, "iFollow") != 0;
      if (!fol) fol = json_object();
      set_follow(v->name, on);
      json_object_del(v->f->info, "iFollow");
    }
  }
  if (typing) {
    char s[204];
    int k = kb_frame(s);
    if (k > 0) typed(s); else if (k < 0) typing = K_NONE;
    return;
  }
  ui_background();
  ui_block(dlg != D_NONE);
  switch (v->type) {
    case V_HOME: home_view(v); break;
    case V_USER: user_view(v); break;
    case V_POST: post_view(v); break;
    case V_PEOPLE: people_view(v); break;
    case V_MSGS: msgs_view(v); break;
    case V_CHAT: chat_view(v); break;
    case V_NEW: new_view(v); break;
  }
  if (dlg && vn) dialogs();
}
