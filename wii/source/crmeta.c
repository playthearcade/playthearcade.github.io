// Card Royale: the saved side: chests, cards, trophies, quests, mastery, the season road, challenges, replays. As on the website, number for number,
// but kept on this Wii ("royale", and the replays in "royrep").
#include "crmeta.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define MAGIC 0x43525731u                          // CRW1
CrSave S; Rep crRep[CR_REPS]; int crReps; NewSeason crNewSeason; int crLevels[8], crNLevels; static bool loaded;
enum { C_FREE, C_SILVER, C_GOLD, C_CROWN, C_GIANT, C_MAGIC, C_SMAGIC, C_LEGEND };

const struct EmoteT crEmotes[EMOTES] = {
  {"gl", "Good luck!", -1}, {"wp", "Well played!", -1}, {"wow", "Wow!", -1}, {"ty", "Thanks!", -1}, {"oops", "Oops", -1}, {"laugh", NULL, EM_LAUGH}, {"cry", NULL, EM_CRY}, {"angry", NULL, EM_ANGRY}, {"thumb", NULL, EM_THUMB}, {"cool", NULL, EM_COOL},
  {"clap", NULL, EM_CLAP}, {"fire", NULL, EM_FIRE}, {"think", NULL, EM_THINK}, {"sleep", NULL, EM_SLEEP}, {"party", NULL, EM_PARTY}, {"shock", NULL, EM_SHOCK}, {"crown", NULL, EM_CROWN}, {"heart", NULL, EM_HEART}, {"muscle", NULL, EM_MUSCLE},
  {"ghost", NULL, EM_GHOST}, {"dragon", NULL, EM_DRAGON}, {"star", NULL, EM_STAR}, {"shield", NULL, EM_SHIELD}, {"sword", NULL, EM_SWORD}, {"gg", "Good game!", -1}, {"close", "So close!", -1}};
enum { E_LAUGH = 5, E_CRY, E_ANGRY, E_THUMB, E_COOL, E_CLAP, E_FIRE, E_THINK, E_SLEEP, E_PARTY, E_SHOCK, E_CROWN, E_HEART, E_MUSCLE, E_GHOST, E_DRAGON, E_STAR, E_SHIELD, E_SWORD };
#define ST "Starter emote"
const char *const crEmoteHow[EMOTES] = {[E_LAUGH] = ST, [E_CRY] = ST, [E_ANGRY] = ST, [E_THUMB] = ST, [E_COOL] = ST, [E_CLAP] = ST, [E_FIRE] = "Win 10 battles", [E_THINK] = "Play a challenge", [E_SLEEP] = "Reach King Level 5", [E_PARTY] = "Season road reward", [E_SHOCK] = "Win with three crowns",
  [E_CROWN] = "Reach 1000 trophies", [E_HEART] = "Donate 5 cards to your clan", [E_MUSCLE] = "Finish 10 daily quests", [E_GHOST] = "Watch a replay or a TV Royale battle", [E_DRAGON] = "Finish every mastery level of one card", [E_STAR] = "Reach Starfall Summit (4000 trophies)", [E_SHIELD] = "Win a 2v2 battle", [E_SWORD] = "Win 6 battles in one challenge run"};
int emote_ix(const char *k) { for (int i = 0; i < EMOTES; i++) if (!strcmp(crEmotes[i].k, k)) return i; return -1; }
enum { SK_STONE, SK_SAND, SK_FROST, SK_FOREST, SK_DUSK, SK_MARBLE, SK_CANDY };
const char *const crSkinId[SKINS] = {"stone", "sand", "frost", "forest", "dusk", "marble", "candy"}, *const crSkinName[SKINS] = {"Classic Stone", "Desert Sandstone", "Frost Fort", "Mossy Keep", "Obsidian Spire", "Royal Marble", "Candy Castle"};
const char *const crSkinHow[SKINS] = {"Starter skin", "Reach Sunbaked Bowl (Arena 4)", "Reach Frostspire (Arena 8)", "Win 25 battles", "Season road reward", "Reach Starfall Summit", "Shop: 300 gems"};
const MastT crMast[CR_MAST] = {{"Play it 10 times", 10, 50, 0, 'p'}, {"Win 5 battles with it in your deck", 5, 100, 0, 'w'}, {"Play it 60 times", 60, 200, 5, 'p'}, {"Win 3 battles with three crowns with it in your deck", 3, 300, 0, 't'}, {"Win 30 battles with it in your deck", 30, 600, 20, 'w'}};
const struct SeasonT crSeason[CR_SEASON] = {{20, 100, 0, -1, -1, -1}, {60, 0, 0, C_SILVER, -1, -1}, {120, 0, 10, -1, -1, -1}, {200, 0, 0, -1, E_PARTY, -1}, {300, 0, 0, C_GOLD, -1, -1}, {420, 400, 0, -1, -1, -1}, {560, 0, 25, -1, -1, -1}, {720, 0, 0, C_MAGIC, -1, -1},
  {900, 0, 0, -1, -1, SK_DUSK}, {1100, 1000, 0, -1, -1, -1}, {1350, 0, 0, C_GIANT, -1, -1}, {1600, 0, 0, C_LEGEND, -1, -1}};
const struct WarT crWar[CR_WARS] = {{1000, C_SILVER}, {2500, C_GOLD}, {5000, C_GIANT}, {9000, C_MAGIC}, {14000, C_SMAGIC}};
#define LEGEND_TR 4000

