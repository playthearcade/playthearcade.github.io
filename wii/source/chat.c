// The Global chat: the same room as the website's. Anyone can read it; writing takes an Arcade account.
#include "shop.h"
#include "account.h"
#include "audio.h"
#include "net.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define KEEP 150
typedef struct { char id[12], n[24], *t; bool mine; float h; } Line;
static Line log_[KEEP];
static int n, people;
static Chan *ch;
static float pos;                        // how far up from the newest
static char note[100];
static u32 note_until;
static bool live, gone;
static int refused;

static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }

// what the Wii's font has: emoji and other alphabets are left out
static char *readable(const char *s) {
  char *o = malloc(strlen(s) * 3 + 1), *w = o;
  while (*s) {
    u8 c = *s;
    if (c >= 32 && c < 127) { *w++ = *s++; continue; }
    int k = c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 1, i = 1;
    while (i < k && (s[i] & 0xc0) == 0x80) i++;
    static const char *const ok[] = {"’", "‘", "“", "”", "–", "—", "…", "×", "•", "·", "é"};
    bool have = false;
    for (unsigned j = 0; j < sizeof ok / sizeof *ok; j++) if (i == (int)strlen(ok[j]) && !memcmp(s, ok[j], i)) have = true;
    if (have) { memcpy(w, s, i); w += i; }
    s += i;
    if (!have && w > o && w[-1] == ' ') while (*s == ' ') s++;      // no double gap where it was
  }
  *w = 0;
  if (w == o) { free(o); return strdup("(emoji)"); }
  return o;
}
static float width(void) { return gW - 150; }
static void add(json_t *m) {
  if (n == KEEP) { free(log_[0].t); memmove(log_, log_ + 1, sizeof *log_ * --n); }
  Line *l = &log_[n++];
  char *name = readable(str(m, "n"));
  snprintf(l->id, sizeof l->id, "%s", str(m, "id"));
  snprintf(l->n, sizeof l->n, "%s", name);
  free(name);
  l->t = readable(str(m, "t"));
  l->mine = signed_in() && json_number_value(json_object_get(m, "a")) != 0 && !strcmp(str(m, "n"), save.name);
  l->h = 22 * text_lines(FS, 17, width(), l->t) + 32;
  if (pos > 0) pos += l->h;               // reading further up: stay there
}
static void clear(void) { for (int i = 0; i < n; i++) free(log_[i].t); n = 0; pos = 0; }
static void say(const char *s) { snprintf(note, sizeof note, "%s", s); note_until = gFrame + 300; }
static void leave(void) { chan_close(ch); ch = NULL; live = gone = false; }

static void listen(void) {
  json_t *m;
  if (!ch) { ch = chan_open_chat(save.token); live = gone = false; refused = 0; }
  while ((m = chan_recv(ch))) {
    const char *t = str(m, "t");
    if (!strcmp(t, "hello")) {
      size_t i; json_t *x;
      clear(); live = true;
      json_array_foreach(json_object_get(m, "log"), i, x) add(x);
      people = json_array_size(json_object_get(m, "who"));
    } else if (!strcmp(t, "msg")) { add(json_object_get(m, "m")); if (!log_[n - 1].mine) sfx(S_TICK); }
    else if (!strcmp(t, "who")) people = json_array_size(json_object_get(m, "who"));
    else if (!strcmp(t, "del")) {
      for (int i = 0; i < n; i++) if (!strcmp(log_[i].id, str(m, "id"))) { free(log_[i].t); memmove(log_ + i, log_ + i + 1, sizeof *log_ * (--n - i)); break; }
    } else if (!strcmp(t, "banned")) say("Links and that word aren't allowed in the chat.");
    else if (!strcmp(t, "slow")) say("Slow down a little.");
    else if (!strcmp(t, "guest")) say("Sign in again to chat.");
    json_decref(m);
  }
  if (!gone && chan_state(ch) == CH_LOST) { gone = true; live = false; refused = chan_http(ch); }
}

