// Card Royale's clans: a live channel for each, as on the website. The server keeps nothing, so each player keeps the chat and the members they've seen.
#pragma once
#include "crmeta.h"
enum { CLAN_MEMS = 40, CLAN_CHAT = 40, CLAN_REQS = 12, CLAN_BADGES = 12 };
typedef struct { char id[24], n[20]; u8 c, need, got, on; u32 at; } ClanReq;                 // times: seconds by the server's clock
typedef struct {
  u32 magic; char tag[8], name[24]; s32 badge, nseen, nchat, nreqs;
  struct { char n[20]; s32 tr, wp, d; u32 at, wid; } seen[CLAN_MEMS];
  struct { char n[20], t[200], id[36]; double at; } chat[CLAN_CHAT];                         // no name: a notice
  ClanReq reqs[CLAN_REQS], mine; u32 req_at;
} Clan;
extern Clan clan; extern const s8 clanBadge[CLAN_BADGES];
void clan_load(void); void clan_make(const char *name, int badge); void clan_join(const char *tag); void clan_quit(void);
void clan_open(void); void clan_shut(void); void clan_frame(void);                           // while its page is open
int clan_state(void);                                                                        // how many are online, -1 connecting, -2 can't
bool clan_on(const char *name); bool clan_say(const char *t); void clan_ask(int card); int clan_give(int i, int *gold); u32 clan_now(void);
int clan_total(void); bool clan_asking(void);