static double rnd(void) { return rand() / (RAND_MAX + 1.0); }
static int rint_(int a, int b) { return a + (int)(rnd() * (b - a + 1)); }
static int mn(int a, int b) { return a < b ? a : b; } static int mx(int a, int b) { return a > b ? a : b; }
// ---- the time, by this Wii's own clock
u32 meta_now(void) { return (u32)time(NULL); }
static u32 day_of(time_t t) { const struct tm *m = gmtime(&t); return (m->tm_year + 1900) * 10000 + (m->tm_mon + 1) * 100 + m->tm_mday; }
u32 meta_today(void) { return day_of(time(NULL)); }
int meta_midnight(void) { const time_t t = time(NULL); return 86400 - (int)(t % 86400); }
int month_now(int *y) { const time_t t = time(NULL); const struct tm *m = gmtime(&t); if (y) *y = m->tm_year + 1900; return m->tm_mon; }
int season_left(void) { const time_t t = time(NULL); const struct tm *m = gmtime(&t); static const u8 D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; const int y = m->tm_year + 1900, d = D[m->tm_mon] + (m->tm_mon == 1 && y % 4 == 0); return (d - m->tm_mday) * 86400 + meta_midnight(); }
static int wday(void) { return (int)((time(NULL) / 86400 + 4) % 7); }                     // 0: Sunday
bool war_on(void) { const int w = wday(); return w == 5 || w == 6 || w == 0; }
u32 war_id(void) { const int w = wday(), back = w == 0 ? 2 : w == 6 ? 1 : w == 5 ? 0 : w + 2; return day_of(time(NULL) - back * 86400); }
int war_left(void) { const int w = wday(); return meta_midnight() + (w == 5 ? 2 : w == 6 ? 1 : 0) * 86400; }
void war_sync(void) { const u32 id = war_id(); if (S.war.id != id) { S.war.id = id; S.war.pts = 0; S.war.claimed = 0; } }
void fmt_t(char *b, int s) { if (s < 0) s = 0; const int h = s / 3600, m = s % 3600 / 60, x = s % 60; if (h) { if (m) sprintf(b, "%dh %dm", h, m); else sprintf(b, "%dh", h); } else if (m) { if (x) sprintf(b, "%dm %ds", m, x); else sprintf(b, "%dm", m); } else sprintf(b, "%ds", x); }
void fmt_long(char *b, int s) { if (s >= 2 * 86400) sprintf(b, "%d days", s / 86400); else fmt_t(b, s); }
void fmt_ago(char *b, u32 at) { const int s = (int)(meta_now() - at); if (s < 60) strcpy(b, "just now"); else if (s < 3600) sprintf(b, "%dm ago", s / 60); else if (s < 86400) sprintf(b, "%dh ago", s / 3600); else sprintf(b, "%dd ago", s / 86400); }

