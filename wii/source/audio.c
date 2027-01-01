#include "audio.h"
#include "assets.h"
#include "save.h"
#include <asndlib.h>

static const struct { const void *d; int n; } snd[S_N] = {
#define E(n) {snd_##n##_bin, snd_##n##_size}
  E(hover), E(click), E(back), E(move), E(take), E(crown), E(tick), E(turn), E(drop), E(clear), E(merge), E(win), E(lose), E(found)
};
static float vol, want;

void audio_init(void) {
  ASND_Init();
  ASND_Pause(0);
  ASND_SetInfiniteVoice(0, VOICE_MONO_16BIT, music_rate, 0, (void *)music_bin, music_size, 0, 0);
}
void sfx(Sfx s) {
  if (!save.sound) return;
  s32 v = ASND_GetFirstUnusedVoice();
  if (v > 0) ASND_SetVoice(v, VOICE_MONO_16BIT, snd_rate, 0, (void *)snd[s].d, snd[s].n, 190, 190, NULL);
}
void music(bool on) { want = on ? 1 : 0; }
void audio_update(void) {
  float w = save.music ? want : 0;
  vol += (w - vol) * 0.05f;
  int v = (int)(vol * 105);
  ASND_ChangeVolumeVoice(0, v, v);
}
