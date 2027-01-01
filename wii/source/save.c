#include "save.h"
#include "net.h"
#include <fat.h>
#include <malloc.h>
#include <gccore.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <unistd.h>
#include <zlib.h>

Save save;
bool gIsChannel;
static char path[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), dir[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32);
static bool sd;

static void defaults(void) {
  memset(&save, 0, sizeof save);
  save.magic = SAVE_MAGIC; save.size = sizeof save;
  save.music = save.sound = 1; save.level[0] = save.level[1] = 1;
}

void save_load(void) {
  Save *b = memalign(32, 1024);
  s32 got = -1;
  u64 id = 0;
  memset(b, 0, 1024);
  if (ES_GetTitleID(&id) == 0 && id == TITLE_ID) gIsChannel = true;
  if (gIsChannel) {
    ISFS_Initialize();
    if (ES_GetDataDir(id, dir) >= 0) {
      snprintf(path, sizeof path, "%.40s/save.bin", dir);
      s32 fd = ISFS_Open(path, ISFS_OPEN_READ);
      if (fd >= 0) { got = ISFS_Read(fd, b, 1024); ISFS_Close(fd); }
    }
  } else if ((sd = fatInitDefault())) {
    FILE *f = fopen("/apps/the-arcade/save.bin", "rb");
    if (f) { got = fread(b, 1, 1024, f); fclose(f); }
  }
  defaults();
  // an older, shorter save keeps what it has; the rest stays at its default
  if (got >= 8 && b->magic == SAVE_MAGIC && b->size >= 8 && b->size <= sizeof save && (s32)b->size <= got) {
    memcpy(&save, b, b->size);
    save.size = sizeof save;
    save.name[sizeof save.name - 1] = save.token[sizeof save.token - 1] = save.dev[sizeof save.dev - 1] = 0;
  }
  free(b);
  if (strlen(save.dev) < 12) { rand_id(save.dev, 20); save_write(); }
}

