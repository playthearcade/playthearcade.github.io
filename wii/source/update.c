#include "update.h"
#include "audio.h"
#include "net.h"
#include "save.h"
#include "ui.h"
#include <fat.h>
#include <sdcard/wiisd_io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "mbedtls/sha256.h"

#ifndef UPDATE_HOST
#define UPDATE_HOST "raw.githubusercontent.com"
#define UPDATE_PORT 443
#define UPDATE_PATH "/playthearcade/playthearcade.github.io/main/wii/release/"
#endif
#ifndef APP_VERSION
#define APP_VERSION 1
#endif
#ifndef APP_BUILD
#define APP_BUILD 0
#endif
#define TEXT_(v) #v
#define TEXT(v) TEXT_(v)
const char app_version[] = "Version " TEXT(APP_VERSION) ", build " TEXT(APP_BUILD);          // dist.sh looks for this

typedef enum { U_IDLE, U_LOOKING, U_NEWEST, U_FOUND, U_LATER, U_LOADING, U_SAVED, U_FAILED } State;
static volatile State st;
static volatile bool quit, busy;
static volatile int got, size;
static bool tell;                             // the player asked, so show even "nothing new"
static int version;
static char file[40], sha[65], notes[200], why[140];

typedef struct { char b[4096]; int n; } Small;
static bool small(void *a, const char *b, int n) { Small *s = a; if (s->n + n >= (int)sizeof s->b) return false; memcpy(s->b + s->n, b, n); s->n += n; s->b[s->n] = 0; return true; }
static bool up(void) {
  for (int i = 0; i < 400 && net_state() == NET_STARTING; i++) usleep(50000);
  return net_state() == NET_UP;
}
static void fail(const char *s) { snprintf(why, sizeof why, "%s", s); st = U_FAILED; }

static void look_up(void *arg) {
  Small *s = calloc(1, sizeof *s);
  int code = up() ? http_get(UPDATE_HOST, UPDATE_PORT, UPDATE_PATH "version.json", small, s) : 0;
  json_t *j = code == 200 ? json_loads(s->b, 0, NULL) : NULL, *f = json_object_get(j, gIsChannel ? "wad" : "dol");
  const char *name = json_string_value(json_object_get(f, "file")), *h = json_string_value(json_object_get(f, "sha256")), *n = json_string_value(json_object_get(j, "notes"));
  version = json_integer_value(json_object_get(j, "version"));
  size = json_integer_value(json_object_get(f, "size"));
  free(s);
  if (version > APP_VERSION && name && !strpbrk(name, "/\\: ") && strlen(name) < sizeof file && h && strlen(h) == 64 && size > 100000 && size < 40000000) {
    strcpy(file, name); strcpy(sha, h);
    char *r = ui_readable(n ? n : "");
    snprintf(notes, sizeof notes, "%s", r);
    free(r);
    st = U_FOUND;
  } else if (j || code == 404) st = U_NEWEST;
  else fail("Couldn't check for updates. Check your Internet and try again.");
  json_decref(j);
  busy = false;
}
void update_check(bool asked) {
  if (asked) tell = true;
  if (busy || st == U_FOUND || st == U_LOADING) return;
  if (st == U_LATER && asked) { st = U_FOUND; return; }
  busy = true; st = U_LOOKING;
  net_begin();
  job(look_up, NULL);
}

