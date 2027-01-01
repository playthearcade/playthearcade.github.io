// Part of sprout.c: its menus, the course maker and the gallery. Here things are in the screen's units, not the game's pixels.
#pragma once

// ---------- pieces ----------
enum { GREEN_, BLUE_, RED_ };
static bool typing;
static int typing_for;
enum { TY_ROOM, TY_NAME, TY_NAMEUP, TY_SEARCH };
static void type_in(const char *t, const char *init, int max, KbMode m, int what) { typing = true; typing_for = what; kb_open(t, init, max, m); }
static void low(char *o, int n, const char *s) { int i = 0; for (; *s && i < n - 1; s++) o[i++] = *s >= 'a' && *s <= 'z' ? *s - 32 : *s; o[i] = 0; }
static void panel(float w, float h, float *x, float *y) {
  *x = floorf(gW / 2 - w / 2); *y = floorf(GH / 2 - h / 2);
  rect(0, 0, gW, GH, 0x0d0b1699);
  rect(*x - 3, *y + 5, w + 6, h + 6, NIGHT); rect(*x - 3, *y - 3, w + 6, h + 6, MINT); rect(*x, *y, w, h, NIGHT); rect(*x + 4, *y + 4, w - 8, h - 8, 0x231d3dff);
}
static void heading(float y, float w, const char *s) { float px = 18, t = text_w(FX, px, s); if (t > w) px *= w / t; text(FX, px, gW / 2 + 3, y + 3, AC, NIGHT, s); text(FX, px, gW / 2, y, AC, YEL, s); }
static void para(float y, float w, Col c, const char *s) { text_wrap_mid(FY, 11.5f, gW / 2, y, w, 18, 6, c, s); }
static bool btn(float x, float y, float w, float h, const char *t, int k) {
  static const u32 C[3][3] = {{0x3fbf6aff, 0x2a8a4aff, 0x8af0a8ff}, {0x5a6aa8ff, 0x3a4a80ff, 0x8a9ad8ff}, {0xc8445aff, 0x902a3aff, 0xf08a9aff}};
  float g = 0, px = h > 32 ? 14 : 11.5f; const Font f = h > 32 ? FX : FY;
  const bool hit = ui_hot(x, y, w, h, &g, NULL);
#define LIT(c) lerpc(c, 0xffffffff, g * .18f)
  rect(x, y, w, h, g > .5f ? YEL : NIGHT); rect(x + 3, y + 3, w - 6, h - 6, LIT(C[k][0]));
  rect(x + w - 6, y + 3, 3, h - 6, LIT(C[k][1])); rect(x + 3, y + h - 7, w - 6, 4, LIT(C[k][1])); rect(x + 3, y + 3, w - 6, 3, LIT(C[k][2])); rect(x + 3, y + 3, 3, h - 7, LIT(C[k][2]));
  const float tw = text_w(f, px, t); if (tw > w - 16) px *= (w - 16) / tw;
  text(f, px, x + w / 2 + 2, y + h / 2 + 2, AC, NIGHT, t); text(f, px, x + w / 2, y + h / 2, AC, FULL, t);
  if (hit) snd("pick");
  return hit;
}
static bool row(float x, float y, float w, float h, u32 chip, const char *a, const char *b, bool can) {      // a line in a list
  float g = 0; const bool hit = can && ui_hot(x, y, w, h, &g, NULL);
  rect(x, y, w, h, g > .5f ? YEL : NIGHT); rect(x + 2, y + 2, w - 4, h - 4, lerpc(0x2e2750ff, 0x3a3266ff, g));
  const float l = chip ? x + 34 : x + 10;
  if (chip) { rect(x + 10, y + h / 2 - 8, 16, 16, NIGHT); rect(x + 12, y + h / 2 - 6, 12, 12, chip); }
  text_fit(FY, 12, l, y + (b ? h / 2 - 8 : h / 2), x + w - l - 8, AL, FULL, a); if (b) text_fit(FY, 9.5f, l, y + h / 2 + 9, x + w - l - 8, AL, 0xa8a4c8ff, b);
  if (hit) snd("pick");
  return hit;
}
static bool backed(void) { if (!(any.down & (B_B | B_HOME))) return false; snd("pick"); return true; }
static u32 chip(int t) { return sr_world[t].sky[3]; }
static const char *const NEED = "You need an online Arcade account for this. Make one (free) or sign in, then come back.";
static void sign_in(void) { sprout_music(-1); input_sideways(false); input_sticks(false); ui_nav(true); account_scene_from(sprout_scene); }

// ---------- courses kept on this Wii, one after another: how long it is, then the course ----------
#define CRS_MAX 48000
#define CRS_N 24
static u8 crs[CRS_MAX + 4];
static int crs_len, crs_n, crs_page, crs_del;
static SrCourse ed;
static int ed_slot = -1;
static int crs_pack(const SrCourse *c, u8 *o) {
  u8 *p = o + 2;
  memcpy(p, c->name, 32); p += 32; *p++ = c->verified; *p++ = c->t; *p++ = c->w >> 8; *p++ = c->w; *p++ = c->s[0] >> 8; *p++ = c->s[0]; *p++ = c->s[1]; *p++ = c->g[0] >> 8; *p++ = c->g[0]; *p++ = c->g[1]; *p++ = c->n >> 8; *p++ = c->n;
  for (int i = 0; i < c->n; i++) { *p++ = c->e[i].kind; *p++ = c->e[i].x >> 8; *p++ = c->e[i].x; *p++ = c->e[i].y; }
  const int m = c->w * SR_R;
  for (int i = 0; i < m;) { int k = 1; while (i + k < m && k < 255 && c->map[i + k] == c->map[i]) k++; *p++ = c->map[i]; *p++ = k; i += k; }
  const int n = p - o; o[0] = n >> 8; o[1] = n;
  return n;
}
static int rd(const u8 *p) { return p[0] << 8 | p[1]; }
static bool crs_unpack(const u8 *o, SrCourse *c) {
  const u8 *p = o + 2, *end = o + rd(o);
  memset(c, 0, sizeof *c);
  if (end < p + 44) return false;
  memcpy(c->name, p, 32); c->name[31] = 0; c->verified = p[32]; c->t = p[33]; c->w = rd(p + 34); c->s[0] = rd(p + 36); c->s[1] = p[38]; c->g[0] = rd(p + 39); c->g[1] = p[41]; c->n = rd(p + 42); p += 44;
  if (c->t >= SR_NW || c->w < 20 || c->w > 300 || c->n > 400 || c->s[0] >= c->w || c->g[0] >= c->w || c->s[1] >= SR_R || c->g[1] >= SR_R || end < p + c->n * 4) return false;
  for (int i = 0; i < c->n; i++, p += 4) { c->e[i].kind = p[0]; c->e[i].x = rd(p + 1); c->e[i].y = p[3]; if (p[0] > EN_PLATV || p[0] == EN_SHELL || p[0] == EN_BOSS || c->e[i].x >= c->w || p[3] >= SR_R) return false; }
  int i = 0; const int m = c->w * SR_R;
  for (; p + 1 < end && i + p[1] <= m; p += 2) { if (p[0] > 14) return false; memset(c->map + i, p[0], p[1]); i += p[1]; }
  return i == m;
}
static u8 *crs_at(int k) { u8 *p = crs + 4; while (k-- && p < crs + 4 + crs_len) p += rd(p); return p; }
static void courses_load(void) {
  static SrCourse c;
  const int n = file_read("sprcrs", crs, sizeof crs);
  crs_len = crs_n = 0;
  if (n < 4 || memcmp(crs, "SPC1", 4)) { memcpy(crs, "SPC1", 4); return; }
  while (crs_len + 46 < n - 4 && crs_n < CRS_N) { const u8 *p = crs + 4 + crs_len; const int l = rd(p); if (l < 46 || crs_len + l > n - 4 || !crs_unpack(p, &c)) break; crs_len += l; crs_n++; }
}
static void courses_write(void) { file_write("sprcrs", crs, 4 + crs_len); }
static void course_drop(int k) { u8 *p = crs_at(k); const int l = rd(p); memmove(p, p + l, crs + 4 + crs_len - p - l); crs_len -= l; crs_n--; }
static char ed_note[40];
static int ed_note_t, ed_cam, ed_tool, recent[6] = {0, 1, 3, 14, 26, 27}, ed_scr;
static void ed_say(const char *s) { snprintf(ed_note, sizeof ed_note, "%s", s); ed_note_t = 150; }
static void ed_save(void) {
  static u8 b[2 + 44 + 1600 + 8400];
  const int n = crs_pack(&ed, b), was = ed_slot >= 0 && ed_slot < crs_n ? rd(crs_at(ed_slot)) : 0;
  if (crs_len - was + n > CRS_MAX || (!was && crs_n >= CRS_N)) { ed_say("NO ROOM: DELETE A COURSE FIRST"); return; }
  if (was) course_drop(ed_slot); else ed_slot = 0;
  u8 *p = crs_at(ed_slot);
  memmove(p + n, p, crs + 4 + crs_len - p); memcpy(p, b, n); crs_len += n; crs_n++;
  courses_write(); ed_say("SAVED");
}

