// Made by tools/rrart.cjs from the website's page: don't edit.
#pragma once
#include <stddef.h>
enum { RM_GUN, RM_GUN_CYL, RM_GUN_HAMMER, RM_GUN_TRIG, RM_SG, RM_SG_BARREL, RM_SG_TRIG, RM_IT_GLASS, RM_IT_CUFFS, RM_IT_SAW, RM_IT_BEER, RM_IT_CIGS, RM_SHELL, RM_CIG, RM_EMBER, RM_COIN, RM_HAND, RM_BONE0, RM_BONE1, RM_BONE2, RM_JOINT0, RM_JOINT1, RM_JOINT2, RM_JOINT3, RM_PUMP, RM_BAR, RM_HAND_N, RM_BONE0_N, RM_BONE1_N, RM_BONE2_N, RM_JOINT0_N, RM_JOINT1_N, RM_JOINT2_N, RM_JOINT3_N, RM_PUMP_N, RM_BAR_N, RM_MY_ARM, RM_MY_CUFF, RM_MY_SLEEVE, RM_TORSO, RM_NECK, RM_HEAD, RM_EYE, RM_PUPIL, RM_BROW, RM_MOUTH, RM_HAIR_SHORT, RM_HAIR_BUZZ, RM_HAIR_BALD, RM_HAIR_SWEPT, RM_HAIR_MOHAWK, RM_HAIR_LONG, RM_HAIR_FLATCAP, RM_HAIR_SPIKY, RM_STUBBLE, RM_BEARD, RM_MOUSTACHE, RM_WAIST, RM_ARM_UP, RM_ARM_FO, RM_ARM_SH, RM_ARM_EL, RM_BALL, RM_CUBE, RM_CHAIR, RM_ROOM_A, RM_GLASS_A, RM_PROPS_A, RM_ROOM_B, RM_GLASS_B, RM_ROUND, RM_LAMP, RM_N };
enum { RC_STEEL, RC_STEELDK, RC_BORE, RC_GRIPWOOD, RC_BRIGHT, RC_SGWOOD, RC_RUBBER, RC_CLEARGLASS, RC_DARKWOOD, RC_SAWRED, RC_BEERRED, RC_LABEL, RC_PAPER, RC_CIGSRED, RC_LIVE, RC_BRASS, RC_FILTER, RC_GLOW, RC_COIN, RC_SKIN, RC_NAIL, RC_CUFF, RC_JACKET, RC_SHIRT, RC_DARK, RC_WHITE, RC_IRIS, RC_HAIR, RC_MOUTH, RC_HAT, RC_STUBBLE, RC_WAIST, RC_GORE, RC_CHAIR, RC_VTX, RC_BLANK, RC_SKIN2, RC_N };      // what things are made of
typedef struct { unsigned at, len; int frac; } RrList;
typedef struct { unsigned short first, n; } RrModel;
typedef struct { unsigned short mat, list; } RrPart;
extern const RrList rr_lists[];
extern const RrModel rr_models[RM_N];
extern const RrPart rr_parts[];
extern const unsigned rr_col[RC_N];
extern const float rr_wrist[6][2][3];      // yours: grip, pump, barrel; then the strangers'. Each the wrist's end, then its start
#define RR_NAMES 20
#define RR_SKINS 6
#define RR_HAIRS 8
#define RR_SHIRTS 12
extern const char *const rr_names[];
extern const unsigned rr_skins[], rr_hairs[], rr_shirts[];
extern const char *const rr_hesitate[], *const rr_stare[], *const rr_mutter[], *const rr_last[], *const rr_relief[], *const rr_watchyou[], *const rr_afteryou[];
