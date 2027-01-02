// Card Royale's menus: a page (Shop, Cards, Battle, Journey, Stats) with windows stacked on top of it.
#pragma once
#include "crclan.h"
typedef void (*Screen)(void);
typedef struct { float x, y, w, h; } Box;
typedef struct { float pos, to, y0, y1; } Scroll;
enum { T_SHOP, T_CARDS, T_BATTLE, T_JOURNEY, T_STATS };
void scr_open(Screen s);                                     // on top of what's there
void scr_swap(Screen s);                                     // instead of the top one
void scr_close(void);
void scr_home(int tab);                                      // close them all
bool scr_up(void);
void say_(const char *f, ...) __attribute__((format(printf, 1, 2)));
bool pop(Box *b, float w, float h, const char *title, int em, bool can_close);      // draws a window and says where its inside is; false: it was closed, so stop drawing
float list_begin(Scroll *s, float y0, float y1);             // where the list starts now
bool list_row(Scroll *s, float y, float h);                  // is this row to be seen?
void list_end(Scroll *s, float ax, float tall);              // ax: where its arrows go
void blk(bool on);
void ask_text(const char *title, int max, KbMode m, void (*done)(const char *s));
int note(float x, float y, float w, float px, int max, Col c, const char *s);       // small text, centred on x; how many lines
void with(int icon, float x, float y, float px, Align a, Col c, const char *s);     // a small picture, then words
void tick_(float x, float y, float s);
bool row_btn(float x, float y, float w, CBtn st, const char *s);
void mini_deck(const u8 *d, int n, float x, float y, float w, float gap);
void skin_pic(int skin, float x, float y, float h, bool grey);
void card_open(int c, int tab); void chest_open(int type, int arena); void profile_open(const CrProf *p, bool me);
void reward_text(const struct SeasonT *t, char *b, int n);
void s_duo(void), s_chal(void), s_friendly(void), s_train(void), s_tv(void), s_clan(void), s_quests(void), s_season(void), s_replays(void), s_local(void), s_board(void), s_help(void), s_search(void), s_chal_done(void), s_mastery(void), s_emotes(void), s_skins(void), s_candy(void), s_road(void), s_log(void), s_settings(void), s_balance(void), s_patch(void);
void custom_battle(CrKind k, const CrProf *me, const CrProf *opp, float slow, float elx);