// ---------- what the gallery's server says ----------
static const char *const EKIND[13] = {"blob", "beetle", "spiky", "bat", "hopper", "shooter", "ember", "icicle", "", "", "cp", "plath", "platv"};
static struct { char id[8], n[34], by[24]; int t, p, c; long best; } gal[40];
static struct { char tab[6], q[32]; int o, n, at, seq; bool more, loading; char err[120]; } GA = {.tab = "new"};
static struct { char id[8], n[34], by[24]; int t, p, c, ntop; struct { char n[24]; long ms; } top[10]; SrCourse C; } cur;
static struct { long ms, best; int rank; bool saved; char say[140]; } done_;
static const char *why(int status, json_t *o) {
  const char *e = str(o, "error");
  static const char *const M[][2] = {{"auth", "You need to be signed in to an online Arcade account."}, {"slow", "Wait a few seconds before uploading again."}, {"too_many", "You have uploaded the most courses you can (60). Delete one first."}, {"full", "The gallery is full right now."}, {"gone", "That course was deleted."}, {"bad", "Something about that course is not valid."}, {"big", "That course is too big to upload."}};
  for (int i = 0; i < 7; i++) if (!strcmp(e, M[i][0])) return M[i][1];
  return status == 403 ? "The Arcade's server isn't letting Wiis in yet." : status ? "Something went wrong." : "Could not reach the server. Check your Internet.";
}
static void words(char *o, int n, const char *s) { char *r = ui_readable(s); low(o, n, r ? r : ""); free(r); }
static bool course_in(json_t *d, SrCourse *c) {
  memset(c, 0, sizeof *c);
  json_t *m = json_object_get(d, "m"), *l = json_object_get(d, "e"), *s = json_object_get(d, "s"), *g = json_object_get(d, "g"), *e; size_t i;
  c->w = num(d, "w", 0); c->t = within(num(d, "t", 0), 0, SR_NW - 1);
  if (c->w < 20 || c->w > 300 || !json_is_array(m)) return false;
  int at = 0; const int all = c->w * SR_R;
  for (i = 0; i + 1 < json_array_size(m); i += 2) { const int id = json_number_value(json_array_get(m, i)), n = within(json_number_value(json_array_get(m, i + 1)), 0, all - at); memset(c->map + at, id < 0 || id > 14 ? 0 : id, n); at += n; }
  json_array_foreach(l, i, e) { const char *k = json_string_value(json_array_get(e, 0)); for (int j = 0; k && j < 13 && c->n < 400; j++) if (EKIND[j][0] && !strcmp(k, EKIND[j])) { const int x = json_number_value(json_array_get(e, 1)), y = json_number_value(json_array_get(e, 2)); if (x < 0 || x >= c->w || y < -4 || y >= SR_R + 4) break; c->e[c->n].kind = j; c->e[c->n].x = x; c->e[c->n++].y = y; break; } }
  for (int j = 0; j < 2; j++) { c->s[j] = within(json_number_value(json_array_get(s, j)), 0, j ? SR_R - 1 : c->w - 1); c->g[j] = within(json_number_value(json_array_get(g, j)), 0, j ? SR_R - 1 : c->w - 1); }
  return true;
}
static json_t *course_out(const SrCourse *c) {
  json_t *m = json_array(), *e = json_array(); const int all = c->w * SR_R;
  for (int i = 0; i < all;) { int k = 1; while (i + k < all && c->map[i + k] == c->map[i]) k++; json_array_append_new(m, json_integer(c->map[i])); json_array_append_new(m, json_integer(k)); i += k; }
  for (int i = 0; i < c->n; i++) json_array_append_new(e, json_pack("[s,i,i]", EKIND[c->e[i].kind], c->e[i].x, c->e[i].y));
  return json_pack("{s:i,s:i,s:i,s:o,s:o,s:[i,i],s:[i,i]}", "v", 1, "t", c->t, "w", c->w, "m", m, "e", e, "s", c->s[0], c->s[1], "g", c->g[0], c->g[1]);
}
static void gal_got(int st_, json_t *o, int tag) {
  json_t *l = json_object_get(o, "list"), *c; size_t i;
  if (tag != GA.seq) return;
  GA.loading = false; GA.n = 0; GA.more = json_is_true(json_object_get(o, "more")); GA.err[0] = 0;
  if (st_ != 200 || !json_is_array(l)) { snprintf(GA.err, sizeof GA.err, "%s", why(st_, o)); return; }
  json_array_foreach(l, i, c) if (GA.n < 40) { snprintf(gal[GA.n].id, 8, "%s", str(c, "id")); words(gal[GA.n].n, 34, str(c, "n")); words(gal[GA.n].by, 24, str(c, "by")); gal[GA.n].t = within(num(c, "t", 0), 0, SR_NW - 1); gal[GA.n].p = num(c, "p", 0); gal[GA.n].c = num(c, "c", 0); gal[GA.n].best = num(json_object_get(c, "wr"), "ms", 0); GA.n++; }
}
static void gal_load(void) {
  char p[160], q[100]; int n = 0;
  for (const u8 *s = (u8 *)GA.q; *s && n < 94; s++) n += sprintf(q + n, (*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') ? "%c" : "%%%02X", *s);
  q[n] = 0; snprintf(p, sizeof p, "/sp/list?s=%s&q=%s&o=%d", GA.tab, q, GA.o);
  GA.loading = true; GA.at = 0; GA.err[0] = 0; net_ask("GET", p, false, NULL, gal_got, ++GA.seq);
}
static void times_in(json_t *l) { json_t *t; size_t i; cur.ntop = 0; json_array_foreach(l, i, t) if (cur.ntop < 10) { words(cur.top[cur.ntop].n, 24, str(t, "n")); cur.top[cur.ntop++].ms = num(t, "ms", 0); } }
static void course_got(int st_, json_t *o, int tag) {
  if (ui != U_WAIT || tag != GA.seq) return;
  if (st_ != 200 || !course_in(json_object_get(o, "d"), &cur.C)) { tell_user("COURSE", why(st_, o), U_GAL); return; }
  snprintf(cur.id, sizeof cur.id, "%s", str(o, "id")); words(cur.n, sizeof cur.n, str(o, "n")); words(cur.by, sizeof cur.by, str(o, "by")); cur.t = cur.C.t; cur.p = num(o, "p", 0); cur.c = num(o, "c", 0);
  times_in(json_object_get(o, "top")); ui = U_COURSE;
}
static void course_open(const char *id) { char p[40]; snprintf(p, sizeof p, "/sp/get?id=%.6s", id); wait_("LOADING..."); net_ask("GET", p, false, NULL, course_got, ++GA.seq); }
static void course_play(void) {
  G.mode = SR_COURSE; play_c = cur.C; G.run_t = 0; G.power = 0; ui = U_NONE; snprintf(course_name, sizeof course_name, "%s", cur.n); snprintf(course_by, sizeof course_by, "%s", cur.by); snprintf(course_id, sizeof course_id, "%s", cur.id);
  go(F_START);
}
static void time_got(int st_, json_t *o, int tag) {
  (void)tag;
  done_.saved = true;
  if (st_ != 200) { snprintf(done_.say, sizeof done_.say, "%s", why(st_, o)); return; }
  done_.best = num(o, "best", 0); done_.rank = num(o, "rank", 0); times_in(json_object_get(o, "top"));
  if (done_.best < done_.ms) snprintf(done_.say, sizeof done_.say, "YOUR BEST IS STILL %s.  YOU ARE #%d", time_s(done_.best), done_.rank); else snprintf(done_.say, sizeof done_.say, "YOU ARE #%d", done_.rank);
}
static void course_done(long ms) {
  st = TITLE; st_t = 0; G.mode = SR_STORY; G.power = K.power; sprout_music(0); ui = U_DONE;
  done_.ms = ms; done_.saved = false; cur.ntop = 0;
  if (!signed_in()) { done_.saved = true; snprintf(done_.say, sizeof done_.say, "Sign in to an Arcade account to save your time."); return; }
  strcpy(done_.say, "SAVING YOUR TIME...");
  net_ask("POST", "/sp/time", true, json_pack("{s:s,s:i}", "id", course_id, "ms", (int)ms), time_got, 0);
}
static void up_got(int st_, json_t *o, int tag) { (void)tag; if (ui != U_WAIT) return; if (st_ != 200) { tell_user("UPLOAD FAILED", why(st_, o), U_NONE); return; } char b[90]; snprintf(b, sizeof b, "Your course is in the gallery. Its ID is %.8s", str(o, "id")); tell_user("UPLOADED!", b, U_NONE); }
static void del_got(int st_, json_t *o, int tag) { (void)tag; if (ui != U_WAIT) return; if (st_ != 200) tell_user("DELETE FAILED", why(st_, o), U_GAL); else { ui = U_GAL; gal_load(); } }

// ---------- the course maker ----------
// what it builds with, in the website's order: a tile (its number), someone in it, the start, the goal and the eraser
typedef struct { char k; u8 id; const char *n; } Tool;
static const Tool TOOL[28] = {{'t', 1, "GROUND"}, {'t', 2, "BRICK"}, {'t', 14, "GEM BRICK"}, {'t', 3, "GEM BLOCK"}, {'t', 12, "POWER BLOCK"}, {'t', 13, "1UP BLOCK"}, {'t', 4, "EMPTY BLOCK"}, {'t', 5, "STONE"}, {'t', 6, "LEDGE"}, {'t', 10, "ICE"}, {'t', 9, "SPRING"}, {'t', 7, "SPIKES"}, {'t', 8, "LAVA"}, {'t', 11, "GEM"},
  {'e', EN_BLOB, "BLOB"}, {'e', EN_BEETLE, "BEETLE"}, {'e', EN_SPIKY, "SPIKY"}, {'e', EN_HOPPER, "HOPPER"}, {'e', EN_BAT, "BAT"}, {'e', EN_SHOOTER, "SPITTER"}, {'e', EN_EMBER, "EMBER"}, {'e', EN_ICICLE, "ICICLE"}, {'e', EN_PLATH, "MOVING LEDGE"}, {'e', EN_PLATV, "LIFT"}, {'e', EN_CP, "CHECKPOINT"}, {'s', 0, "START"}, {'g', 0, "GOAL"}, {'x', 0, "ERASER"}};
#define EZ 1.5f                                                    // how big it's shown while it's being built
#define ETOP 64.0f
static float eW(void) { return gW / EZ; }
static void tile(int m, float x, float y) { spr(&t_tile, x, y, m % 8 * 18 + 1, (m >> 3) * 18 + 1, 16, 16, false, false); }
static void small(int i, float x, float y) { Quad p = {x, y, 8, 8, (i % 8 * 24 + 1) / 192.0f, ((i >> 3) * 36 + 19) / 72.0f, (i % 8 * 24 + 17) / 192.0f, ((i >> 3) * 36 + 35) / 72.0f, tint}; tex_pieces(&t_bits, &p, 1); }
static void icon(int k, float x, float y) {                        // 16 x 16
  const Tool *t = &TOOL[k];
  if (t->k == 't') switch (t->id) {
    case 1: tile(0, x, y); break; case 2: tile(8, x, y); break; case 3: tile(4, x, y); break; case 4: tile(7, x, y); break; case 5: tile(9, x, y); break; case 10: tile(10, x, y); break;
    case 6: cell(S_PLAT, x, y, false, false); break; case 7: cell(S_SPIKE, x, y, false, false); break; case 8: cell(S_LAVA, x, y, false, false); break; case 9: cell(S_SPRING, x, y, false, false); break; case 11: bit(B_GEM, x, y); break;
    case 12: tile(4, x, y); small(B_BERRY, x + 4, y + 4); break; case 13: tile(4, x, y); small(B_HEART, x + 4, y + 4); break; case 14: tile(8, x, y); small(B_GEM, x + 4, y + 4); break;
  } else if (t->k == 'e') switch (t->id) {
    case EN_BLOB: cell(S_BLOB, x, y, true, false); break; case EN_BEETLE: cell(S_BEETLE, x, y, true, false); break; case EN_SPIKY: cell(S_SPIKY, x, y, true, false); break; case EN_BAT: cell(S_BAT, x, y, true, false); break; case EN_HOPPER: cell(S_HOP, x, y, true, false); break; case EN_SHOOTER: cell(S_SHOOT, x, y, true, false); break;
    case EN_EMBER: cell(S_EMBER, x + 2, y + 3, false, false); break; case EN_ICICLE: cell(S_ICE, x + 3, y, false, false); break;
    case EN_CP: { Quad p = {x + 2, y, 12, 16, 97 / 192.0f, 39 / 72.0f, 109 / 192.0f, 71 / 72.0f, tint}; tex_pieces(&t_bits, &p, 1); break; }
    default: cell(S_PLAT, x, y + 6, false, false); if (t->id == EN_PLATH) { rect(x + 3, y + 2, 10, 1, FULL); rect(x + 11, y + 1, 1, 3, FULL); rect(x + 4, y + 1, 1, 3, FULL); } else { rect(x + 7, y, 2, 5, FULL); rect(x + 6, y + 1, 4, 1, FULL); }
  } else if (t->k == 's') hero_at(x, y, 0, false, false, 0, false, false);
  else if (t->k == 'g') { Quad p = {x + 2, y, 12, 15, 97 / 192.0f, 15 / 72.0f, 113 / 192.0f, 35 / 72.0f, tint}; tex_pieces(&t_bits, &p, 1); }
  else for (int i = 2; i < 14; i++) { rect(x + i, y + i, 2, 2, 0xff4a5aff); rect(x + 15 - i, y + i, 2, 2, 0xff4a5aff); }
}
static void ed_build(void) { sr_course(&ed); world(ed.t); }
static void ed_open(void) {
  const bool won = G.mode == SR_TEST && st == CLEAR;
  if (won) ed.verified = true;
  st = EDIT; st_t = 0; ui = U_NONE; G.mode = SR_STORY; G.power = K.power; nparts = 0; frame_ &= 0xffff; L.nbump = 0; ed_build(); sprout_music(ed.t);
  if (won) { ed_save(); ed_say("CLEARED! READY TO UPLOAD"); }
}
static void ed_new(void) { memset(&ed, 0, sizeof ed); ed.w = 100; for (int x = 0; x < 100; x++) ed.map[1200 + x] = ed.map[1300 + x] = 1; ed.s[0] = 2; ed.s[1] = ed.g[1] = 11; ed.g[0] = 95; ed_slot = -1; ed_cam = 0; }
static void ed_changed(void) { ed.verified = false; ed_build(); }
static void ed_resize(int d) {
  static u8 m[300 * SR_R];
  int w = ed.w + d, n = 0; w = w < 20 ? 20 : w > 300 ? 300 : w;
  if (w == ed.w) return;
  for (int y = 0; y < SR_R; y++) for (int x = 0; x < w; x++) m[y * w + x] = x < ed.w ? ed.map[y * ed.w + x] : y >= 12;
  memcpy(ed.map, m, w * SR_R); ed.w = w;
  for (int i = 0; i < ed.n; i++) if (ed.e[i].x < w) ed.e[n++] = ed.e[i];
  ed.n = n; if (ed.s[0] >= w) ed.s[0] = w - 1;
  if (ed.g[0] >= w) ed.g[0] = w - 1;
  ed_changed();
}
static void ed_put(int tx, int ty, bool erase) {
  const Tool *t = &TOOL[ed_tool];
  if (tx < 0 || tx >= ed.w || ty < 0 || ty >= SR_R) return;
  const int i = ty * ed.w + tx; int k = -1; bool ch = false;
  for (int j = 0; j < ed.n && k < 0; j++) if (ed.e[j].x == tx && ed.e[j].y == ty) k = j;
#define DROP(j) (ed.e[j] = ed.e[ed.n - 1], ed.n--)
  if (erase || t->k == 'x') { if (k >= 0) { DROP(k); ch = true; } else if (ed.map[i]) { ed.map[i] = 0; ch = true; } }
  else if (t->k == 't') { if (ed.map[i] != t->id) { ed.map[i] = t->id; ch = true; } if (k >= 0) { DROP(k); ch = true; } if (ch) snd("tick"); }
  else if (t->k == 'e') {
    if (k >= 0 && ed.e[k].kind == t->id) return;
    if (t->id == EN_CP) for (int j = 0; j < ed.n; j++) if (ed.e[j].kind == EN_CP) { DROP(j); k = -1; for (int q = 0; q < ed.n; q++) if (ed.e[q].x == tx && ed.e[q].y == ty) k = q; break; }
    if (k >= 0) DROP(k);
    if (ed.n < 400) { ed.e[ed.n].kind = t->id; ed.e[ed.n].x = tx; ed.e[ed.n++].y = ty; ed.map[i] = 0; ch = true; }
  } else { short *q = t->k == 's' ? ed.s : ed.g; if (q[0] == tx && q[1] == ty) return; q[0] = tx; q[1] = ty; ed.map[i] = 0; ch = true; }
  if (ch) ed_changed();
}
static bool in_level(const Pad *p) { return p->y >= ETOP && p->y < ETOP + SR_LH * EZ; }
static void ed_cell(const Pad *p, int *tx, int *ty) { *tx = (int)floorf((p->x / EZ + ed_cam) / T); *ty = (int)floorf((p->y - ETOP) / EZ / T); }
static void ed_scroll(int d) { const int most = ed.w * T - (int)eW(); ed_cam += d; if (ed_cam > most) ed_cam = most; if (ed_cam < 0) ed_cam = 0; }
static void ed_step(void) {
  if (ed_note_t > 0) ed_note_t--;
  for (int i = 0; i < 4; i++) { const Pad *p = &pads[i]; if (p->on && (p->ir || p->stick)) { if (p->held & B_LEFT) { ed_scr++; ed_scroll(ed_scr > 40 ? -12 : -5); } else if (p->held & B_RIGHT) { ed_scr++; ed_scroll(ed_scr > 40 ? 12 : 5); } else ed_scr = 0; } }
}
static void pick_tool(int k) { ed_tool = k; for (int i = 0; i < 6; i++) if (recent[i] == k) return; memmove(recent + 1, recent, 5 * sizeof *recent); recent[0] = k; }
static void ed_test(void) { ed_save(); G.mode = SR_TEST; play_c = ed; G.run_t = 0; G.power = 0; ed_note_t = 0; level_start(false); }
static void ed_upload(void) {
  if (!ed.verified) { tell_user("CLEAR IT FIRST", "Press TEST and reach the crystal once. Then you can upload it.", U_NONE); return; }
  if (!signed_in()) { tell_user("UPLOAD", "You need an online Arcade account for this. Your course is saved: sign in from the game's ONLINE menu, then come back.", U_NONE); return; }
  if (!ed.name[0]) type_in("Name your course", "", 30, KB_TEXT, TY_NAMEUP); else ui = U_UP;
}
static void ed_exit(void) { ed_save(); st = TITLE; st_t = 0; ui = U_MAKER; sprout_music(0); }
static void ed_draw(void) {
  const int keep_w = W;
  char b[64];
  cam_x = ed_cam; sh_y = 0; W = (int)ceilf(eW());
  gfx_clip(ETOP, ETOP + SR_LH * EZ);
  gfx_push(0, ETOP + VT * EZ, EZ, 1);
  { world(L.wi); Quad p = {0, 0, W, H, 0, 0, 1, 1, FULL}; tex_pieces(&t_sky, &p, 1); }
  behind(L.wi, cam_x); deco(); tiles();
  for (int x = -(cam_x % T); x < W; x += T) rect(x, -VT, 1, SR_LH, 0xffffff12);
  for (int y = 0; y <= SR_R; y++) rect(0, y * T - VT, W, 1, 0xffffff12);
  if (ed.w * T - cam_x < W) rect(ed.w * T - cam_x, 0, W, H, 0x0d0b168c);
  for (int i = 0; i < ed.n; i++) {
    const int k = ed.e[i].kind; const float x = ed.e[i].x * T - cam_x, y = ed.e[i].y * T - VT;
    if (x < -48 || x > W) continue;
    if (k == EN_PLATH || k == EN_PLATV) { platform(x, y); if (k == EN_PLATV) rect(x + 24, y - 80, 1, 80, 0xffffff80); else { int n = ed.w - 3 - ed.e[i].x; n = (n < 5 ? n : 5) * 16 - 32; if (n > 0) rect(x + 48, y + 2, n, 1, 0xffffff80); } }
    else if (k == EN_CP) bit(B_CPON, x + 2, y - 16);
    else for (int j = 14; j < 22; j++) if (TOOL[j].id == k) icon(j, x, y);
  }
  hero_at(ed.s[0] * T - cam_x, ed.s[1] * T - VT, 0, false, false, 0, false, false); bit(B_PEDESTAL, ed.g[0] * T - cam_x - 1, ed.g[1] * T - VT + 8); bit(B_CRYSTAL + (frame_ >> 4) % 3, ed.g[0] * T - cam_x, ed.g[1] * T - VT - 12);
  if (!ui && !typing) for (int i = 0; i < 4; i++) if (pads[i].ptr && in_level(&pads[i])) {
    int tx, ty; ed_cell(&pads[i], &tx, &ty);
    if (tx >= ed.w || ty >= SR_R) continue;
    const float x = tx * T - cam_x, y = ty * T - VT;
    tint = 0xffffff8c; icon(ed_tool, x, y); tint = FULL;
    rect(x, y, 16, 1, FULL); rect(x, y + 15, 16, 1, FULL); rect(x, y, 1, 16, FULL); rect(x + 15, y, 1, 16, FULL);
  }
  gfx_pop();
  gfx_push(0, 0, 2, 1);
  low(b, sizeof b - 20, ed.name[0] ? ed.name : "UNTITLED"); strcat(b, ed.verified ? " - CLEARED" : " - NOT CLEARED YET"); txt(b, 13, ETOP / 2 + 5, ed.verified ? LIME : CREAM, 1, AL);
  txt("A PLACES  B ERASES  + PAD SCROLLS", gW / 2 - 13, ETOP / 2 + 5, FULL, 1, AR);
  if (ed_note_t > 0) txt(ed_note, gW / 4, ETOP / 2 + 22, YEL, 2, AC);
  gfx_pop();
  gfx_clip(0, GH); W = keep_w;
}
static void ed_bars(void) {
  char b[40]; float g = 0, x = 24;
  const bool wide = gW > 700;
  rect(0, 0, gW, ETOP, 0x17132aff); rect(0, ETOP - 3, gW, 3, NIGHT); rect(0, 400, gW, 80, 0x17132aff); rect(0, 400, gW, 3, NIGHT);
  // what's in your hand, and the last few you used
  const float tw = wide ? 250 : 220;
  ui_first();
  if (ui_hot(x, 16, tw, 42, &g, NULL)) { ui = U_TOOLS; snd("pick"); }
  rect(x, 16, tw, 42, g > .5f ? YEL : NIGHT); rect(x + 3, 19, tw - 6, 36, MINT); gfx_push(x + 6, 21, 2, 1); icon(ed_tool, 0, 0); gfx_pop(); text_fit(FY, 12, x + 46, 37, tw - 56, AL, NIGHT, TOOL[ed_tool].n);
  for (int i = 0; i < 6; i++) {
    const float rx = x + tw + 10 + i * 46; g = 0;
    if (ui_hot(rx, 16, 42, 42, &g, NULL)) { pick_tool(recent[i]); snd("pick"); }
    rect(rx, 16, 42, 42, g > .5f ? YEL : NIGHT); rect(rx + 3, 19, 36, 36, recent[i] == ed_tool ? MINT : 0x2e2750ff); gfx_push(rx + 5, 21, 2, 1); icon(recent[i], 0, 0); gfx_pop();
  }
  const float y = 409, gap = wide ? 8 : 5, nw = wide ? 190 : 120; x = wide ? 36 : 22;
  if (btn(x, y, 30, 40, "<", BLUE_)) { ed.t = (ed.t + SR_NW - 1) % SR_NW; ed_changed(); sprout_music(ed.t); }
  rect(x + 32, y, nw, 40, NIGHT); snprintf(b, sizeof b, "%d. %s", ed.t + 1, sr_world[ed.t].name); text_fit(FY, 11.5f, x + 32 + nw / 2, y + 20, nw - 12, AC, FULL, b);
  if (btn(x + 34 + nw, y, 30, 40, ">", BLUE_)) { ed.t = (ed.t + 1) % SR_NW; ed_changed(); sprout_music(ed.t); }
  x += 64 + nw + gap;
  if (btn(x, y, 28, 40, "-", BLUE_)) ed_resize(-10);
  snprintf(b, sizeof b, "%d", ed.w); text(FY, 12, x + 47, y + 20, AC, YEL, b); if (btn(x + 66, y, 28, 40, "+", BLUE_)) ed_resize(10);
  x += 94 + gap;
  const float r = gW - (wide ? 36 : 22) - x - gap * 3;
  if (btn(x, y, r * .26f, 40, "TEST", GREEN_) || any.down & B_PLUS) { ed_test(); return; }
  if (btn(x + r * .26f + gap, y, r * .23f, 40, "SAVE", BLUE_)) { if (!ed.name[0]) type_in("Name your course", "", 30, KB_TEXT, TY_NAME); else ed_save(); }
  if (btn(x + r * .49f + gap * 2, y, r * .29f, 40, "UPLOAD", BLUE_)) ed_upload();
  if (btn(x + r * .78f + gap * 3, y, r * .22f, 40, "EXIT", RED_) || any.down & B_HOME) { ed_exit(); return; }
  if (any.down & B_MINUS) { ui = U_TOOLS; snd("pick"); }
}
static void ed_frame(void) {
  static int lx[4], ly[4];
  static bool busy_[4];                                           // this press was for something else
  bool nav = false;
  if (ui || typing || st_t < 2) for (int i = 0; i < 4; i++) busy_[i] = true;
  if (st_t < 9) st_t++;
  if (!ui && !typing) for (int i = 0; i < 4; i++) {
    Pad *p = &pads[i];
    if (!p->on) continue;
    const u32 put = p->side ? B_2 | B_A : B_A, rub = p->side ? B_1 | B_B : B_B;
    if (!p->ir && !p->stick) {                                     // not pointing: the + Pad moves from one square to the next
      const u32 d = p->repeat;
      float x = p->x, y = p->y; const float s = T * EZ;
      if (!p->ptr) { if (d & (B_UP | B_DOWN | B_LEFT | B_RIGHT)) input_warp(i, s * 4.5f - fmodf(ed_cam * EZ, s), ETOP + s * 9.5f); }
      else if (in_level(p)) {
        if (d & B_LEFT) { if (x > s * 3) x -= s; else ed_scroll(-T); }
        if (d & B_RIGHT) { if (x < gW - s * 3) x += s; else ed_scroll(T); }
        if (d & B_UP) y = y - s < ETOP ? 37 : y - s;
        if (d & B_DOWN) y = y + s > ETOP + SR_LH * EZ ? 429 : y + s;
        if (x != p->x || y != p->y) input_warp(i, x, y);
      } else if ((y < ETOP && d & B_DOWN) || (y > 400 && d & B_UP)) input_warp(i, x, y < ETOP ? ETOP + s * .5f : ETOP + s * 13.5f);
      else nav = true;
    }
    if (busy_[i]) { if (p->held & (put | rub)) continue; busy_[i] = false; }
    if (!p->ptr || !in_level(p)) { lx[i] = -1; if (p->held & (put | rub)) busy_[i] = true; continue; }
    int tx, ty; ed_cell(p, &tx, &ty);
    if (p->down & (put | rub)) lx[i] = -1;
    if (p->held & (put | rub) && (tx != lx[i] || ty != ly[i])) { lx[i] = tx; ly[i] = ty; ed_put(tx, ty, !(p->held & put)); }
  }
  ui_nav(nav || ui);
  ed_draw();
  if (ui || typing) ui_block(true);
  ed_bars();
  ui_block(false);
}

// ---------- the panels ----------
static void times(float x, float y, float w) {
  if (!cur.ntop) { text_wrap_mid(FY, 11, gW / 2, y + 20, w, 18, 3, 0xdcd8f0ff, "NOBODY HAS CLEARED IT YET. BE THE FIRST!"); return; }
  char me[24]; low(me, sizeof me, save.name);
  for (int i = 0; i < cur.ntop; i++) {
    const float cw = (w - 8) / 2, cx = x + i / 5 * (cw + 8), cy = y + i % 5 * 25; char b[8];
    rect(cx, cy, cw, 22, signed_in() && !strcmp(me, cur.top[i].n) ? 0x2f6a4aff : 0x2e2750ff); sprintf(b, "%d.", i + 1);
    text(FY, 11, cx + 6, cy + 11, AL, YEL, b); text_fit(FY, 11, cx + 36, cy + 11, cw - 130, AL, FULL, cur.top[i].n); text(FY, 11, cx + cw - 6, cy + 11, AR, FULL, time_s(cur.top[i].ms));
  }
}
static bool side_by(float x, float y, float w, const char *a, const char *b, int ka, int kb, bool *first) { const bool f = btn(x, y, w / 2 - 5, 40, a, ka), s = btn(x + w / 2 + 5, y, w / 2 - 5, 40, b, kb); *first = f; return f || s; }
static void how(void) {
  static const char *const R[][2] = {{"WII REMOTE, SIDEWAYS", "+ PAD MOVES, 2 JUMPS, 1 RUNS AND FIRES"}, {"WITH A NUNCHUK", "STICK MOVES, A OR C JUMPS, B OR Z RUNS AND FIRES"}, {"CLASSIC AND GAMECUBE", "STICK OR + PAD, A JUMPS, B RUNS AND FIRES"}, {"EVERY CONTROLLER", "+ PAUSES. HOLD JUMP TO GO HIGHER, RUN TO GO FASTER"}};
  float x, y; const float w = gW > 700 ? 640 : 580; panel(w, 418, &x, &y); heading(y + 30, w - 40, "CONTROLS");
  for (int i = 0; i < 4; i++) { const float ry = y + 54 + i * 52; rect(x + 18, ry, w - 36, 46, NIGHT); rect(x + 20, ry + 2, w - 40, 42, 0x2e2750ff); text(FY, 12, x + 30, ry + 15, AL, MINT, R[i][0]); text_fit(FY, 10.5f, x + 30, ry + 32, w - 62, AL, FULL, R[i][1]); }
  para(y + 284, w - 50, 0xdcd8f0ff, "JUMP ON ENEMIES. A BERRY MAKES YOU BIG, A FRUIT LETS YOU FIRE. REACH THE CRYSTAL. 2 OR MORE CONTROLLERS: PLAY TOGETHER FROM THE TITLE.");
  ui_first(); if (btn(x + 18, y + 362, w - 36, 40, "BACK", BLUE_) || backed()) ui = U_NONE;
}
static void hub(void) {
  float x, y; const float w = 500, h = signed_in() ? 332 : 376; panel(w, h, &x, &y); heading(y + 32, w - 40, "ONLINE");
  float by = y + 84;
  if (signed_in()) { char b[60], n[24]; low(n, sizeof n, save.name); snprintf(b, sizeof b, "SIGNED IN AS %s", n); para(y + 62, w - 40, 0xdcd8f0ff, b); } else { para(y + 62, w - 40, 0xffb0a0ff, NEED); by += 44; }
  ui_first();
  if (signed_in() ? btn(x + 18, by, w - 36, 44, "CO-OP - UP TO 6", GREEN_) : btn(x + 18, by, w - 36, 44, "SIGN IN", GREEN_)) { if (!signed_in()) { sign_in(); return; } ui = U_COOP; if (!N.lob) { N.listed[0] = 0; N.nr = 0; N.lob = chan_open("sprout-lobbies", save.name); } }
  if (btn(x + 18, by + 54, w - 36, 44, "COURSE MAKER", GREEN_)) ui = U_MAKER;
  if (btn(x + 18, by + 108, w - 36, 44, "COURSE GALLERY", GREEN_)) { ui = U_GAL; gal_load(); }
  if (btn(x + 18, by + 176, w - 36, 44, "BACK", BLUE_) || backed()) { ui = U_NONE; if (N.lob) { chan_close(N.lob); N.lob = NULL; } }
}
static void coop(void) {
  static int at;
  float x, y; const float w = 560, h = 424; panel(w, h, &x, &y); heading(y + 30, w - 40, "CO-OP");
  para(y + 58, w - 40, 0xdcd8f0ff, "Up to 6 players, here and on the website. Everyone has to reach the crystal to clear a level together.");
  ui_first();
  bool a; if (side_by(x + 18, y + 116, w - 36, "CREATE ROOM", "JOIN WITH A CODE", GREEN_, GREEN_, &a)) { if (a) { char c[6] = {0}; u8 r[5]; rand_bytes(r, 5); for (int i = 0; i < 5; i++) c[i] = "ABCDEFGHJKLMNPQRSTUVWXYZ"[r[i] % 24]; room_open(c, true); } else type_in("Room code", "", 5, KB_CODE, TY_ROOM); return; }
  text(FY, 12, x + 18, y + 174, AL, MINT, "OPEN ROOMS");
  if (at >= N.nr) at = 0;
  if (!N.nr) para(y + 210, w - 40, 0xdcd8f0ff, !N.lob ? "The server can't be reached right now." : chan_state(N.lob) != CH_JOINED ? "LOOKING FOR ROOMS..." : "NO OPEN ROOMS RIGHT NOW. CREATE ONE!");
  for (int i = at; i < N.nr && i < at + 4; i++) { char b[90], n[24]; low(n, sizeof n, N.room[i].h); snprintf(b, sizeof b, "%s'S ROOM - %d/6 - %d-%d%s", n, N.room[i].n, (N.room[i].l >> 2) + 1, (N.room[i].l & 3) + 1, N.room[i].play ? " - PLAYING" : ""); if (row(x + 18, y + 190 + (i - at) * 40, w - 36, 36, 0, b, NULL, true)) { room_open(N.room[i].c, false); return; } }
  if (N.nr > 4 && btn(x + w - 138, y + 160, 120, 26, "MORE", BLUE_)) at = at + 4 < N.nr ? at + 4 : 0;
  if (btn(x + 18, y + h - 58, w - 36, 40, "BACK", BLUE_) || backed()) ui = U_HUB;
}
static void room(void) {
  float x, y; char b[80], n[24]; const float w = 540, h = 430; panel(w, h, &x, &y); snprintf(b, sizeof b, "ROOM %s", N.code); heading(y + 30, w - 40, b);
  para(y + 56, w - 40, 0xdcd8f0ff, "SHARE THE CODE. UP TO 6 PLAYERS.");
  for (int i = 0; i < N.n && i < 6; i++) { low(n, sizeof n, N.m[i].n); snprintf(b, sizeof b, "%s%s%s", n, N.m[i].host ? " (HOST)" : "", N.m[i].play ? " - PLAYING" : !strcmp(N.m[i].n, N.me) ? " - YOU" : ""); row(x + 18 + (i & 1) * ((w - 28) / 2 - 4), y + 76 + (i >> 1) * 42, (w - 44) / 2, 38, PCOL[i][0], b, NULL, false); }
  text(FY, 12, x + 18, y + 220, AL, MINT, "LEVEL");
  const int lv = N.lvl, most = K.u < SR_NL - 1 ? K.u : SR_NL - 1;
  rect(x + 66, y + 234, w - 132, 40, NIGHT); snprintf(b, sizeof b, "%d-%d  %s", (lv >> 2) + 1, (lv & 3) + 1, sr_world[lv >> 2].levels[lv & 3]); text_fit(FY, 12, x + w / 2, y + 254, w - 150, AC, FULL, b);
  if (N.host) { if (btn(x + 18, y + 234, 44, 40, "<", BLUE_) && lv > 0) { N.lvl--; track(); } if (btn(x + w - 62, y + 234, 44, 40, ">", BLUE_) && lv < most) { N.lvl++; track(); } ui_first(); if (btn(x + 18, y + 296, w - 36, 48, "START", GREEN_)) { new_run(false); return; } }
  else para(y + 318, w - 40, 0xdcd8f0ff, "WAITING FOR THE HOST TO START...");
  if (btn(x + 18, y + h - 62, w - 36, 42, "LEAVE ROOM", RED_) || backed()) { leave_room(); ui = U_COOP; }
}
static void maker(void) {
  float x, y; const float w = 560, h = 430; char b[60]; panel(w, h, &x, &y); heading(y + 30, w - 40, "COURSE MAKER");
  para(y + 54, w - 36, 0xdcd8f0ff, "Build with blocks and enemies, clear your course with TEST, then upload it to the gallery.");
  ui_first(); if (btn(x + 18, y + 108, w - 36, 42, "NEW COURSE", GREEN_)) { ed_new(); ed_open(); return; }
  if (crs_page * 4 >= crs_n) crs_page = 0;
  if (!crs_n) para(y + 200, w - 40, 0xdcd8f0ff, "NO COURSES YET.");
  for (int i = crs_page * 4; i < crs_n && i < crs_page * 4 + 4; i++) {
    const u8 *p = crs_at(i) + 2; const float ry = y + 160 + (i & 3) * 50; char n[40], s[60]; low(n, sizeof n, p[0] ? (const char *)p : "UNTITLED"); snprintf(b, sizeof b, "%s%s", n, p[32] ? "  (CLEARED)" : ""); snprintf(s, sizeof s, "%s - %d WIDE", sr_world[p[33]].name, rd(p + 34));
    row(x + 18, ry, w - 190, 46, chip(p[33]), b, s, false);
    if (btn(x + w - 166, ry + 3, 92, 40, "EDIT", GREEN_)) { ed_slot = i; if (crs_unpack(crs_at(i), &ed)) { ed_cam = 0; ed_open(); } return; }
    if (btn(x + w - 68, ry + 3, 50, 40, "X", RED_)) { crs_del = i; ui = U_MDEL; return; }
  }
  if (crs_n > 4) { if (btn(x + w / 2 + 5, y + h - 60, w / 2 - 23, 42, "MORE", BLUE_)) crs_page = (crs_page + 1) * 4 < crs_n ? crs_page + 1 : 0; }
  if (btn(x + 18, y + h - 60, crs_n > 4 ? w / 2 - 23 : w - 36, 42, "BACK", BLUE_) || backed()) ui = U_HUB;
}
static int ask(const char *t, const char *s, const char *yes, const char *no, int k) {      // 1 yes, 2 no
  float x, y; const float w = 520; panel(w, 240, &x, &y); heading(y + 36, w - 40, t); para(y + 74, w - 50, 0xdcd8f0ff, s);
  if (!no) { ui_first(); return btn(x + 18, y + 178, w - 36, 44, yes, k) || backed() ? 1 : 0; }
  bool a; const bool hit = side_by(x + 18, y + 178, w - 36, yes, no, k, BLUE_, &a);
  return hit ? a ? 1 : 2 : backed() ? 2 : 0;
}
static void gallery(void) {
  static const char *const TAB[3][2] = {{"new", "NEW"}, {"top", "TOP"}, {"plays", "MOST PLAYED"}};
  float x, y; const float w = gW > 700 ? 660 : 592, h = 436; char b[120]; panel(w, h, &x, &y); heading(y + 28, w - 40, "COURSE GALLERY");
  const float tw = (w - 36 - 150) / 3;
  for (int i = 0; i < 3; i++) { float g = 0; const bool on = !strcmp(GA.tab, TAB[i][0]); const float tx = x + 18 + i * tw; if (!on) ui_first(); if (ui_hot(tx, y + 50, tw - 6, 36, &g, NULL) && !on) { strcpy(GA.tab, TAB[i][0]); GA.o = 0; gal_load(); snd("pick"); } rect(tx, y + 50, tw - 6, 36, g > .5f ? YEL : NIGHT); rect(tx + 2, y + 52, tw - 10, 32, on ? MINT : 0x2e2750ff); text_fit(FY, 11.5f, tx + tw / 2 - 3, y + 68, tw - 18, AC, on ? NIGHT : 0xa8a4c8ff, TAB[i][1]); }
  if (btn(x + w - 164, y + 50, 146, 36, GA.q[0] ? "NEW SEARCH" : "SEARCH", BLUE_)) { type_in("A name, a maker or a course ID", GA.q, 30, KB_TEXT, TY_SEARCH); return; }
  if (GA.loading) { ui_spinner(gW / 2, y + 220, 20, MINT); } else if (GA.err[0]) para(y + 200, w - 60, 0xffb0a0ff, GA.err); else if (!GA.n) para(y + 200, w - 60, 0xdcd8f0ff, GA.q[0] ? "NOTHING FOUND." : "NO COURSES HERE YET. MAKE ONE IN THE COURSE MAKER!");
  else for (int i = GA.at; i < GA.n && i < GA.at + 5; i++) {
    int n = snprintf(b, sizeof b, "BY %s - %d PLAYS - %d%% CLEARED", gal[i].by, gal[i].p, gal[i].p ? (int)(100.0 * (gal[i].c < gal[i].p ? gal[i].c : gal[i].p) / gal[i].p + .5) : 0);
    if (gal[i].best) snprintf(b + n, sizeof b - n, " - BEST %s", time_s(gal[i].best));
    if (i == GA.at) ui_first();
    if (row(x + 18, y + 96 + (i - GA.at) * 55, w - 36, 50, chip(gal[i].t), gal[i].n, b, true)) { course_open(gal[i].id); return; }
  }
  const float cw = (w - 56) / 3; const bool up = GA.at > 0 || GA.o > 0, dn = GA.at + 5 < GA.n || GA.more;
  if (up && !GA.loading && btn(x + 28 + cw, y + h - 56, cw, 40, "NEWER" + 0, BLUE_)) { if (GA.at > 0) GA.at -= 5; else { GA.o = GA.o > 40 ? GA.o - 40 : 0; gal_load(); } }
  if (dn && !GA.loading && btn(x + 38 + cw * 2, y + h - 56, cw, 40, "MORE", BLUE_)) { if (GA.at + 5 < GA.n) GA.at += 5; else { GA.o += 40; gal_load(); } }
  if (btn(x + 18, y + h - 56, cw, 40, "BACK", BLUE_) || backed()) { if (GA.q[0]) { GA.q[0] = 0; GA.o = 0; gal_load(); } else { GA.seq++; ui = U_HUB; } }
}
static void detail(void) {
  float x, y; const float w = gW > 700 ? 640 : 588, h = 430; char b[140], me[24]; panel(w, h, &x, &y); heading(y + 30, w - 40, cur.n); low(me, sizeof me, save.name);
  snprintf(b, sizeof b, "BY %s - %s", cur.by, sr_world[cur.t].name); text_fit(FY, 11.5f, gW / 2, y + 60, w - 40, AC, 0xdcd8f0ff, b);
  snprintf(b, sizeof b, "%d PLAYS - %d%% CLEARED - ID %s", cur.p, cur.p ? (int)(100.0 * (cur.c < cur.p ? cur.c : cur.p) / cur.p + .5) : 0, cur.id); text_fit(FY, 11.5f, gW / 2, y + 80, w - 40, AC, 0xdcd8f0ff, b);
  text(FY, 12, x + 18, y + 108, AL, MINT, "BEST TIMES"); times(x + 18, y + 122, w - 36);
  ui_first(); if (btn(x + 18, y + 264, w - 36, 48, "PLAY", GREEN_)) { net_ask("POST", "/sp/play", false, json_pack("{s:s}", "id", cur.id), NULL, 0); course_play(); return; }
  const bool own = signed_in() && !strcmp(me, cur.by);
  if (own && btn(x + 18, y + 322, w - 36, 36, "DELETE COURSE", RED_)) { ui = U_GDEL; return; }
  if (btn(x + 18, y + h - 58, w - 36, 40, "BACK", BLUE_) || backed()) { ui = U_GAL; gal_load(); }
}
static void cleared(void) {
  float x, y; const float w = gW > 700 ? 640 : 588, h = 424; char b[80]; panel(w, h, &x, &y); heading(y + 30, w - 40, "COURSE CLEAR!");
  snprintf(b, sizeof b, "%s BY %s", course_name, course_by); text_fit(FY, 11.5f, gW / 2, y + 58, w - 40, AC, 0xdcd8f0ff, b); text(FX, 24, gW / 2, y + 90, AC, LIME, time_s(done_.ms)); text_fit(FY, 11.5f, gW / 2, y + 122, w - 40, AC, 0xdcd8f0ff, done_.say);
  if (cur.ntop) { text(FY, 12, x + 18, y + 150, AL, MINT, "BEST TIMES"); times(x + 18, y + 164, w - 36); }
  bool a; ui_first(); if (side_by(x + 18, y + h - 74, w - 36, "PLAY AGAIN", "GALLERY", GREEN_, BLUE_, &a)) { if (a) course_play(); else { ui = U_GAL; gal_load(); } } else if (backed()) { ui = U_GAL; gal_load(); }
}
static void tools(void) {
  const int per = 7; const float cw = gW > 700 ? 104 : 82, w = per * cw + 32, h = 404; float x, y; panel(w, h, &x, &y); heading(y + 28, w - 40, "BUILD WITH");
  for (int i = 0; i < 28; i++) {
    const float cx = x + 16 + i % per * cw, cy = y + 52 + i / per * 72; float g = 0;
    if (i == ed_tool) ui_first();
    if (ui_hot(cx + 2, cy + 2, cw - 4, 68, &g, NULL)) { pick_tool(i); ui = U_NONE; snd("pick"); }
    rect(cx + 2, cy + 2, cw - 4, 68, g > .5f ? YEL : NIGHT); rect(cx + 5, cy + 5, cw - 10, 62, i == ed_tool ? MINT : 0x2e2750ff); gfx_push(cx + cw / 2 - 16, cy + 11, 2, 1); icon(i, 0, 0); gfx_pop();
    text_fit(FY, 9.5f, cx + cw / 2, cy + 56, cw - 14, AC, i == ed_tool ? NIGHT : FULL, TOOL[i].n);
  }
  if (btn(x + 18, y + h - 54, w - 36, 38, "BACK", BLUE_) || backed()) ui = U_NONE;
}
static void panels(void) {
  char b[140]; int k;
  switch (ui) {
    case U_HUB: hub(); break; case U_HOW: how(); break; case U_COOP: coop(); break; case U_ROOM: room(); break; case U_MAKER: maker(); break; case U_GAL: gallery(); break; case U_COURSE: detail(); break; case U_DONE: cleared(); break; case U_TOOLS: tools(); break;
    case U_MDEL: { char n[40]; const u8 *p = crs_at(crs_del) + 2; low(n, sizeof n, p[0] ? (const char *)p : "UNTITLED"); snprintf(b, sizeof b, "Delete \"%s\" from this Wii? This can't be undone.", n); k = ask("DELETE?", b, "DELETE", "CANCEL", RED_); if (k == 1) { course_drop(crs_del); courses_write(); } if (k) ui = U_MAKER; break; }
    case U_UP: snprintf(b, sizeof b, "Upload \"%s\" to the course gallery? Everyone will be able to play it.", ed.name); k = ask("UPLOAD", b, "UPLOAD", "CANCEL", GREEN_); if (k == 1) { wait_("UPLOADING..."); ed_save(); net_ask("POST", "/sp/upload", true, json_pack("{s:s,s:o}", "n", ed.name, "d", course_out(&ed)), up_got, 0); } else if (k) ui = U_NONE; break;
    case U_GDEL: snprintf(b, sizeof b, "This removes \"%s\" and its times from the gallery for everyone. It can't be undone.", cur.n); k = ask("DELETE COURSE?", b, "DELETE", "CANCEL", RED_); if (k == 1) { wait_("DELETING..."); net_ask("POST", "/sp/del", true, json_pack("{s:s}", "id", cur.id), del_got, 0); } else if (k) ui = U_COURSE; break;
    case U_SAY: if (ask(note.title, note.text, "OK", NULL, BLUE_)) { ui = note.back; if (ui == U_GAL) gal_load(); } break;
    case U_WAIT: { float x, y; panel(420, 180, &x, &y); heading(y + 50, 380, note.title); ui_spinner(gW / 2, y + 112, 18, MINT); if (N.ch && !N.tracked && backed()) { leave_room(); ui = U_COOP; } break; }
  }
}

// ---------- the game's own screens, in its own pixels ----------
static bool hot(float x, float y, float w, float h, bool *on) { float g = 0; const bool hit = ui_hot(x * 2, y * 2, w * 2, h * 2, &g, NULL); *on = g > .5f; return hit; }
static bool item(const char *s, float y, bool first) {             // one line of a menu
  bool on; if (first) ui_first();
  const bool hit = hot(W / 2 - 80, y - 5, 160, 15, &on); char b[40]; snprintf(b, sizeof b, on ? "> %s <" : "%s", s); txt(b, W / 2, y, on ? YEL : FULL, 1, AC);
  if (hit) snd("pick");
  return hit;
}
static int pads_on(int *o) { int n = 0; for (int i = 0; i < 4; i++) if (pads[i].on) { if (o) o[n] = i; n++; } return n; }
static const char *keys_line(void) { return sides ? "+ PAD MOVES  2 JUMPS  1 RUNS AND FIRES" : "A JUMPS  B RUNS AND FIRES"; }
static void title(void) {
  const int gy = H - 32, sc = W > 380 ? 7 : 5, ty = 34;
  sky(0); behind(0, frame_ * .6f);
  for (int x = -(frame_ * 6 / 5 % 32), i = 0; x < W; x += 16, i++) { tile(i & 1, x, gy); tile(2 + (i & 1), x, gy + 16); }
  const int px = W * .36f, f = (int[]){1, 0, 2, 0}[(frame_ >> 3) & 3];
  hero_at(px, gy - 24, 0, false, true, f, false, false); cell(S_BLOB + (frame_ >> 3 & 1), px + 70 + floorf(sinf(frame_ % 31416 * .02f) * 6 + .5f), gy - 16, true, false);
  if (ui) return;
  spr(&t_logo, (W - t_logo.w / 2) / 2, ty - 2, 0, 0, t_logo.w / 2, 40, false, false);
  txt("15 WORLDS - BUILD COURSES - PLAY ONLINE", W / 2, ty + sc * 5 + 10, FULL, 1, AC);
  const int n = pads_on(NULL); float y = n > 1 ? 104 : 112; char b[30];
  if (people_here > n) people_here = n > 1 ? n : 1;
  if (item("PLAY", y, true)) { pads_on(who); go(F_MAPSEL); }
  y += 16;
  if (n > 1) { snprintf(b, sizeof b, people_here > 1 ? "%d PLAYERS, TOGETHER" : "1 PLAYER", people_here); if (item(b, y, false)) people_here = people_here % n + 1; y += 16; }
  if (item("ONLINE", y, false)) ui = U_HUB;
  if (item("CONTROLS", y + 16, false)) ui = U_HOW;
  if (item("EXIT", y + 32, false) || (any.down & (B_B | B_HOME) && !fade.next)) { keep(); leave(); return; }
  txt(keys_line(), W / 2, H - 22, FULL, 1, AC);
}
static void node(int i, int *x, int *y) { *x = (int)floorf(W * (.17f + i * .22f) + .5f); *y = (int)floorf(H * .6f + sinf(i * 1.9f + 1) * H * .07f + .5f); }
static void disc(int cx, int cy, int r, Col ring_, Col in) {
  static Quad p[64]; int n = 0;
  for (int k = 0; k < 3; k++) { const float q = k == 0 ? r + 1 : k == 1 ? r : r - 2.01f; for (int y = -r - 1; y <= r + 1; y++) { if (fabsf(y) > q) continue; const int w = (int)floorf(sqrtf(q * q - y * y)); p[n++] = (Quad){cx - w, cy + y, w * 2 + 1, 1, 0, 0, 0, 0, k == 0 ? OL : k == 1 ? ring_ : in}; } }
  tex_pieces(NULL, p, n);
}
static void map_go(int to) { if (to != sel) { sel = to; snd("pick"); sprout_music(sel >> 2); } }
static void map(void) {
#ifdef TRACE
  if (any.held & B_1 && any.down & B_MINUS) { K.u = 60; G.power = 2; }
#endif
  static bool pushed[4];
  const int wi = sel >> 2, li = sel & 3, most = K.u < SR_NL - 1 ? K.u : SR_NL - 1; const SrWorld *B = &sr_world[wi];
  int x, y, x2, y2, over = -1; bool on, ok = false, ir = false;
  sky(wi); behind(wi, frame_ * .25f); ambient(wi, frame_ * .25f);
  rect(0, 0, W, 40, 0x0d0b1659); txtf(W / 2, 12, YEL, 2, AC, "WORLD %d", wi + 1); txt(B->name, W / 2, 27, FULL, 1, AC);
  for (int i = 0; i < 3; i++) { node(i, &x, &y); node(i + 1, &x2, &y2); for (int k = 0; k <= 20; k += 2) { const float t = k / 20.0f, px = floorf(x + (x2 - x) * t + .5f), py = floorf(y + (y2 - y) * t + .5f); rect(px - 1, py - 1, 4, 4, OL); rect(px, py, 2, 2, wi * 4 + i < K.u ? YEL : 0xe8e0d0ff); } }
  for (int i = 0; i < 4; i++) {
    const int id = wi * 4 + i, r = i == 3 ? 9 : 7; const bool done = id < K.u, open = id <= K.u;
    node(i, &x, &y);
    if (open) { if (hot(x - 20, y - 22, 40, 40, &on)) { over = id; } }
    disc(x, y, r, !open ? 0x6a6a7aff : done ? 0xc77a12ff : 0xa8b0c8ff, !open ? 0x6a6a7aff : done ? 0xffd23fff : FULL);
    if (i == 3) { rect(x - 4, y - 4, 9, 8, OL); rect(x - 3, y - 3, 7, 6, open ? B->bosscol[0] : 0x8a8a9aff); rect(x - 3, y - 5, 1, 2, OL); rect(x, y - 5, 1, 2, OL); rect(x + 3, y - 5, 1, 2, OL); rect(x - 1, y, 3, 3, OL); }
    else { static const char *const D[3] = {"010110010010111", "111001111100111", "110001010001110"}; for (int k = 0; k < 15; k++) if (D[i][k] == '1') rect(x + k % 3 - 1, y - 2 + k / 3, 1, 1, open ? OL : 0x3a3a4aff); }
    if (!open) rect(x - 2, y - 1, 5, 4, OL);
    if (id == sel) { const bool big = G.power; for (int q = people_here; q--;) hero_at(x - 8 + q * 7 - (people_here - 1) * 3, y - r - (big ? 24 : 16) - floorf(fabsf(sinf(frame_ % 31416 * .08f + q)) * 3 + .5f), q, G.power == 2, big, 0, false, false); if (frame_ >> 4 & 1) { rect(x - r - 4, y, 2, 1, FULL); rect(x + r + 3, y, 2, 1, FULL); } }
  }
  txtf(W / 2, H * .8f, FULL, 1, AC, "%d-%d  %s", wi + 1, li + 1, B->levels[li]); if (sel >= K.u) txt("NEW!", W / 2, H * .8f + 9, YEL, 1, AC);
  bit(B_LIFEICON, 13, H - 25); txtf(23, H - 23, FULL, 1, AL, "\xc3\x97%d", G.lives); bit(B_GEMICON, 47, H - 25); txtf(56, H - 23, 0xbff4ffff, 1, AL, "\xc3\x97%02d", G.gems);
  for (int i = 0; i < 4; i++) ir |= pads[i].ir;
  if (ir) for (int d = -1; d <= 1; d += 2) { const int to = (wi + d) * 4; if (to < 0 || to > most) continue; const float ax = d < 0 ? 24 : W - 24; const bool h = hot(ax - 14, 92, 28, 28, &on); txt(d < 0 ? "<" : ">", ax + 1, 99, on ? YEL : FULL, 3, AC); if (h) { map_go(to); return; } }
  txt(sides ? "2 PLAYS  B GOES BACK" : "A PLAYS  B GOES BACK", W - 13, H - 23, CREAM, 1, AR);
  for (int i = 0; i < 4; i++) {
    const Pad *p = &pads[i]; u32 d = p->repeat;
    if (!p->on) continue;
    const bool far = fabsf(p->sx) > .6f || fabsf(p->sy) > .6f; if (far && !pushed[i]) d |= fabsf(p->sx) > fabsf(p->sy) ? p->sx < 0 ? B_LEFT : B_RIGHT : p->sy < 0 ? B_UP : B_DOWN;
    pushed[i] = far;
    if (d & B_LEFT && sel > 0) map_go(sel - 1);
    if (d & B_RIGHT && sel < most) map_go(sel + 1);
    if (d & B_UP && sel >= 4) map_go(sel - 4);
    if (d & B_DOWN && sel < most) map_go(sel + 4 < most ? sel + 4 : most);
    if (over < 0 && p->down & (B_A | (p->side || !p->remote ? B_2 : 0))) ok = true;
  }
  if (over >= 0) { if (over == sel) ok = true; else map_go(over); }
  if (fade.next) return;
  if (ok || any.down & B_PLUS) { snd("pick"); G.mode = SR_STORY; G.wi = sel >> 2; G.li = sel & 3; go(F_START); }
  else if (any.down & (B_B | B_HOME)) { snd("pick"); go(F_TITLE); }
}
static void pause_(void) {
  static const char *const I[4][4] = {{"RESUME", "QUIT TO MAP"}, {"RESUME", "BACK TO EDITOR"}, {"RESUME", "RESTART", "QUIT TO GALLERY"}, {"RESUME", "LEAVE ROOM"}};
  int hit = -1;
  rect(0, 0, W, H, 0x0d0b1699); txt("PAUSED", W / 2, H * .3f, YEL, 3, AC);
  for (int i = 0; i < 4 && I[G.mode][i]; i++) if (item(I[G.mode][i], H * .5f + i * 18, i == 0)) hit = i;
  txt(keys_line(), W / 2, H - 34, FULL, 1, AC);
  if (any.down & (B_PLUS | B_B | B_HOME)) hit = 0;
  if (hit < 0) return;
  if (hit == 0) { st = PLAY; fresh(); return; }
  if (G.mode == SR_STORY) { G.power = P.power; keep(); go(F_MAP); }
  else if (G.mode == SR_TEST) ed_open();
  else if (G.mode == SR_COURSE && hit == 1) { G.run_t = 0; G.power = 0; go(F_START); }
  else if (G.mode == SR_COURSE) { G.mode = SR_STORY; G.power = K.power; st = TITLE; st_t = 0; sprout_music(0); ui = U_GAL; gal_load(); }
  else { leave_room(); st = TITLE; st_t = 0; sprout_music(0); ui = U_COOP; }
}
static void ending(void) {
  static const char *const C[14] = {"YOU DID IT!", "", "ALL 15 WORLDS ARE SAFE", "AND EVERY BOSS IS BEATEN.", "", "NOW TRY THE COURSE MAKER", "AND THE GALLERY UNDER ONLINE!", "", "THANKS FOR PLAYING", "SPROUTLING", "", "FINAL SCORE", "#", "PRESS TO RETURN"};
  ui = U_SAY; title(); ui = U_NONE;                                // only the meadow
  rect(0, 0, W, H, 0x0d0b1673);
  for (int i = 0; i < 14; i++) { const float y = floorf(H - st_t * .45f + .5f) + i * 14; if (y < -10 || y > H + 10) continue; if (C[i][0] == '#') txtf(W / 2, y, 0x7af0d0ff, 2, AC, "%07d", G.score); else txt(C[i], W / 2, y, i == 0 || i == 9 ? YEL : FULL, i == 0 ? 2 : 1, AC); }
  if (st_t > 200 && !fade.next && any.down & (B_A | B_2 | B_PLUS)) go(F_TITLE);
}
static void typed(void) {
  char b[204]; const int k = kb_frame(b);
  if (!k) return;
  typing = false; ui_refocus();
  if (k < 0) return;
  if (typing_for == TY_ROOM) { char c[6]; int n = 0; for (const char *s = b; *s && n < 5; s++) { const char q = *s >= 'a' && *s <= 'z' ? *s - 32 : *s; if (q >= 'A' && q <= 'Z') c[n++] = q; } c[n] = 0; if (n == 5) room_open(c, false); else tell_user("ROOM CODE", "A room code is five letters.", U_COOP); return; }
  if (typing_for == TY_SEARCH) { int n = 0; bool id = true; for (const char *s = b; *s && n < 30; s++) { const char q = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s; id &= (q >= 'a' && q <= 'z') || (q >= '0' && q <= '9'); GA.q[n++] = q; } GA.q[n] = 0; GA.o = 0; if (n == 6 && id) { char q[8]; strcpy(q, GA.q); course_open(q); } else gal_load(); return; }
  int n = 0; char *o = ed.name; memset(ed.name, 0, sizeof ed.name);
  for (const char *s = b; *s && n < 30; s++) if (*s >= ' ' && *s < 127 && !(*s == ' ' && (!n || o[n - 1] == ' '))) o[n++] = *s;
  while (n && o[n - 1] == ' ') o[--n] = 0;
  if (!n) return;
  if (typing_for == TY_NAMEUP) ui = U_UP; else ed_save();
}
static void screens(void) {
  const int was = ui;                                              // what this frame's buttons open waits for the next one
  if (typing) { typed(); return; }
  if (st == EDIT) { ed_frame(); if (was) panels(); return; }
  gfx_push(0, 0, 2, 1);
  rect(0, 0, W + 1, H, NIGHT);
  switch (st) {
    case TITLE: title(); break;
    case MAP: map(); break;
    case INTRO:
      txtf(W / 2, H * .32f, YEL, 2, AC, "WORLD %d-%d", G.wi + 1, G.li + 1); txt(sr_world[G.wi].levels[G.li], W / 2, H * .32f + 16, FULL, 1, AC);
      if (COOP) txtf(W / 2, H * .55f, 0x7af0d0ff, 1, AC, "CO-OP - %d PLAYER%s", N.n, N.n > 1 ? "S" : "");
      else { const bool big = G.power; world(G.wi); for (int i = 0; i < sr_n; i++) hero_at(W / 2 - 22 - i * 18, floorf(H * .55f) - (big ? 24 : 16) + 8, i, G.power == 2, big, 0, false, false); txtf(W / 2 + 2, H * .55f, FULL, 1, AL, "\xc3\x97  %d", G.lives); }
      if (st_t > 30 && !fade.next && any.down & (B_A | B_2 | B_PLUS)) { st = PLAY; fresh(); sprout_music(G.wi); }
      break;
    case PLAY: {
#ifdef TRACE
      if (any.held & B_1 && any.down & B_MINUS) { P.x += L.arena >= 0 ? (L.arena + 3) * T - P.x : L.has_goal && P.x + 700 > L.gx ? L.gx - P.x - 20 : 700; P.y = 20; P.vy = 0; P.inv = 9999; sr_set_power(0, 2, false); }
      if (any.held & B_1 && any.down & B_PLUS) { sr_state = SR_CLEARED; L.end_t = L.t; any.down &= ~B_PLUS; }
#endif
      level_draw();
      bool lost = !pads_on(NULL); if (sr_n > 1) for (int i = 0; i < sr_n; i++) lost |= !pads[who[i]].on;
      if (any.down & (B_PLUS | B_HOME) || (lost && G.mode != SR_COOP)) { st = PAUSE; snd("pause"); }
      break; }
    case PAUSE: level_draw(); pause_(); break;
    case CLEAR:
      level_draw();
      if (G.mode == SR_TEST || G.mode == SR_COURSE) { if (st_t > 20) { txt("COURSE CLEAR!", W / 2, H * .32f, YEL, 2, AC); txt(time_s(run_ms()), W / 2, H * .32f + 18, LIME, 2, AC); } }
      else if (st_t > 40) { txt(G.li == 3 ? "WORLD CLEAR!" : "LEVEL CLEAR!", W / 2, H * .32f, YEL, 2, AC); txt("TIME BONUS", W / 2, H * .32f + 18, FULL, 1, AC); }
      break;
    case GAMEOVER:
      txt("GAME OVER", W / 2, H * .38f, 0xff6a6aff, 3, AC); txtf(W / 2, H * .38f + 24, FULL, 1, AC, "SCORE %07d", G.score); if (st_t > 90 && frame_ >> 5 & 1) txt("PRESS TO CONTINUE", W / 2, H * .7f, YEL, 1, AC);
      if (st_t > 90 && !fade.next && any.down & (B_A | B_2 | B_PLUS)) { G.lives = 5; G.score = G.gems = G.power = 0; memset(G.more, 0, sizeof G.more); keep(); go(F_MAPSEL); }
      break;
    case ENDING: ending(); break;
  }
  dither();
  gfx_pop();
  if (was) panels();
}
