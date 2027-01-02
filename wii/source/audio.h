#pragma once
#include <stdbool.h>
typedef enum { S_HOVER, S_CLICK, S_BACK, S_MOVE, S_TAKE, S_CROWN, S_TICK, S_TURN, S_DROP, S_CLEAR, S_MERGE, S_WIN, S_LOSE, S_FOUND, S_N } Sfx;
void audio_init(void);
void sfx(Sfx s);
void music(bool on);        // fades
void audio_update(void);