void chat_scene(void) {
  static bool typing;
  listen();
  if (typing) {
    char s[204];
    int k = kb_frame(s);
    if (k) typing = false;
    if (k == 1) {
      char id[9];
      rand_id(id, 8);
      if (live) chan_send(ch, json_pack("{s:s,s:s,s:s}", "t", "say", "text", s, "k", id)); else say("Not sent. You're not connected.");
      pos = 0;
    }
    return;
  }
  ui_background();
  ui_header("Global chat");
  if (live) textf(FS, 17, gW - 44, 45, AR, INK2, people == 1 ? "Only you here" : "%d in the chat", people);
  float x = 40, y0 = 84, y1 = 380, w = gW - 80, total = 16;
  ui_panel(x, y0, w, y1 - y0, 14);
  for (int i = 0; i < n; i++) total += log_[i].h;
  float max = total - (y1 - y0) + 8;
  if (max < 0) max = 0;
  if (pos > max) pos = max;
  gfx_clip(y0 + 4, y1 - 4);
  float y = max > 0 ? y1 - 8 + pos : y0 + total;
  for (int i = n - 1; i >= 0; i--) {
    y -= log_[i].h;
    if (y > y1 || y + log_[i].h < y0) continue;
    text(FM, 15, x + 20, y + 12, AL, log_[i].mine ? 0x1d9fceff : INK2, log_[i].n);
    text_wrap(FS, 17, x + 20, y + 32, width(), 22, 20, INK, log_[i].t);
  }
  gfx_clip(0, GH);
  if (gone) {
    text_wrap(FS, 18, x + 60, 190, w - 120, 25, 4, INK, refused == 403 ? "The Arcade's server isn't letting Wiis in yet. It needs its small Wii update first."
              : net_state() == NET_FAILED ? "This Wii isn't connected to the Internet. Check Wii Settings > Internet." : "The chat got disconnected.");
    if (ui_button(gW / 2 - 90, 290, 180, 42, "Try again", BT_WHITE)) leave();
  } else if (!live) { ui_spinner(gW / 2, 215, 26, SKY); text(FM, 18, gW / 2, 270, AC, INK2, "Connecting…"); }
  else if (!n) text(FS, 18, gW / 2, 230, AC, INK2, "Nobody has said anything yet.");
  else if (max > 0) {
    float g;
    for (int i = 0; i < 2; i++) {
      float ax = x + w - 26, ay = i ? y1 - 30 : y0 + 30;
      ui_round(ax, ay, 17, &g);
      if (i) tri(ax - 7, ay - 4, ax + 7, ay - 4, ax, ay + 6, lerpc(0x8b959bff, SKY, g)); else tri(ax - 7, ay + 4, ax + 7, ay + 4, ax, ay - 6, lerpc(0x8b959bff, SKY, g));
      int m = ui_over(ax - 17, ay - 17, 34, 34);
      for (int k = 0; k < 4; k++) if (m >> k & 1 && pads[k].held & B_A) pos += i ? -8 : 8;
    }
    for (int k = 0; k < 4; k++) if (pads[k].ir) pos += pads[k].held & B_UP ? 8 : pads[k].held & B_DOWN ? -8 : 0;
    if (any.repeat & B_MINUS) pos += 150;
    if (any.repeat & B_PLUS) pos -= 150;
    if (pos < 0) pos = 0;
    if (pos > max) pos = max;
  }
  if (gFrame < note_until) {
    float tw = text_w(FM, 17, note) + 40;
    ui_panel(gW / 2 - tw / 2, 336, tw, 36, 18);
    text(FM, 17, gW / 2, 354, AC, INK, note);
  }
  ui_footer();
  if (ui_button(gW / 2 - 254, 414, 236, 48, "Back", BT_WHITE) || any.down & B_B) { sfx(S_BACK); leave(); scene_go(shop_home); }
  if (!signed_in()) { if (ui_button(gW / 2 + 18, 414, 236, 48, "Sign in to chat", BT_WHITE)) { leave(); account_scene_from(chat_scene); } }
  else if (ui_button(gW / 2 + 18, 414, 236, 48, "Write", live ? BT_WHITE : BT_OFF)) { typing = true; kb_open("Say something to everyone", "", 200, KB_TEXT); }
}
