// Card Royale: what its files share. crsim.c has the rules, crdraw.c the pictures, crfight.c a battle on the screen,
// crnet.c the online side, crmeta.c what's saved (chests, quests, trophies), crmenu.c the menus, cr.c ties them together.
#pragma once
#include "crsim.h"
#include "gfx.h"
#include "input.h"
#include "net.h"
#include "pack.h"
#include "save.h"
#include "ui.h"

// ---- pictures
typedef struct { Tex t[2]; const s16 (*r)[6]; u8 n, ns, na, src; u16 frames; float speed; bool ok; } Spr;
enum { SRC_ONE, SRC_WALK, SRC_TIME, SRC_AIM, SRC_HEAT, SRC_GEN };
extern Spr crUnit[CR_CARDS + CR_TOKENS], crKing, crPrin, crFly;
enum { FLY_ROCKET, FLY_BARREL, FLY_HIVE, FLY_METEOR, FLY_FREEZE, FLY_LOG };
bool cr_art(void);                                 // every frame: true once the pictures are there
void cr_art_free(void);
Tex *cr_field(int arena);                          // the picture under a battle there
Tex *cr_tower(bool king, int skin, int team);      // skin -1: what's left of one
void spr(const Spr *s, int frame, int team, float x, float y, float k, bool flip, Col c);      // k: pixels for a tile
void spr_turn(const Spr *s, int frame, float x, float y, float k, float a, Col c);      // turned about its middle
void ell(float x, float y, float rx, float ry, Col c);
void ring(float x, float y, float rx, float ry, float w, Col c, float a0, float a1);
void soft(float x, float y, float rx, float ry, float a);
void ln(float x0, float y0, float x1, float y1, float w, Col c);
void lt(float px, float x, float y, Align a, Col c, const char *s);                     // the game's lettering, with its dark edge
void ltf(float px, float x, float y, Align a, Col c, const char *f, ...) __attribute__((format(printf, 6, 7)));
void lt_fit(float px, float x, float y, float w, Align a, Col c, const char *s);
int lt_wrap(float px, float x, float y, float w, float line, int max, Col c, const char *s, bool mid);
#define CINK 0x14141effu
#define GOLDY 0xffe27affu
typedef enum { CB_YEL, CB_BLUE, CB_GREEN, CB_RED, CB_GREY } CBtn;
bool cbtn(float x, float y, float w, float h, CBtn st, bool on, const char *s);
bool cicon(float x, float y, float s, int emoji, bool on);                              // a square blue button with an emoji on it
bool cclose(float x, float y);
void box2(float x, float y, float w, float h, float r, Col edge, Col top, Col bot);      // a box with a dark edge and a glossy top
void panel_(float x, float y, float w, float h);
void backdrop(void);
void dim(float a);
void emoji(int i, float x, float y, float s, float a);                                   // centred
enum { IC_COIN, IC_GEM, IC_TROPHY, IC_CROWN, IC_BLUE, IC_RED, IC_WHITE };
void icon_(int i, float x, float y, float s, Col c);                                     // centred
void chest(int type, bool open, float x, float y, float w, float a);                     // centred
void isle(int arena, float x, float y, float w, float a);
void bar_(float x, float y, float w, float h, float f, Col top, Col bot, const char *s);
void lvl_star(float x, float y, float s, int n);
enum { CF_COST = 1, CF_NAME = 2, CF_GREY = 4, CF_SEL = 8, CF_PALE = 16 };
float card_(int ix, float x, float y, float w, int flags);                               // returns its height
extern const Col crRar[4][2], crRarTag[4];
enum { EM_LAUGH, EM_CRY, EM_ANGRY, EM_THUMB, EM_COOL, EM_CLAP, EM_FIRE, EM_THINK, EM_SLEEP, EM_PARTY, EM_SHOCK, EM_CROWN, EM_HEART, EM_MUSCLE, EM_GHOST, EM_DRAGON, EM_STAR, EM_SHIELD, EM_SWORD,
  EI_SHOP, EI_CARDS, EI_BATTLE, EI_ROAD, EI_STATS, EI_DUO, EI_CUP, EI_FRIEND, EI_AIM, EI_TV, EI_CLAN, EI_QUEST, EI_GIFT, EI_REPLAY, EI_GEAR, EI_LEARN, EI_ICE, EI_TIP, EI_LOCK, EI_STAR, EI_FIRE, EI_WAIT,
  EI_LION, EI_EAGLE, EI_WOLF, EI_BOLT, EI_CLOVER, EI_MEDAL, EI_MIRROR, EI_DRAW, EI_DATE, EI_WAY, EI_PAD, EI_HELP, EI_LOG, EI_SMILE, EI_WATCH };
