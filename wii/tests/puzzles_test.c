// Plays Blocktris and 2048 at random on a PC and checks that nothing is ever lost or made up.
// cc -Itests/host -Isource -o /tmp/t tests/puzzles_test.c -lm && /tmp/t
#include <assert.h>
#include <stdlib.h>
#include "../source/puzzles.c"
float gW = 640; u32 gFrame; Pad pads[4], any; Save save; bool gQuit, gPowerOff;
u32 now_ms(void) { return gFrame * 17; }
void rand_bytes(void *b, int n) { for (int i = 0; i < n; i++) ((u8 *)b)[i] = rand(); }
Col lerpc(Col a, Col b, float t) { return a; } Col alpha(Col c, float a) { return c; }
void rect(float a, float b, float c, float d, Col e) {} void rrect(float a, float b, float c, float d, float e, Col f, Col g) {}
void text(Font f, float p, float x, float y, Align a, Col c, const char *s) {} void textf(Font f, float p, float x, float y, Align a, Col c, const char *s, ...) {}
float text_w(Font f, float p, const char *s) { return 0; } void gfx_push(float a, float b, float c, float d) {} void gfx_pop(void) {}
bool ui_hot(float a, float b, float c, float d, float *g, bool *h) { if (g) *g = 0; return false; }
void ui_nav(bool b) {} void input_sideways(bool b) {} void sfx(Sfx s) {} void save_write(void) {} void scene_go(Scene s) {} void shop_home(void) {}

int main(void) {
  int games = 0, lines = 0, pieces = 0;
  for (int g = 0; g < 300; g++) {
    tris_start();
    int placed = 0, before = 0;
    while (T.running) {
      // put it in the spot with the fewest holes, so that lines are really cleared
      Piece best = T.p; int bs = 1 << 30;
      for (int r = 0; r < 4; r++) { turn(1); for (int x = -3; x < COLS; x++) { Piece p = T.p; p.x = x; if (hits(&p, 0, 0)) continue; while (!hits(&p, 0, 1)) p.y++;
        int s = -p.y * 10 + rand() % 12; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) if (p.m[j][i] && p.y + j + 1 < ROWS && p.y + j >= -1 && !T.grid[p.y + j + 1][p.x + i] && !(j < 3 && p.m[j + 1][i])) s += 35;
        if (s < bs) { bs = s; best = p; } } }
      T.p = best; before = T.lines; lock();
      if (!T.over || T.p.t) placed++;
      int n = 0; for (int i = 0; i < ROWS * COLS; i++) n += ((u8 *)T.grid)[i] != 0;
      assert(n == placed * 4 - T.lines * 10 || T.over);
      assert(T.lines - before >= 0 && T.lines - before <= 4 && T.level == T.lines / 10 + 1);
      if (placed > 3000) break;
    }
    games++; lines += T.lines; pieces += placed;
  }
  printf("Blocktris: %d games, %d pieces, %d lines\n", games, pieces, lines);
  int big = 0; long moves = 0;
  for (int g = 0; g < 500; g++) {
    new2048();
    while (!lost_) {
      int sum = 0, s2 = 0; long sc = save.score2048; u8 was[16];
      memcpy(was, save.cells, 16);
      for (int i = 0; i < 16; i++) if (was[i]) sum += 1 << was[i];
      static const int D[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
      int k = rand() % 3; shove(D[k][0], D[k][1]); if (slide >= 1) { shove(-1, 0); if (slide >= 1) continue; }
      slide = 1; settle(); moves++;
      for (int i = 0; i < 16; i++) if (save.cells[i]) { s2 += 1 << save.cells[i]; if (save.cells[i] > big) big = save.cells[i]; }
      assert(s2 - sum == 2 || s2 - sum == 4); assert(save.score2048 >= sc);
    }
  }
  printf("2048: 500 games, %ld moves, biggest tile %d\n", moves, 1 << big);
}
