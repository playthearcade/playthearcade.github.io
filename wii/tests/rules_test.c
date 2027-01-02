// Replays rules_ref.mjs's games with the Wii's rules. Same lines out = same rules.
#include "../source/rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
uint32_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static int cmp(const void *a, const void *b) { return strcmp(((BMove *)a)->s, ((BMove *)b)->s); }
int main(int argc, char **argv) {
  const Rules *R = !strcmp(argv[1], "chess") ? &chess_rules : &checkers_rules;
  static char line[20000];
  static BMove m[MAXMOVES];
  if (argc > 2) {                     // a level against a weaker one: prints wins, draws, losses for the stronger
    int a = atoi(argv[2]), b = atoi(argv[3]), n = atoi(argv[4]), w = 0, d = 0, l = 0;
    volatile bool quit = false;
    for (int g = 0; g < n; g++) {
      const char *why = "";
      int r = 0, ply = 0;
      R->reset();
      while (!(r = R->result(&why)) && ply++ < 300) {
        char s[44];
        if (!R->think((R->white_to_move() == !(g & 1)) ? a : b, g * 1000 + ply, &quit, s)) return 2;
        int k = R->moves(m), i = 0;
        while (i < k && strcmp(m[i].s, s)) i++;
        if (i == k) { printf("illegal move %s\n", s); return 1; }
        R->play(&m[i]);
      }
      if (r == R_DRAW || !r) d++; else if ((r == R_WHITE) == !(g & 1)) w++; else l++;
    }
    printf("%s level %d v %d: %d won, %d drawn, %d lost\n", R->id, a, b, w, d, l);
    return 0;
  }
  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\n")] = 0;
    if (!strcmp(line, "new")) { R->reset(); puts("new"); }
    if (!strncmp(line, "new", 3) || !strncmp(line, "do ", 3)) {
      if (line[0] == 'd') { strcpy(m[0].s, line + 3); R->play(&m[0]); puts(line); }
      const char *why = "";
      int n = R->moves(m);
      qsort(m, n, sizeof *m, cmp);
      printf("at %d ", R->result(&why));
      for (int i = 0; i < n; i++) printf("%s%s", i ? " " : "", m[i].s);
      puts("");
    }
  }
}