#define snd cr_snd                                // (Russian Roulette has one too)
void snd(const char *s);                           // one of the game's sounds, if they're on
void snd_gate(const char *s, int ms);              // not again for that long
double secs(void);

// ---- players and battles
enum { SKINS = 7, EMOTES = 26, QUICK0 = 0 };
typedef struct { char id[16], name[20], tag[12]; int tr, kl, best, wins, losses, draws, three, found, fav; u8 deck[8], lv[CR_CARDS], skin; bool bot; } CrProf;
typedef enum { K_RANKED, K_FRIENDLY, K_DUO, K_TRAIN, K_CHAL, K_DRAFT, K_REPLAY, K_TV, K_LOCAL, K_KINDS } CrKind;
typedef enum { FM_BOT, FM_HOST, FM_GUEST } FMode;
typedef struct { u16 k; u8 c, who; s16 x, y; } CrRec;       // a card played, for replays: when (in the rules' steps), which, side + 2 * seat, where (in hundredths)
typedef struct {
  FMode mode; CrKind kind; int side, seat, arena; u32 seed; double slow, elx, start; CrProf me, opp, mate, opp2; bool duo, vsbots, watch, two;     // two: a second person here
  const CrRec *feed; int nfeed;
} CrStart;
enum { CR_GRAPH = 400, CR_RECS = 320 };
typedef struct { int n; float t[CR_GRAPH], me[CR_GRAPH], op[CR_GRAPH], last, leak; int spent_me, spent_op; } CrGraph;      // the Mana during a battle
typedef struct { int out, mine, theirs, winner, crowns[2]; bool left; int cards, mana, spells, nrec; const CrRec *rec; const CrGraph *graph; } CrEnd;   // out: 1 won, 0 draw, -1 lost
typedef struct { bool has_tr, chal_done; int tr, gold, xp, chest, was_arena; char text[64], tip[200], lines[6][48]; } CrReward;      // chest -1: none
void fight_start(const CrStart *o);
void fight_frame(void);
bool fight_on(void);
void fight_leave(void);
void fight_finish(int winner, const int *crowns, bool left);
// for crnet.c
json_t *fight_snapshot(bool intro);
void fight_snap(json_t *s);
void fight_their_card(int c, double x, double y, int q);
void fight_nack(void);
void fight_bubble(int side, int emote, const char *text);      // side 0: mine
void fight_left(void);                             // the other player has gone
// what crmeta.c makes of a battle
CrReward meta_end(const CrStart *o, const CrEnd *e);
void meta_play(const CrStart *o, int card);
extern const struct EmoteT { const char *k, *t; s8 em; } crEmotes[EMOTES];
int emote_ix(const char *k);
extern const char *const crSkinId[SKINS], *const crSkinName[SKINS];
// ---- online (crnet.c)
typedef enum { CN_OFF, CN_CONNECTING, CN_SEARCHING, CN_FOUND, CN_ERROR } CrNetState;
void cr_net_search(const char *queue, CrKind kind, const CrProf *bots);     // bots: for 2v2, the two to play against if this Wii hosts
void cr_net_cancel(void);
CrNetState cr_net_state(int *searching, const char **why);
void cr_net_frame(bool intro);                     // every frame
void cr_net_play(int c, double x, double y, int q, int seat);
void cr_net_nack(int q);
void cr_net_say(int emote, const char *text);
void cr_net_end(int winner, const int *crowns);
void cr_net_leave(void);
json_t *cr_ev_json(const CrEv *e);
bool cr_ev_read(json_t *j, CrEv *e);
typedef struct { char code[12], a[20], b[20]; int at, bt, ar; double t; } CrTv;
void cr_tv_look(void);                             // ask what's on
int cr_tv_list(const CrTv **l);                    // how many, or -1 while it's finding out, or -2 if the server can't be reached
void cr_tv_watch(const CrTv *m);
json_t *prof_json(const CrProf *p);
bool prof_read(json_t *j, CrProf *p);
// ---- what's saved (crmeta.c)
void meta_profile(CrProf *p);
const u8 *cr_my_emotes(void);                      // the four picked ones
// ---- the scene (cr.c)
void cr_after(const CrStart *o, const CrEnd *e, const CrReward *r);       // a battle has been left: back to the menus
