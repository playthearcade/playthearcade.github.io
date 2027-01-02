// Made by tools/cubeart.cjs from the website's page: don't edit.
#pragma once
#define CU_KINDS 36
#define CU_PAL 75
enum { CU_GUNNER, CU_ARCHER, CU_BOMBER, CU_SNIPER, CU_FREEZER, CU_ROCKETEER, CU_FLAMER, CU_SHOTGUNNER, CU_COMMANDO, CU_SCOUT, CU_PISTOLEER, CU_DUELIST, CU_RANGER, CU_CROSSBOW, CU_LONGBOW, CU_HUNTER, CU_SPOTTER, CU_MARKSMAN, CU_RAILGUNNER, CU_GRENADIER, CU_FIREBOMBER, CU_MORTAR, CU_DEMOLISHER, CU_CRYO, CU_BLIZZARD, CU_FROSTCANNON, CU_BAZOOKA, CU_MISSILEER, CU_PYRO, CU_INFERNO, CU_RIOT, CU_BREACHER, CU_MACHINEGUN, CU_HEAVY, CU_DEPOT, CU_FARM };
enum { CUL_GUNNER_BASE, CUL_GUNNER_AIM, CUL_ARCHER_BASE, CUL_ARCHER_AIM, CUL_BOMBER_BASE, CUL_BOMBER_AIM, CUL_SNIPER_BASE, CUL_SNIPER_AIM, CUL_FREEZER_BASE, CUL_FREEZER_AIM, CUL_ROCKETEER_BASE, CUL_ROCKETEER_AIM, CUL_FLAMER_BASE, CUL_FLAMER_AIM, CUL_SHOTGUNNER_BASE, CUL_SHOTGUNNER_AIM, CUL_COMMANDO_BASE, CUL_COMMANDO_AIM, CUL_COMMANDO_SPIN, CUL_FARM, CUL_CROPS, CUL_DEPOT, CUL_TANK, CUL_TURRET, CUL_CROWN, CUL_ROAD, CUL_TUNNEL, CUL_FORT, CUL_FLOOR, CUL_TREE0, CUL_TREE1, CUL_TREE2, CUL_FIR, CUL_ROCK, CUL_PEBBLE, CUL_PETAL0, CUL_PETAL1, CUL_PETAL2, CUL_FLAG, CUL_ARROW, CUL_ROCKET, CUL_BOMB, CUL_N };
enum { CU_DEPOT_BODY = 9, CU_FARM_BODY };      // after the nine kinds of soldier
enum { CUF_RANGE, CUF_RATE, CUF_DMG, CUF_SPLASH, CUF_SLOW, CUF_SLOWK, CUF_CONE, CUF_SPREAD, CUF_INTEREST, CUF_TANKHP, CUF_TANKDMG, CUF_TANKSPEED, CUF_MULTI, CUF_EXTRA, CUF_CLUSTER, CUF_MAXTANKS, CUF_INCOME, CUF_INTMAX, CUF_N };
enum { CU_MUL = 1, CU_ADD, CU_SET, CU_ROUND, CU_COLDER, CU_WIDER };
typedef union { double f[CUF_N]; struct { double range, rate, dmg, splash, slow, slowK, cone, spread, interest, tankHp, tankDmg, tankSpeed, multi, extra, cluster, maxTanks, income, intMax; }; } CuT;
typedef struct { const char *name, *text; struct { unsigned char field, op; double v; } step[3]; } CuLevel;
typedef struct { const char *key, *name, *brief, *text; int body, price, cost[3]; unsigned ring, look[4]; CuT T; struct { const char *name; CuLevel lv[3]; } path[2]; } CuKind;
extern const CuKind cu_kinds[CU_KINDS];
extern const float cu_muzzle[9][3];
extern const unsigned cu_skin[4], cu_pal[CU_PAL], cu_lists[CUL_N][2];      // cu_pal's first five are for the clothes, the ring and the skin