// ---- the save
static void mk_tag(char *o) { static const char A[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; *o++ = '#'; for (int i = 0; i < 8; i++) *o++ = A[rint_(0, 31)]; *o = 0; }
static void fresh(void) {
  memset(&S, 0, sizeof S); S.magic = MAGIC; S.kl = 1; S.gold = 500; S.gems = 100; S.free_left = 3; mk_tag(S.tag);
  for (int i = 0; i < 8; i++) { S.card[crStarter[i]].lv = 1; S.card[crStarter[i]].seen = 1; for (int d = 0; d < 5; d++) S.deck[d][i] = crStarter[i]; S.tdeck[i] = crStarter[i]; }
  for (int e = E_LAUGH; e <= E_CLAP; e++) S.emo |= 1u << e; S.pick[0] = E_LAUGH; S.pick[1] = E_THUMB; S.pick[2] = E_CRY; S.pick[3] = E_ANGRY; S.skins = 1;
}
static bool deck_ok(const u8 *d, bool owned) { for (int i = 0; i < 8; i++) { if (d[i] >= CR_CARDS || (owned && !S.card[d[i]].lv)) return false; for (int k = 0; k < i; k++) if (d[k] == d[i]) return false; } return true; }
static bool good(void) {
  if (S.magic != MAGIC || S.kl < 1 || S.kl > CR_MAXKL || S.gold < 0 || S.gems < 0 || S.tr < 0 || S.dk > 4 || S.nlog < 0 || S.nlog > CR_LOG || S.skin >= SKINS || !(S.skins >> S.skin & 1) || S.chal_type > 3 || strlen(S.tag) != 9) return false;
  for (int i = 0; i < CR_CARDS; i++) if (S.card[i].lv > CR_MAXLV || S.card[i].mc > CR_MAST) return false;
  for (int i = 0; i < 5; i++) if (!deck_ok(S.deck[i], true)) return false;
  for (int i = 0; i < 4; i++) if (S.pick[i] >= EMOTES || (S.slot[i].used && (S.slot[i].type >= CR_CHESTS || S.slot[i].a >= CR_ARENAS))) return false;
  for (int i = 0; i < 3; i++) if (S.deal[i].c >= CR_CARDS || S.quest[i].k >= CR_QUESTS) return false;
  return deck_ok(S.tdeck, false);
}
void meta_keep(void) { file_write("royale", &S, sizeof S); }
static void rep_keep(void) {
  int n = 4; for (int i = 0; i < crReps; i++) n += offsetof(Rep, r) + crRep[i].n * sizeof(CrRec);
  u8 *b = malloc(n); if (!b) return; u8 *p = b; *(u32 *)p = 0x52500001u + crReps * 256; p += 4;
  for (int i = 0; i < crReps; i++) { memcpy(p, &crRep[i], offsetof(Rep, r)); p += offsetof(Rep, r); memcpy(p, crRep[i].r, crRep[i].n * sizeof(CrRec)); p += crRep[i].n * sizeof(CrRec); }
  file_write("royrep", b, n); free(b);
}
static void rep_load(void) {
  const int max = 4 + CR_REPS * (offsetof(Rep, r) + CR_RECS * sizeof(CrRec)); u8 *b = malloc(max); if (!b) return; const int n = file_read("royrep", b, max); const u8 *p = b + 4, *e = b + n; crReps = 0;
  if (n >= 4 && (*(u32 *)b & 0xffff00ff) == 0x52500001u) for (int i = (*(u32 *)b >> 8) & 255; i > 0 && crReps < CR_REPS && p + offsetof(Rep, r) <= e; i--) {
    Rep *r = &crRep[crReps]; memcpy(r, p, offsetof(Rep, r)); p += offsetof(Rep, r); if (r->n > CR_RECS || p + r->n * sizeof(CrRec) > e) break;
    bool ok = r->arena < CR_ARENAS; for (int k = 0; k < (r->duo ? 4 : 2); k++) { ok = ok && deck_ok(r->p[k].deck, false) && r->p[k].skin < SKINS; r->p[k].name[19] = 0; }
    if (ok && (r->r = malloc(r->n * sizeof(CrRec) + 1))) { memcpy(r->r, p, r->n * sizeof(CrRec)); crReps++; } p += r->n * sizeof(CrRec);
  }
  free(b);
}
void meta_load(void) {
  if (loaded) return; loaded = true; srand(time(NULL) ^ clock()); if (file_read("royale", &S, sizeof S) != sizeof S || !good()) fresh();
  rep_load(); crNLevels = 0; crNewSeason.on = false; season_check(); meta_daily(); war_sync();
}
void meta_free(void) { if (!loaded) return; loaded = false; for (int i = 0; i < crReps; i++) { free(crRep[i].r); crRep[i].r = NULL; } crReps = 0; }

int meta_arena(void) { return cr_arena(S.tr); }
int meta_found(void) { int n = 0; for (int i = 0; i < CR_CARDS; i++) n += S.card[i].lv > 0; return n; }
static const struct { const char *t; s16 n[2]; float g; } QS[CR_QUESTS] = {{"Win %d battles", {2, 3}, 1}, {"Play %d cards", {25, 40}, .8f}, {"Knock down %d towers", {3, 6}, 1}, {"Cast %d spells", {6, 10}, .8f}, {"Spend %d Mana", {120, 200}, .9f}, {"Win a battle with three crowns", {1, 1}, 1.4f},
  {"Play a 2v2 battle", {1, 1}, .8f}, {"Play a challenge battle", {1, 1}, .8f}, {"Play %d battles", {3, 4}, .9f}};
enum { Q_WIN, Q_CARDS, Q_CROWNS, Q_SPELLS, Q_MANA, Q_THREE, Q_DUO, Q_CHAL, Q_BATTLES };
void quest_text(const QuestS *q, char *b, int n) { snprintf(b, n, QS[q->k].t, q->n); }
void meta_daily(void) {
  const u32 today = meta_today(); bool changed = false;
  if (S.free_day != today) { S.free_day = today; S.free_left = 3; changed = true; }
  if (S.deal_day != today) {
    u8 have[CR_CARDS]; int n = 0; for (int i = 0; i < CR_CARDS; i++) if (S.card[i].lv) have[n++] = i;
    CrRng r = cr_seed((u32)((u64)today * 7 + 11)); cr_shuffle(have, n, &r); S.deal_day = today; changed = true;
    for (int i = 0; i < 3; i++) { const int c = have[i], k = crDeal[cr_def(c)->rar][1] * (1 + (int)(cr_rnd(&r) * 3)); S.deal[i].c = c; S.deal[i].n = k; S.deal[i].price = crDeal[cr_def(c)->rar][0] * k; S.deal[i].sold = 0; }
  }
  if (S.quest_day != today) {
    u8 q[CR_QUESTS]; for (int i = 0; i < CR_QUESTS; i++) q[i] = i; CrRng r = cr_seed((u32)((u64)today * 13 + 7 + S.tag[2])); cr_shuffle(q, CR_QUESTS, &r); S.quest_day = today; S.quest_bonus = 0; changed = true;
    for (int i = 0; i < 3; i++) { QuestS *o = &S.quest[i]; o->k = q[i]; o->done = 0; o->have = 0; o->n = QS[q[i]].n[0] + (int)(cr_rnd(&r) * (QS[q[i]].n[1] - QS[q[i]].n[0] + 1)); o->gold = (int)floor((40 + meta_arena() * 12) * (double)QS[q[i]].g / 5 + .5) * 5; }
  }
  if (changed) meta_keep();
}
int quests_ready(void) { int n = 0, d = 0; for (int i = 0; i < 3; i++) { n += !S.quest[i].done && S.quest[i].have >= S.quest[i].n; d += S.quest[i].done; } return n + (!S.quest_bonus && d == 3); }
static void quest_add(int k, int n) { for (int i = 0; i < 3; i++) { QuestS *q = &S.quest[i]; if (q->k == k && !q->done && q->have < q->n) q->have = mn(q->n, q->have + n); } }

// ---- the season road
void season_check(void) {
  int y; const int m = month_now(&y), id = y * 100 + m + 1;
  if (S.season.month == id) { S.season.hi = mx(S.season.hi, S.tr); return; }
  if (!S.season.month) { memset(&S.season, 0, sizeof S.season); S.season.month = id; S.season.hi = S.tr; meta_keep(); return; }
  NewSeason *n = &crNewSeason; memset(n, 0, sizeof *n); n->on = true; n->pts = S.season.pts; n->hi = S.season.hi;
  for (int i = 0; i < CR_SEASON; i++) if (S.season.pts >= crSeason[i].at && !(S.season.claimed >> i & 1)) { n->gold += crSeason[i].gold; n->gems += crSeason[i].gems; }
  S.gold += n->gold; S.gems += n->gems; n->before = S.tr; if (S.tr > LEGEND_TR) S.tr = LEGEND_TR + (S.tr - LEGEND_TR) / 2; n->after = S.tr;
  memset(&S.season, 0, sizeof S.season); S.season.month = id; S.season.hi = S.tr; S.season.prev_pts = n->pts; S.season.has_prev = true; meta_keep();
}
int season_ready(void) { int n = 0; for (int i = 0; i < CR_SEASON; i++) n += S.season.pts >= crSeason[i].at && !(S.season.claimed >> i & 1); return n; }

// ---- cards
int meta_up_need(int c) { const CardS *k = &S.card[c]; return k->lv && k->lv < CR_MAXLV ? crUpCopies[cr_def(c)->rar][k->lv - 1] : 0; }
int meta_up_gold(int c) { const CardS *k = &S.card[c]; return k->lv && k->lv < CR_MAXLV ? crUpGold[k->lv - 1] * crUpGoldMult[cr_def(c)->rar] : 0; }
bool meta_can_up(int c) { const int n = meta_up_need(c); return n && S.card[c].n >= n && S.gold >= meta_up_gold(c); }
void meta_upgrade(int c, int *xp) { if (!meta_can_up(c)) return; CardS *k = &S.card[c]; S.gold -= meta_up_gold(c); k->n -= meta_up_need(c); *xp = crUpXp[k->lv - 1] * crUpXpMult[cr_def(c)->rar]; k->lv++; meta_xp(*xp); }
int meta_ups(void) { int n = 0; for (int i = 0; i < CR_CARDS; i++) n += meta_can_up(i); return n; }
int meta_news(void) { int n = 0; for (int i = 0; i < CR_CARDS; i++) n += S.card[i].lv && !S.card[i].seen; return n; }
void meta_xp(int n) {
  S.xp += n; while (S.kl < CR_MAXKL && S.xp >= crXpNeed[S.kl]) { S.xp -= crXpNeed[S.kl]; S.kl++; if (crNLevels < 8) crLevels[crNLevels++] = S.kl; int c, g; journey_reward(S.kl, &c, &g); S.gems += g; }
  if (S.kl >= CR_MAXKL) S.xp = 0; meta_keep();
}
void journey_reward(int L, int *c, int *g) { *c = L % 10 == 0 ? C_LEGEND : L % 5 == 0 ? C_MAGIC : L % 3 == 0 ? C_GIANT : C_GOLD; *g = L % 10 == 0 ? 50 : L % 5 == 0 ? 25 : L % 3 == 0 ? 15 : 10; }

// ---- chests
static int many(double x) { return (int)x + (rnd() < x - floor(x)); }
static int pool(int rar, int a, u8 *o) { int n = 0; for (int i = 0; i < CR_CARDS; i++) if (cr_def(i)->rar == rar && cr_def(i)->arena <= a) o[n++] = i; for (int i = n - 1; i > 0; i--) { const int j = rint_(0, i); const u8 t = o[i]; o[i] = o[j]; o[j] = t; } return n; }
static void deal(Loot *l, int rar, int a, int n, int kinds) {
  if (n <= 0) return; u8 p[CR_CARDS]; const int np = pool(rar, a, p), k = mn(mn(kinds, np), n); int left = n;
  for (int i = 0; i < k && l->n < 12; i++) { const int t = i == k - 1 ? left : mx(1, (int)floor(left * (.35 + rnd() * .3) + .5)); left -= t; l->card[l->n].c = p[i]; l->card[l->n++].k = t; }
}
static int gold_of(int type, int a, int hi) { return crChests[type].gold[hi][0] + crChests[type].gold[hi][1] * a; }
void chest_range(char *b, int n, int t, int a) { const CrChest *C = &crChests[t]; int k = C->onlyLeg ? snprintf(b, n, "1 Legendary card") : snprintf(b, n, "%d cards", C->cards[0] + C->cards[1] * a); if (gold_of(t, a, 1)) snprintf(b + k, n - k, " · %d-%d gold", gold_of(t, a, 0), gold_of(t, a, 1)); }
void meta_roll(int type, int a, Loot *l) {                                                 // what's in it, already handed over
  const CrChest *C = &crChests[type]; memset(l, 0, sizeof *l); l->type = type; l->arena = a; u8 p[CR_CARDS];
  if (gold_of(type, a, 1)) l->gold = rint_(gold_of(type, a, 0), gold_of(type, a, 1)); if (C->gems[1]) l->gems = rint_(C->gems[0], C->gems[1]);
  if (C->onlyLeg) deal(l, 3, mx(a, 3), 1, 1); if (C->onlyLeg && !l->n) deal(l, 3, 99, 1, 1);
  if (!C->onlyLeg) {
    int leg = many(C->leg), epic = many(C->epic), rare = many(C->rare); if (leg && !pool(3, a, p)) { leg = 0; epic++; } if (epic && !pool(2, a, p)) { epic = 0; rare += 2; }
    const int com = mx(0, C->cards[0] + C->cards[1] * a - leg - epic - rare); deal(l, 0, a, com, com > 40 ? 4 : com > 12 ? 3 : 2); deal(l, 1, a, rare, rare > 6 ? 3 : 2); deal(l, 2, a, epic, epic > 3 ? 2 : 1); deal(l, 3, a, leg, 1);
  }
  S.gold += l->gold; S.gems += l->gems;
  for (int i = 0; i < l->n; i++) { CardS *k = &S.card[l->card[i].c]; l->card[i].fresh = !k->lv; if (!k->lv) { k->lv = 1; k->seen = 0; k->n = l->card[i].k - 1; } else k->n = mn(60000, k->n + l->card[i].k); }
  meta_keep();
}
SlotSt slot_state(int i) { const Slot *s = &S.slot[i]; return !s->used ? SL_EMPTY : !s->at ? SL_LOCKED : s->at <= meta_now() ? SL_READY : SL_RUN; }
int slot_left(int i) { const Slot *s = &S.slot[i]; return slot_state(i) == SL_RUN ? mn(s->at - meta_now(), crChests[s->type].time) : crChests[s->type].time; }   // (somebody may set the Wii's clock back)
int gems_for(int s) { return mx(1, (s + 359) / 360); }
bool slot_busy(void) { for (int i = 0; i < 4; i++) if (slot_state(i) == SL_RUN) return true; return false; }

// ---- mastery
int mast_have(int c, int i) { const CardS *k = &S.card[c]; return crMast[i].k == 'p' ? k->used : crMast[i].k == 'w' ? k->mw : k->mt; }
void mast_reward(int c, int i, int *g, int *m) { static const u8 R[4] = {2, 3, 4, 6}; *g = (crMast[i].gold * R[cr_def(c)->rar] + 1) / 2; *m = crMast[i].gems; }
bool mast_ready(int c) { const CardS *k = &S.card[c]; return k->lv && k->mc < CR_MAST && mast_have(c, k->mc) >= crMast[k->mc].n; }
int mast_count(void) { int n = 0; for (int i = 0; i < CR_CARDS; i++) n += mast_ready(i); return n; }
void mast_claim(int c, char *b, int n) { if (!mast_ready(c)) return; int g, m; mast_reward(c, S.card[c].mc, &g, &m); S.card[c].mc++; S.gold += g; S.gems += m; meta_keep(); const int k = snprintf(b, n, "%s mastery %d: +%d gold", cr_def(c)->name, S.card[c].mc, g); if (m) snprintf(b + k, n - k, ", +%d gems", m); }

bool emo_own(int e) { return S.emo >> e & 1; }
int unlock_next(char *b, int n) {
  bool master = false; for (int i = 0; i < CR_CARDS; i++) master |= S.card[i].lv && S.card[i].mc >= CR_MAST;
  const struct { u8 e; bool ok; } E[] = {{E_FIRE, S.wins >= 10}, {E_THINK, S.chal >= 1}, {E_SLEEP, S.kl >= 5}, {E_SHOCK, S.three >= 1}, {E_CROWN, S.best >= 1000}, {E_HEART, S.don >= 5}, {E_MUSCLE, S.quests >= 10}, {E_GHOST, S.replays >= 1}, {E_DRAGON, master}, {E_STAR, S.best >= 4000}, {E_SHIELD, S.duo_wins >= 1}, {E_SWORD, S.chal_best >= 6}};
  for (u32 i = 0; i < sizeof E / sizeof *E; i++) if (E[i].ok && !emo_own(E[i].e)) { S.emo |= 1u << E[i].e; meta_keep(); snprintf(b, n, "New emote! %s", crEmoteHow[E[i].e]); return crEmotes[E[i].e].em; }
  const struct { u8 k; bool ok; } K[] = {{SK_SAND, S.best >= 1000}, {SK_FOREST, S.wins >= 25}, {SK_FROST, S.best >= 2300}, {SK_MARBLE, S.best >= 4000}};
  for (u32 i = 0; i < sizeof K / sizeof *K; i++) if (K[i].ok && !(S.skins >> K[i].k & 1)) { S.skins |= 1 << K[i].k; meta_keep(); snprintf(b, n, "New tower skin: %s!", crSkinName[K[i].k]); return EI_CLAN; }
  return -1;
}
const u8 *cr_my_emotes(void) { return S.pick; }

// ---- about decks
static const CrDef *unit(const CrDef *d) { return d->tok >= 0 && d->type != CT_SPELL ? cr_def(d->tok) : d; }
bool can_air(const CrDef *d) { return d->type == CT_SPELL ? !d->sp.ground : unit(d)->tgt == TG_AG; }
static double dps(const CrDef *d) { const CrDef *u = unit(d); return d->type != CT_SPELL && u->dmg && u->hs ? u->dmg / u->hs * mx(1, d->count) : 0; }
static bool splashy(const CrDef *d) { return d->type == CT_SPELL ? (d->sp.dmg || d->sp.dot) && d->sp.r >= 2 : d->splash > 0; }
static bool swarm(const CrDef *d) { return d->type == CT_TROOP && d->count >= 3; }
static bool tank(const CrDef *d) { return d->type == CT_TROOP && unit(d)->hp * mx(1, d->count) >= 1500; }
bool win_con(const CrDef *d) { const CrDef *u = unit(d); return (d->type != CT_SPELL && u->tgt == TG_B) || d->anywhere || (d->type == CT_BUILDING && u->rng >= 9); }
void deck_stats(const u8 *k, int rec, DeckS *s) {
  int c[8], sum = 0; memset(s, 0, sizeof *s); for (int i = 0; i < 8; i++) { const CrDef *d = cr_def(k[i]); c[i] = d->cost; sum += d->cost; s->troops += d->type == CT_TROOP; s->buildings += d->type == CT_BUILDING; s->spells += d->type == CT_SPELL; s->hits_air += can_air(d); if (win_con(d)) s->win[s->nwin++] = k[i]; }
  for (int i = 0; i < 8; i++) for (int j = i + 1; j < 8; j++) if (c[j] < c[i]) { const int t = c[i]; c[i] = c[j]; c[j] = t; }
  s->avg = sum / 8.f; s->cyc = c[0] + c[1] + c[2] + c[3]; if (rec >= 0) { s->played = S.drec[rec].w + S.drec[rec].l + S.drec[rec].d; s->rate = s->played ? (S.drec[rec].w * 200 / s->played + 1) / 2 : 0; }
}
int deck_tips(const DeckS *s, char t[4][160]) {
  int n = 0; if (!s->nwin) strcpy(t[n++], "No card that goes for towers. Add one that targets buildings (like the Hill Giant or Boar Rider) to win games.");
  if (s->hits_air < 2) snprintf(t[n++], 160, "Only %d card%s can hit flyers. Add archers, a mage or a spell for air.", s->hits_air, s->hits_air == 1 ? "" : "s");
  if (!s->spells) strcpy(t[n++], "No spells. One or two spells help finish towers and clear swarms.");
  if (n < 4 && s->avg > 4.3f) snprintf(t[n++], 160, "This deck is heavy (%.1f Mana). You will often wait for Mana.", s->avg);
  if (n < 4 && s->avg < 2.6f) strcpy(t[n++], "A very cheap deck: fast, but it may struggle against big tanks."); return n;
}
int counters(int id, int *who, const char **why) {
  const CrDef *d = cr_def(id); if (d->type == CT_SPELL) return 0; const CrDef *u = unit(d); const bool back = d->type == CT_TROOP && u->rng >= 4 && u->hp * mx(1, d->count) < 900; double sc4[4] = {0}; int n = 0;
  for (int i = 0; i < CR_CARDS; i++) {
    const CrDef *c = cr_def(i), *cu = unit(c); double sc = 0; const char *w = NULL; const int cn = mx(1, d->count); if (i == id || (d->air && !can_air(c)) || (c->type == CT_BUILDING && cu->tgt == TG_NONE)) continue;
    #define ADD(v, t) do { const double q = (v); if (q > 0) { sc += q; if (!w || q >= 2.5) w = t; } } while (0)
    const bool hits = cu->tgt != TG_NONE, sp = c->type == CT_SPELL, bu = c->type == CT_BUILDING;
    if (d->air) ADD(1.5 + dps(c) / 150, "Hits flyers"); if (swarm(d) || d->spawnN) ADD(splashy(c) ? 3.2 : 0, "Splash damage clears the whole group");
    if (tank(d)) { ADD(c->ramp ? 4.5 : 0, "Its beam ramps up and melts big tanks"); ADD(swarm(c) && !c->air ? 2.4 : 0, "Many small hitters surround a slow tank"); ADD(dps(c) / 140, "High damage per second"); }
    if (u->tgt == TG_B) ADD(bu && hits ? 3 : 0, "A building pulls it away from your towers");
    if (d->type == CT_BUILDING) { ADD(!sp && cu->tgt == TG_B && c->type == CT_TROOP ? 2.6 : 0, "Goes straight for buildings"); ADD(sp && c->sp.dmg >= 400 ? 2.4 : 0, "A big spell knocks it down from afar"); }
    if (back) { ADD(sp && c->sp.dmg >= 150 ? 2.8 : 0, "A spell hits it behind the front line"); ADD(c->anywhere ? 2.4 : 0, "Pops up right next to it"); }
    if (d->count >= 2 && !swarm(d)) ADD(splashy(c) ? 1.8 : 0, "Splash damage hits all of them");
    if (d->type == CT_TROOP && !d->air) {
      if (c->type == CT_TROOP && c->cost <= d->cost && dps(c) > dps(d) * 1.25) ADD(1.6, "Out-damages it for the same Mana or less");
      if (u->rng < 2 && !sp && cu->rng >= 4 && cu->tgt != TG_B) ADD(1.1, "Hits it from range before it reaches you"); if (cn == 1 && swarm(c) && !c->air) ADD(1.4, "A crowd surrounds a single fighter");
      if (u->tgt != TG_B && bu && hits) ADD(.9, "A building to distract it near your towers");
    }
    if (sp && !(swarm(d) || back || d->type == CT_BUILDING || d->spawnN)) sc *= .3; if (sc <= 1.2) continue; sc += S.card[i].lv ? .4 : 0;
    int k = n < 4 ? n : 4; while (k > 0 && sc4[k - 1] < sc) k--; if (k >= 4) continue; for (int m = mn(n, 3); m > k; m--) { sc4[m] = sc4[m - 1]; who[m] = who[m - 1]; why[m] = why[m - 1]; } sc4[k] = sc; who[k] = i; why[k] = w; if (n < 4) n++;
  }
  return n;
}

// ---- players
void meta_profile(CrProf *p) {
  memset(p, 0, sizeof *p); snprintf(p->name, sizeof p->name, "%.16s", save.name[0] ? save.name : "Player"); strcpy(p->tag, S.tag); p->tr = S.tr; p->kl = S.kl; p->best = S.best; p->wins = S.wins; p->losses = S.losses; p->draws = S.draws; p->three = S.three; p->found = meta_found(); p->skin = S.skin;
  memcpy(p->deck, S.deck[S.dk], 8); int f = p->deck[0]; for (int i = 0; i < CR_CARDS; i++) { p->lv[i] = mx(1, S.card[i].lv); if (S.card[i].used > S.card[f].used) f = i; } p->fav = f;
}
float meta_avg(const u8 *d) { float a = 0; for (int i = 0; i < 8; i++) a += mx(1, S.card[d[i]].lv); return a / 8; }
void bot_name(char *b) {
  static const char *const A[] = {"Sneaky", "Mighty", "Royal", "Lucky", "Crazy", "Golden", "Brave", "Silent", "Turbo", "Sir", "Captain", "Tiny", "Mega", "Shadow", "Frosty", "Rusty", "Grumpy", "Happy", "Wild", "Epic"}, *const B[] = {"Goblin", "Knight", "Wizard", "Archer", "Dragon", "Muffin", "Pickle", "Hammer", "Bandit", "Badger", "Comet", "Falcon", "Noodle", "Pirate", "Viking", "Waffle", "Ninja", "Tiger", "Biscuit", "Rocket"};
  b += sprintf(b, "%s%s", A[rint_(0, 19)], B[rint_(0, 19)]); if (rnd() < .55) sprintf(b, "%d", rint_(1, 99));
}
void bot_deck(CrProf *p, int arena, float avg) { CrWho w; CrRng r = cr_seed(rand() * 2u + 1); cr_bot_deck(&r, arena, avg, &w); memcpy(p->deck, w.deck, 8); for (int i = 0; i < CR_CARDS; i++) p->lv[i] = mx(1, w.lv[i]); }
void bot_stats(CrProf *p) {
  const int played = (int)(15 + p->tr * .3 + p->kl * 10 + rint_(0, 50) + .5); p->draws = (int)(played * .03 + .5); p->wins = (int)((played - p->draws) * (.47 + rnd() * .1) + .5); p->losses = played - p->wins - p->draws; p->three = (int)(p->wins * (.15 + rnd() * .2) + .5);
  p->best = p->tr + rint_(0, (int)(60 + p->tr * .08 + .5)); p->found = mn(CR_CARDS, 8 + (int)(p->tr / 45. + .5) + rint_(0, 6)); p->fav = p->deck[rint_(0, 7)]; mk_tag(p->tag);
}
void bot_make(CrProf *p, float avg, bool ranked) {
  memset(p, 0, sizeof *p); bot_name(p->name); p->bot = true; const int q = ranked ? 20 : 25; p->tr = mx(0, S.tr + rint_(-q, q)); p->kl = mx(1, mn(CR_MAXKL, S.kl + rint_(-1, ranked && S.tr < 300 ? 0 : 1))); bot_deck(p, meta_arena(), avg); bot_stats(p); p->skin = ranked ? 0 : rint_(0, 3);
}

// ---- after a battle
void meta_play(const CrStart *o, int c) { if (o->kind != K_TRAIN && o->kind != K_LOCAL && c < CR_CARDS && S.card[c].used < 60000) S.card[c].used++; }
static void log_it(int r, const CrEnd *e, const CrProf *p, int tr, bool fr) { memmove(S.log + 1, S.log, (CR_LOG - 1) * sizeof *S.log); if (S.nlog < CR_LOG) S.nlog++; LogE *l = &S.log[0]; l->r = r; l->mine = e->mine; l->theirs = e->theirs; l->friendly = fr; l->tr = tr; l->at = meta_now(); l->p = *p; if (!l->p.best) l->p.best = p->tr; }
static void rp(RepP *r, const CrProf *p) { memset(r, 0, sizeof *r); strcpy(r->name, p->name); r->kl = p->kl; r->skin = p->skin; r->tr = mn(65535, p->tr); memcpy(r->deck, p->deck, 8); for (int i = 0; i < 8; i++) r->lv[i] = p->lv[p->deck[i]]; }
static void rep_add(const CrStart *o, const CrEnd *e) {
  if (!e->nrec) return; Rep n; memset(&n, 0, sizeof n); n.at = meta_now(); n.seed = o->seed; n.side = o->side; n.seat = o->seat; n.arena = o->arena; n.kind = o->kind; n.duo = o->duo; n.elx = o->elx > 1 ? (int)o->elx : 1; n.out = e->out; n.cr[0] = e->crowns[0]; n.cr[1] = e->crowns[1]; n.n = mn(CR_RECS, e->nrec);
  if (!(n.r = malloc(n.n * sizeof(CrRec)))) return; memcpy(n.r, e->rec, n.n * sizeof(CrRec));
  const CrProf *a[4] = {&o->me, &o->opp, &o->mate, &o->opp2}; if (o->seat) { a[0] = &o->mate; a[2] = &o->me; } else if (o->side) { a[0] = &o->opp; a[1] = &o->me; a[2] = &o->opp2; a[3] = &o->mate; }
  for (int i = 0; i < (o->duo ? 4 : 2); i++) rp(&n.p[i], a[i]);
  int star = 0; for (int i = 0; i < crReps; i++) star += crRep[i].star; const int keep = mx(2, CR_REPS - star); int rest = 1;
  for (int i = 0; i < crReps; i++) if (!crRep[i].star && ++rest > keep) { free(crRep[i].r); memmove(&crRep[i], &crRep[i + 1], (crReps - i - 1) * sizeof *crRep); crReps--; i--; }
  if (crReps == CR_REPS) { crReps--; free(crRep[crReps].r); } memmove(crRep + 1, crRep, crReps * sizeof *crRep); crRep[0] = n; crReps++; rep_keep();
}
void rep_star(int i) { crRep[i].star = !crRep[i].star; rep_keep(); }
void rep_title(const Rep *r, char *b, int n) { const int m = r->side; if (r->duo) snprintf(b, n, "%s & %s vs %s & %s", r->p[m].name, r->p[m + 2].name, r->p[1 - m].name, r->p[3 - m].name); else snprintf(b, n, "%s vs %s", r->p[m].name, r->p[1 - m].name); }
static void un(CrProf *p, const RepP *r) { memset(p, 0, sizeof *p); strcpy(p->name, r->name); p->kl = r->kl; p->tr = r->tr; p->skin = r->skin; memcpy(p->deck, r->deck, 8); memset(p->lv, 1, sizeof p->lv); for (int i = 0; i < 8; i++) p->lv[r->deck[i]] = r->lv[i]; }
void rep_watch(const Rep *r) {
  CrStart o; memset(&o, 0, sizeof o); o.mode = FM_BOT; o.kind = K_REPLAY; o.side = r->side; o.seed = r->seed; o.arena = r->arena; o.elx = r->elx; o.watch = true; o.feed = r->r; o.nfeed = r->n; o.duo = r->duo;
  un(&o.me, &r->p[r->side]); un(&o.opp, &r->p[1 - r->side]); if (r->duo) { un(&o.mate, &r->p[2 + r->side]); un(&o.opp2, &r->p[3 - r->side]); } S.replays++; meta_keep(); fight_start(&o);
}
static void loss_tip(const CrStart *o, const CrEnd *e, char *b, int n) {
  if (S.tr >= 2000 && rnd() < .6) return; char t[12][200]; int k = 0; const CrGraph *g = e->graph; DeckS s; char a[4][160]; deck_stats(o->me.deck, -1, &s);
  if (g && g->leak >= 8) snprintf(t[k++], 200, "You sat on full Mana for %d seconds. When the bar is full, play a card: even a cheap one at the back.", (int)(g->leak + .5f));
  if (g && g->spent_op - g->spent_me >= 10) snprintf(t[k++], 200, "Your opponent spent %d more Mana than you. Keep cards coming so you never fall behind.", g->spent_op - g->spent_me);
  const int m = deck_tips(&s, a); for (int i = 0; i < m; i++) strcpy(t[k++], a[i]);
  static const char *const T[6] = {"Defend first. Let the enemy cross the river, then stop them near your towers, which shoot too. Then counter-attack with what survives.", "Don’t put all your troops in one lane at the start. Wait and see what your opponent plays first.",
    "Put tanks in front and the archers and mages behind them, so the tank soaks up the hits.", "Swarms of small troops lose to splash cards. Save Arrow Volley or Fire Orb for when they bunch up.", "In the last minute Mana comes twice as fast: a good time to push with everything.", "Upgrade the cards in your deck first. Each level adds 10% to them."};
  for (int i = 0; i < 6; i++) snprintf(t[k++], 200, "%s", T[i]); snprintf(b, n, "%s", t[k <= 6 || rnd() < .7 ? 0 : rint_(0, k - 1)]);
}
CrReward meta_end(const CrStart *o, const CrEnd *e) {
  CrReward r; memset(&r, 0, sizeof r); r.chest = -1; r.was_arena = meta_arena(); const bool won = e->out > 0, lost = e->out < 0; if (o->watch || o->feed) return r;
  rep_add(o, e); int kind = o->kind; const CrProf *opp = &o->opp;
  if (kind == K_RANKED) {
    int df = (int)floor((opp->tr - S.tr) / 25. + .5); df = df < -6 ? -6 : df > 6 ? 6 : df; r.has_tr = true; r.tr = won ? 30 + df : lost ? -mn(S.tr, 30 - df) : 0; S.tr += r.tr; S.best = mx(S.best, S.tr);
    if (won) {
      S.wins++; if (e->mine == 3) S.three++; r.gold = 15 + meta_arena() * 5; r.xp = 20 + e->mine * 4; int i = 0; while (i < 4 && S.slot[i].used) i++;
      if (i < 4) { r.chest = crCycle[S.cyc++ % crCycleN]; S.slot[i] = (Slot){r.chest, meta_arena(), 1, 0}; } else strcpy(r.text, "Chest slots full");
    } else if (lost) { S.losses++; r.xp = 8; } else { S.draws++; r.xp = 12; r.gold = 5; }
    S.crowns = mn(10, S.crowns + e->mine); S.gold += r.gold; log_it(e->out, e, opp, r.tr, false);
  } else if (kind == K_FRIENDLY) { log_it(e->out, e, opp, 0, true); r.xp = 5; strcpy(r.text, "Friendly battle: no trophies"); }
  else if (kind == K_DUO) { r.xp = won ? 15 : 8; if (won) { r.gold = 25; S.gold += 25; S.duo_wins++; } strcpy(r.text, "2v2: no trophies"); }
  else if (kind == K_TRAIN) { S.training++; strcpy(r.text, "Training Camp: nothing counts"); }
  else if (kind == K_DRAFT) { r.xp = 5; strcpy(r.text, "Draft practice: no trophies"); }
  else if (kind == K_CHAL) {
    static const char *const N[4] = {"", "Triple Mana", "Mirror Battle", "Draft Challenge"}; r.xp = 10; S.chal++;
    if (S.chal_type) { if (won) { S.chal_w++; r.gold = 20; S.gold += 20; r.xp = 20; } else if (lost) S.chal_l++; S.chal_best = mx(S.chal_best, S.chal_w); r.chal_done = S.chal_w >= 8 || S.chal_l >= 3; snprintf(r.text, sizeof r.text, "%s: %d wins, %d loss%s%s", N[S.chal_type], S.chal_w, S.chal_l, S.chal_l == 1 ? "" : "es", r.chal_done ? " · Challenge over!" : ""); }
  } else { strcpy(r.text, "Two players on this Wii: no trophies"); meta_keep(); return r; }
  if (kind != K_TRAIN && !e->left) {
    int n = 0; meta_daily(); const int before = quests_ready();
    quest_add(Q_BATTLES, 1); if (won) quest_add(Q_WIN, 1); quest_add(Q_CARDS, e->cards); quest_add(Q_SPELLS, e->spells); quest_add(Q_MANA, e->mana); quest_add(Q_CROWNS, e->mine); if (won && e->mine == 3) quest_add(Q_THREE, 1); if (kind == K_DUO) quest_add(Q_DUO, 1); if (kind == K_CHAL) quest_add(Q_CHAL, 1);
    if (quests_ready() > before) strcpy(r.lines[n++], "Daily quest ready to claim!");
    if (kind != K_DRAFT && !(kind == K_CHAL && S.chal_type == 3)) {
      for (int i = 0; i < 8; i++) { CardS *c = &S.card[o->me.deck[i]]; if (c->lv) { if (won && c->mw < 60000) c->mw++; if (won && e->mine == 3 && c->mt < 60000) c->mt++; } }
      if ((kind == K_RANKED || kind == K_FRIENDLY || kind == K_DUO) && !memcmp(o->me.deck, S.deck[S.dk], 8)) { if (won) S.drec[S.dk].w++; else if (lost) S.drec[S.dk].l++; else S.drec[S.dk].d++; }
    }
    season_check(); int sp = kind == K_RANKED && r.tr > 0 ? r.tr : (kind == K_DUO || kind == K_CHAL) && won ? 10 : 0; if (sp) { S.season.pts += sp; snprintf(r.lines[n++], 48, "+%d season trophies", sp); } S.season.hi = mx(S.season.hi, S.tr);
    if (crClanOn && war_on() && (kind == K_RANKED || kind == K_DUO || kind == K_CHAL)) { war_sync(); const int wp = won ? e->mine == 3 ? 150 : 100 : 25; S.war.pts += wp; snprintf(r.lines[n++], 48, "+%d clan war points", wp); }
    if (mast_count()) strcpy(r.lines[n++], "Card mastery reward ready!");
  }
  if (kind != K_TRAIN && lost) loss_tip(o, e, r.tip, sizeof r.tip);
  meta_keep(); return r;
}
