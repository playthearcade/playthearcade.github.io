// Krill Dive's prompts and answers, as tools/krill.cjs packed them from the website: the same prompts each day, the same
// answers accepted, the same points.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define KD_ROUNDS 7
bool kd_open(const uint8_t *data);                        // the unpacked file, which has to stay where it is
int  kd_count(void);
const char *kd_question(int prompt);
typedef double (*KdRandom)(void);                         // 0 to 1, like the website's Math.random()
void kd_date(int day, char out[11]);                      // day 1 is 2026-11-06, written like that
int  kd_pick(int *ids, int day);                          // the prompts of a day, for everyone alike
int  kd_pick_random(int *ids, KdRandom r, bool christmas);
int  kd_match(int prompt, const char *typed, char *name, int cap, int *points);   // which answer this is (-1: none); name is how it's written
bool kd_name(int prompt, int answer, char *name, int cap);
static inline int kd_tier(int points) { return points < 20 ? 0 : points < 50 ? 1 : points < 75 ? 2 : points < 100 ? 3 : 4; }