typedef struct { FILE *f; mbedtls_sha256_context h; } Out;
static bool chunk(void *a, const char *b, int n) {
  Out *o = a;
  if (quit || got + n > size || (int)fwrite(b, 1, n, o->f) != n) return false;
  mbedtls_sha256_update_ret(&o->h, (const u8 *)b, n);
  got += n;
  return true;
}
static bool fetch(void) {
  bool ok = false;
  const char *dir = gIsChannel ? "sd:/wad" : "/apps/the-arcade", *to = gIsChannel ? "sd:/wad/the-arcade.wad" : "/apps/the-arcade/boot.dol";
  const char *part = gIsChannel ? "sd:/wad/the-arcade.new" : "/apps/the-arcade/boot.new", *old = gIsChannel ? "sd:/wad/the-arcade.old" : "/apps/the-arcade/boot.old";
  Out o;
  char path[200], hex[65];
  u8 d[32];
  mkdir(gIsChannel ? "sd:/wad" : "/apps", 0777); mkdir(dir, 0777);
  if (!(o.f = fopen(part, "wb"))) { fail("Couldn't write to the SD card. Is it locked or full?"); return false; }
  mbedtls_sha256_init(&o.h);
  mbedtls_sha256_starts_ret(&o.h, 0);
  snprintf(path, sizeof path, UPDATE_PATH "%s", file);
  int code = up() ? http_get(UPDATE_HOST, UPDATE_PORT, path, chunk, &o) : 0;
  bool wrote = fclose(o.f) == 0;
  mbedtls_sha256_finish_ret(&o.h, d);
  for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", d[i]);
  // the version that's there is only replaced by a whole, correct download
  if (!quit && code == 200 && wrote && got == size && !strcasecmp(hex, sha)) {
    remove(old);
    rename(to, old);
    if (rename(part, to) == 0) { remove(old); ok = true; } else { rename(old, to); fail("Couldn't write to the SD card. Is it locked or full?"); }
  } else {
    remove(part);
    fail(code == 200 && got < size && !quit ? "The download stopped. Check your Internet and the room on the SD card, and try again." : "The update didn't arrive in one piece. Try again in a few minutes.");
  }
  return ok;
}
static void load(void *arg) {
  // a channel only uses the SD card for this, and lets go of it again, so it can be taken out; the Homebrew Channel's
  // version already has it open
  if (gIsChannel && !fatMountSimple("sd", &__io_wiisd)) fail("There's no SD card in the Wii. Put one in and try again.");
  else {
    bool ok = fetch();
    if (gIsChannel) fatUnmount("sd");
    if (ok) st = U_SAVED;
  }
  busy = false;
}

bool update_showing(void) { return st == U_FOUND || st == U_LOADING || st == U_SAVED || ((st == U_NEWEST || st == U_FAILED || st == U_LOOKING) && tell); }
void update_window(void) {
  char b[320];
  if (!update_showing()) return;
  if (st == U_FOUND) {
    snprintf(b, sizeof b, "Version %d is out. %s", version, notes);
    int k = ui_dialog("Update available", b, "Download", "Later", NULL);
    if (k == 0) { got = 0; tell = true; busy = true; st = U_LOADING; job(load, NULL); }
    if (k == 1) { st = U_LATER; tell = false; }
  } else if (st == U_LOADING) {
    ui_dialog("Downloading the update", "", NULL, NULL, NULL);
    float w = 380, x = gW / 2 - w / 2, k = size ? (float)got / size : 0;
    rrect(x, 250, w, 20, 10, LINE, LINE);
    rrect(x + 2, 252, w - 4, 16, 8, look(0xe3e8eaff, 0x1a1a1fff), look(0xf4f6f7ff, 0x1a1a1fff));
    if (k > .04f) rrect(x + 2, 252, (w - 4) * k, 16, 8, look(0x7fdcf7ff, 0xf4f4f5ff), SKY);
    textf(FM, 17, gW / 2, 292, AC, INK2, "%d%%", (int)(k * 100));
  } else if (st == U_LOOKING) { ui_dialog("Checking for updates", "", NULL, NULL, NULL); ui_spinner(gW / 2, GH / 2 + 32, 24, SKY); }
  else if (st == U_SAVED) {
    if (gIsChannel) { if (ui_dialog("Update saved", "It's on your SD card, in the wad folder. Install the-arcade.wad with your WAD manager, like the first time.", "OK", NULL, NULL) == 0) { st = U_IDLE; tell = false; } }
    else { int k = ui_dialog("Update ready", "Start The Arcade again to use the new version.", "Leave now", "Later", NULL); if (k == 0) gQuit = true; if (k == 1) { st = U_IDLE; tell = false; } }
  } else {
    if (st == U_NEWEST) snprintf(b, sizeof b, "You have the newest version (%d).", APP_VERSION);
    else snprintf(b, sizeof b, "%s", why);
    if (ui_dialog(st == U_NEWEST ? "No updates" : "Update", b, "OK", NULL, NULL) == 0) { st = U_IDLE; tell = false; }
  }
}
void update_finish(void) {
  quit = true;
  for (int i = 0; i < 400 && busy && st == U_LOADING; i++) usleep(10000);
}
