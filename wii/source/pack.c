#include "pack.h"
#include "net.h"
#include "save.h"
#include <asndlib.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct { char name[16]; u16 w, h; u32 fmt, at, len; } Item;       // fmt: a TexFmt, or 3 for data, 4 for a sound
static const u8 *want, *have;
static u8 *mem;
static volatile int busy;             // 1 while a thread unpacks, 2 when it has

static void unpack(void *arg) {
  uLongf n = *(const u32 *)want;
  if (uncompress(mem, &n, want + 8, *(const u32 *)(want + 4)) != Z_OK) memset(mem, 0, 32);
  DCFlushRange(mem, n);
  busy = 2;
}
bool pack_use(const void *p) {
  if (busy == 2) { busy = 0; have = want; }
  if (p == have) return true;
  if (busy) return false;
  // nothing may still be drawing with it, or playing it
  GX_DrawDone();
  for (int i = 1; i < 16; i++) ASND_StopVoice(i);
  free(mem);
  have = NULL; want = p;
  mem = memalign(32, (*(const u32 *)want + 63) & ~31);
  if (!mem) return false;
  busy = 1;
  job(unpack, NULL);
  return false;
}
static const Item *find(const char *name, bool sound) {      // a sound may have the same name as a picture
  if (!have || memcmp(mem, "PAK1", 4)) return NULL;
  int n = ((u32 *)mem)[1];
  const Item *it = (const Item *)(mem + 32);
  for (int i = 0; i < n; i++) if ((it[i].fmt == 4) == sound && !strncmp(it[i].name, name, sizeof it->name)) return &it[i];
  return NULL;
}
const void *pack_data(const char *name, int *len) {
  const Item *i = find(name, false);
  if (len) *len = i ? i->len : 0;
  return i ? mem + i->at : NULL;
}
bool pack_tex(Tex *t, const char *name) {
  const Item *i = find(name, false);
  if (!i || i->fmt == 3) return false;
  tex_load(t, mem + i->at, i->w, i->h, i->fmt);
  return true;
}
void pack_sfx(const char *name, int vol) {
  const Item *i = find(name, true);
  if (!i || !save.sound) return;
  s32 v = ASND_GetFirstUnusedVoice();
  if (v > 0) ASND_SetVoice(v, VOICE_MONO_16BIT, 32000, 0, mem + i->at, i->len, vol, vol, NULL);
}
