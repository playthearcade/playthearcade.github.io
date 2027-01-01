#include "save.h"
#include "net.h"
#include <fat.h>
#include <malloc.h>
#include <gccore.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

Save save;
bool gIsChannel;
static char path[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32);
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
    static char dir[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32);
    ISFS_Initialize();
    if (ES_GetDataDir(id, dir) >= 0) {
      snprintf(path, sizeof path, "%s/save.bin", dir);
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

// Writing takes a quarter of a second, so a thread does it while the picture keeps moving.
static void put(const Save *from) {
  u32 n = (sizeof save + 31) & ~31;
  void *b = memalign(32, n);
  memset(b, 0, n);
  memcpy(b, from, sizeof save);
  if (gIsChannel && path[0]) {
    s32 fd = ISFS_Open(path, ISFS_OPEN_WRITE);
    if (fd < 0) { ISFS_CreateFile(path, 0, 3, 3, 0); fd = ISFS_Open(path, ISFS_OPEN_WRITE); }
    if (fd >= 0) { ISFS_Write(fd, b, n); ISFS_Close(fd); }
  } else if (sd) {
    mkdir("/apps", 0777); mkdir("/apps/the-arcade", 0777);
    FILE *f = fopen("/apps/the-arcade/save.bin", "wb");
    if (f) { fwrite(b, 1, sizeof save, f); fclose(f); }
  }
  free(b);
}
static sem_t wake = LWP_SEM_NULL;
static volatile u32 asked, written;
static void *writer(void *arg) {
  for (;;) {
    LWP_SemWait(wake);
    u32 n = asked;
    if (n == written) continue;
    Save now = save;
    put(&now);
    written = n;
  }
  return NULL;
}
void save_write(void) {
  static lwp_t t;
  if (wake == LWP_SEM_NULL) { LWP_SemInit(&wake, 0, 64); LWP_CreateThread(&t, writer, NULL, NULL, 32 * 1024, 30); }
  asked++;
  LWP_SemPost(wake);
}
void save_finish(void) { for (int i = 0; i < 300 && written != asked; i++) usleep(10000); }
