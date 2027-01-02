// Card Royale: what's saved on this Wii, and what can be done with it (the website's 50-save.js and the save half of its cr/extras.js).
#pragma once
#include "cr.h"
enum { CR_MAST = 5, CR_SEASON = 12, CR_WARS = 5, CR_REPS = 12, CR_LOG = 25, CR_QUESTS = 9 };
typedef struct { u8 lv, seen, mc, pad; u16 n, used, mw, mt; } CardS;                       // lv 0: not found. used: times played; mw, mt: won with it (with three crowns); mc: mastery levels claimed
typedef struct { s8 r; u8 mine, theirs, friendly; s16 tr; u32 at; CrProf p; } LogE;
typedef struct { u8 type, a, used; u32 at; } Slot;                                         // at: when it's ready; 0: not started
typedef struct { u8 k, done; s16 n, have, gold; } QuestS;
typedef struct {
  u32 magic; s32 kl, xp, gold, gems, tr, best, wins, losses, draws, three, training, cyc, crowns;
  CardS card[CR_CARDS]; u8 deck[5][8], dk, tdeck[8]; struct { u16 w, l, d; } drec[5]; Slot slot[4];
  u32 free_day, deal_day, gift_day, chal_day, quest_day; u8 free_left, quest_bonus; struct { u8 c, sold; s16 n; s32 price; } deal[3]; QuestS quest[3];
  u32 emo; u8 pick[4], skins, skin; s32 quests, don, replays, duo_wins, chal, chal_best;
  u8 chal_type, chal_w, chal_l, tut;                                                       // chal_type: 1 Triple Mana, 2 Mirror, 3 Draft
  struct { s32 month, pts, hi, prev_pts; u16 claimed; bool has_prev; } season; struct { u32 id; s32 pts; u8 claimed; } war;
  char tag[12]; s32 nlog; LogE log[CR_LOG];
} CrSave;
extern CrSave S;
typedef struct { char name[20]; u8 kl, skin; u16 tr; u8 deck[8], lv[8]; } RepP;
typedef struct { u32 at, seed; u8 side, seat, arena, kind, star, duo, elx; s8 out; u8 cr[2]; u16 n; RepP p[4]; CrRec *r; } Rep;
extern Rep crRep[CR_REPS]; extern int crReps;
typedef struct { bool on; int chest, gold, gems; u32 emo; int skin; } Reward;              // one thing to be won (chest and skin -1: none)
typedef struct { int type, arena, gold, gems, n; struct { u8 c; bool fresh; s16 k; } card[12]; } Loot;
typedef struct { const char *t; int n, gold, gems; char k; } MastT;
extern const MastT crMast[CR_MAST]; extern const struct SeasonT { int at, gold, gems, chest, emote, skin; } crSeason[CR_SEASON];
extern const struct WarT { int at, chest; } crWar[CR_WARS];
typedef struct { bool on; int gold, gems, before, after, pts, hi; } NewSeason;
extern NewSeason crNewSeason; extern int crLevels[8], crNLevels;                            // to be shown in the menus: a new season, and new King Levels

void meta_load(void); void meta_free(void); void meta_keep(void); void meta_daily(void);
u32 meta_today(void); int meta_midnight(void); u32 meta_now(void); void fmt_t(char *b, int s); void fmt_long(char *b, int s); void fmt_ago(char *b, u32 at);
int meta_arena(void); int meta_found(void); bool meta_can_up(int c); int meta_up_gold(int c); int meta_up_need(int c); void meta_upgrade(int c, int *xp); void meta_xp(int n);
int meta_ups(void), meta_news(void);
void meta_roll(int type, int arena, Loot *l); void chest_range(char *b, int n, int type, int a);
typedef enum { SL_EMPTY, SL_LOCKED, SL_RUN, SL_READY } SlotSt; SlotSt slot_state(int i); int slot_left(int i); int gems_for(int secs); bool slot_busy(void);
void journey_reward(int level, int *chest, int *gems);
int mast_have(int c, int i); void mast_reward(int c, int i, int *gold, int *gems); bool mast_ready(int c); int mast_count(void); void mast_claim(int c, char *msg, int n);
void quest_text(const QuestS *q, char *b, int n); int quests_ready(void); void season_check(void); int season_ready(void); int season_left(void); int month_now(int *year);
bool war_on(void); void war_sync(void); u32 war_id(void); int war_left(void);
int unlock_next(char *b, int n);                                                            // new emotes and skins that have been earned, one at a time: false when there's none
extern const char *const crEmoteHow[EMOTES], *const crSkinHow[SKINS];
bool emo_own(int e); bool can_air(const CrDef *d), win_con(const CrDef *d);
typedef struct { float avg, air; int cyc, troops, buildings, spells, hits_air, nwin, win[8], played, rate; } DeckS;
void deck_stats(const u8 *deck, int rec, DeckS *s); int deck_tips(const DeckS *s, char t[4][160]);
int counters(int c, int *who, const char **why);
void bot_name(char *b); void bot_make(CrProf *p, float avg, bool ranked); void bot_deck(CrProf *p, int arena, float avg); void bot_stats(CrProf *p); float meta_avg(const u8 *deck);
extern bool crClanOn;                                                                     // in a clan (crclan.c)
void rep_star(int i); void rep_title(const Rep *r, char *b, int n); void rep_watch(const Rep *r);