// On the Wii's own memory a file is written in /tmp, then moved over the old one in a single step (it can be moved, but not
// renamed), so switching the Wii off halfway leaves one that's good.
static void nand_put(const char *to, const void *b, int n) {
  char tmp[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), at[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32);
  snprintf(at, sizeof at, "%.60s", to); snprintf(tmp, sizeof tmp, "/tmp%.50s", strrchr(to, '/'));
  ISFS_Delete(tmp);
  s32 fd = ISFS_CreateFile(tmp, 0, 3, 3, 0) < 0 ? -1 : ISFS_Open(tmp, ISFS_OPEN_WRITE);
  if (fd >= 0) {
    s32 w = ISFS_Write(fd, b, n);
    if (ISFS_Close(fd) >= 0 && w == n && ISFS_Rename(tmp, at) >= 0) return;
    ISFS_Delete(tmp);
    if (w != n) return;                            // the Wii's memory is full: keep the old one
  }
  fd = ISFS_Open(at, ISFS_OPEN_WRITE);             // no /tmp here: straight into place
  if (fd < 0) { ISFS_CreateFile(at, 0, 3, 3, 0); fd = ISFS_Open(at, ISFS_OPEN_WRITE); }
  if (fd >= 0) { ISFS_Write(fd, b, n); ISFS_Close(fd); }
}
// Writing takes a quarter of a second, so a thread does it while the picture keeps moving.
static void put(const Save *from) {
  u32 n = (sizeof save + 31) & ~31;
  void *b = memalign(32, n);
  memset(b, 0, n);
  memcpy(b, from, sizeof save);
  if (gIsChannel && path[0]) nand_put(path, b, n);
  else if (sd) {
    mkdir("/apps", 0777); mkdir("/apps/the-arcade", 0777);
    FILE *f = fopen("/apps/the-arcade/save.bin", "wb");
    if (f) { fwrite(b, 1, sizeof save, f); fclose(f); }
  }
  free(b);
}
// A game's file: on an SD card it's written whole beside the old one and only then takes its place. In it: how long it is, what's in it, and a checksum of both.
static void file_name(char *to, const char *name, const char *ext) { snprintf(to, ISFS_MAXPATH, "%.40s/%s.%s", gIsChannel ? dir : "/apps/the-arcade", name, ext); }
int file_read(const char *name, void *out, int max) {
  static const char *const ext[2] = {"bin", "new"};
  u8 *b = memalign(32, (max + 8 + 31) & ~31);
  int got = -1;
  for (int k = 0; k < 2 && got < 0; k++) {
    char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32);
    s32 n = -1;
    file_name(p, name, ext[k]);
    if (gIsChannel && path[0]) {
      s32 fd = ISFS_Open(p, ISFS_OPEN_READ);
      if (fd >= 0) { n = ISFS_Read(fd, b, (max + 8 + 31) & ~31); ISFS_Close(fd); }
    } else if (sd) {
      FILE *f = fopen(p, "rb");
      if (f) { n = fread(b, 1, max + 8, f); fclose(f); }
    }
    if (n >= 8) {
      u32 len = *(u32 *)b;                         // the length, the file, its checksum
      if (len <= (u32)max && len + 8 <= (u32)n) { u32 c; memcpy(&c, b + 4 + len, 4); if (c == crc32(0, b, len + 4)) { memcpy(out, b + 4, len); got = len; if (k && !gIsChannel) { char to[ISFS_MAXPATH]; file_name(to, name, "bin"); remove(to); rename(p, to); } } }
    }
  }
  free(b);
  return got;
}
static void file_put(const char *name, const u8 *b, int n) {
  char to[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), tmp[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32);
  file_name(to, name, "bin"); file_name(tmp, name, "new");
  if (gIsChannel && path[0]) nand_put(to, b, n);
  else if (sd) {
    mkdir("/apps", 0777); mkdir("/apps/the-arcade", 0777);
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    bool ok = (int)fwrite(b, 1, n, f) == n;
    if (fclose(f) || !ok) { remove(tmp); return; }
    remove(to);
    rename(tmp, to);
  }
}
static struct { char name[12]; u8 *b; int n; } wait_[24];
static mutex_t wait_mx = LWP_MUTEX_NULL;
static volatile int waiting;
static sem_t wake = LWP_SEM_NULL;
static volatile u32 asked, written;
static void *writer(void *arg) {
  for (;;) {
    LWP_SemWait(wake);
    for (int i = 0; i < 24; i++) {
      LWP_MutexLock(wait_mx);
      u8 *b = wait_[i].b;
      int n = wait_[i].n;
      wait_[i].b = NULL;
      LWP_MutexUnlock(wait_mx);
      if (b) { file_put(wait_[i].name, b, n); free(b); LWP_MutexLock(wait_mx); waiting--; LWP_MutexUnlock(wait_mx); }
    }
    u32 n = asked;
    if (n == written) continue;
    Save now = save;
    put(&now);
    written = n;
  }
  return NULL;
}
static void writer_start(void) {
  static lwp_t t;
  if (wake == LWP_SEM_NULL) { LWP_MutexInit(&wait_mx, false); LWP_SemInit(&wake, 0, 64); LWP_CreateThread(&t, writer, NULL, NULL, 32 * 1024, 30); }
}
void save_write(void) {
  writer_start();
  asked++;
  LWP_SemPost(wake);
}
void file_write(const char *name, const void *from, int n) {
  u32 len = n, c;
  int all = (n + 8 + 31) & ~31, at = -1;
  u8 *b = memalign(32, all), *old;
  if (!b) return;
  memset(b, 0, all);
  memcpy(b, &len, 4); memcpy(b + 4, from, n);
  c = crc32(0, b, n + 4); memcpy(b + 4 + n, &c, 4);
  writer_start();
  LWP_MutexLock(wait_mx);
  for (int i = 0; i < 24 && at < 0; i++) if (!wait_[i].name[0] || !strcmp(wait_[i].name, name)) at = i;      // each name keeps its place
  if (at < 0) { LWP_MutexUnlock(wait_mx); free(b); return; }
  snprintf(wait_[at].name, sizeof wait_[at].name, "%s", name);
  old = wait_[at].b;
  wait_[at].b = b; wait_[at].n = all;
  if (old) free(old); else waiting++;
  LWP_MutexUnlock(wait_mx);
  LWP_SemPost(wake);
}
void save_finish(void) { for (int i = 0; i < 400 && (written != asked || waiting); i++) usleep(10000); }
