#pragma once
#include "ui.h"
typedef struct {
  const char *id, *title, *category, *about;
  const u8 *thumb;               // 256 x 144
  Scene play;                    // NULL: not on the Wii yet
  int shelf, news, nnews;
  struct { const char *key, *does; } keys[6];
  const char *updated;           // the day the website's copy last changed, when this was built
} GameInfo;
typedef struct { const char *date, *title, *text; } News;
extern const GameInfo games[];
extern const int ngames;
extern const News news[];
extern const char *const shelf_names[];
