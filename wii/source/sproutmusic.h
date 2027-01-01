// Sproutling's tunes, written by the same numbers as on the website: a loop of four bars for each world, and one for bosses.
#pragma once
void sprout_music(int world);      // 15: the boss's; -1: quiet. The one that's already playing carries on
void sprout_music_frame(void);     // once a frame
void sprout_music_end(void);       // leaving the game
