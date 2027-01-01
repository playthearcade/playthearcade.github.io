#include "account.h"
#include "net.h"
#include "rules.h"
#include "save.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "mbedtls/sha256.h"

volatile AccState acc_state;
char acc_error[120];
static char l_name[20], l_pw[64];

static const char *str(json_t *o, const char *k) { const char *s = json_string_value(json_object_get(o, k)); return s ? s : ""; }
static bool online(void) {
  for (int i = 0; i < 400 && net_state() == NET_STARTING; i++) usleep(50000);
  return net_state() == NET_UP;
}

// PBKDF2-HMAC-SHA256, 32 bytes, as the website does in the browser: the password itself never leaves the Wii.
static void stretch(const char *name, const char *pw, int rounds, char *hex) {
  mbedtls_sha256_context in, out, c;
  u8 k[64] = {0}, u[32], t[32];
  char salt[64];
  int pl = strlen(pw), sl = snprintf(salt, sizeof salt - 4, "arcade-account:%s", name);
  for (char *p = salt; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
  memcpy(salt + sl, "\0\0\0\1", 4);
  memcpy(k, pw, pl > 64 ? 64 : pl);
  for (int i = 0; i < 64; i++) k[i] ^= 0x36;
  mbedtls_sha256_init(&in); mbedtls_sha256_starts_ret(&in, 0); mbedtls_sha256_update_ret(&in, k, 64);
  for (int i = 0; i < 64; i++) k[i] ^= 0x36 ^ 0x5c;
  mbedtls_sha256_init(&out); mbedtls_sha256_starts_ret(&out, 0); mbedtls_sha256_update_ret(&out, k, 64);
  for (int i = 0; i < rounds; i++) {
    c = in; mbedtls_sha256_update_ret(&c, i ? u : (u8 *)salt, i ? 32 : sl + 4); mbedtls_sha256_finish_ret(&c, u);
    c = out; mbedtls_sha256_update_ret(&c, u, 32); mbedtls_sha256_finish_ret(&c, u);
    if (!i) memcpy(t, u, 32); else for (int j = 0; j < 32; j++) t[j] ^= u[j];
  }
  for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", t[i]);
}

static bool fetch_now(void);
static void bad(const char *s) { snprintf(acc_error, sizeof acc_error, "%s", s); acc_state = AC_BAD; }

static void login(void *arg) {
  char path[64], key[65], kn[24];
  json_t *r = NULL;
  if (!online()) { bad("This Wii isn't connected to the Internet. Check Wii Settings > Internet."); return; }
  // after a rename, the password still goes with the name it was made with: the server says which
  snprintf(path, sizeof path, "/acct/check?name=%s", l_name);
  int st = http_json("GET", path, NULL, NULL, &r);
  snprintf(kn, sizeof kn, "%s", *str(r, "kn") ? str(r, "kn") : l_name);
  json_decref(r); r = NULL;
  if (!st) { bad("Couldn't reach The Arcade. Check your Internet and try again."); return; }
  if (st == 403) { bad("The Arcade's server isn't letting Wiis in yet. It needs its small Wii update first."); return; }
  stretch(kn, l_pw, 150000, key);
  memset(l_pw, 0, sizeof l_pw);
  st = http_json("POST", "/acct/login", NULL, json_pack("{s:s,s:s}", "name", l_name, "key", key), &r);
  const char *tok = str(r, "token"), *e = str(r, "error");
  if (st == 200 && *tok && strlen(tok) < sizeof save.token) {
    snprintf(save.name, sizeof save.name, "%s", *str(r, "name") ? str(r, "name") : l_name);
    strcpy(save.token, tok);
    save_write();
    acc_state = AC_OK;
  } else if (st == 401) bad("Wrong password.");
  else if (st == 404) bad("There's no account with that username. You can make one on the website.");
  else if (st == 429) bad("Too many tries. Wait a few minutes and try again.");
  else if (st == 403) bad(!strcmp(e, "device_banned") ? "This Wii has been banned from The Arcade." : "This account has been banned.");
  else bad(st ? "Something went wrong. Try again." : "Couldn't reach The Arcade. Try again.");
  json_decref(r);
  if (acc_state == AC_OK) fetch_now();
}
void account_login(const char *name, const char *pw) {
  snprintf(l_name, sizeof l_name, "%s", name);
  snprintf(l_pw, sizeof l_pw, "%s", pw);
  // names have only letters, digits and _, so anything else can't be one
  for (const char *p = l_name; *p; p++) if (!(*p == '_' || (*p >= '0' && *p <= '9') || ((*p | 32) >= 'a' && (*p | 32) <= 'z'))) { bad("Usernames have only letters, numbers and _."); return; }
  if (strlen(l_name) < 3) { bad("Usernames have at least 3 letters."); return; }
  acc_state = AC_BUSY;
  net_begin();
  job(login, NULL);
}
void account_logout(void) { save.name[0] = save.token[0] = 0; memset(&elo, 0, sizeof elo); acc_state = AC_IDLE; save_write(); }

// ---------- Elo ----------
Elo elo;
static bool keep(json_t *j) {
  json_t *r = json_object_get(j, "r");
  if (!json_is_number(r)) return false;
  elo.r = json_number_value(r);
  double rd = json_number_value(json_object_get(j, "rd"));
  elo.rd = rd >= 30 && rd <= 350 ? rd : 350;
  elo.n = json_number_value(json_object_get(j, "n"));
  elo.known = true;
  return true;
}
static bool fetch_now(void) {
  json_t *j = NULL;
  bool ok = online() && http_json("GET", "/acct/chess", save.token, NULL, &j) == 200 && keep(j);
  json_decref(j);
  return ok;
}
static void fetch_job(void *a) { fetch_now(); elo.busy = false; }
void elo_fetch(void) { if (!signed_in() || elo.busy) return; elo.busy = true; net_begin(); job(fetch_job, NULL); }
typedef struct { char g[40], opp[20], res[8], tc[12]; int n; } Rep;
static json_t *post(Rep *p, int *st) {
  json_t *j = NULL;
  *st = http_json("POST", "/acct/chess", save.token, json_pack("{s:s,s:s,s:s,s:i,s:s}", "g", p->g, "opp", p->opp, "res", p->res, "n", p->n, "tc", p->tc), &j);
  return j;
}
static Rep *rep(const char *g, const char *opp, const char *res, int n, const char *tc) {
  Rep *p = calloc(1, sizeof *p);
  snprintf(p->g, sizeof p->g, "%s", g); snprintf(p->opp, sizeof p->opp, "%s", opp); snprintf(p->res, sizeof p->res, "%s", res); snprintf(p->tc, sizeof p->tc, "%s", tc);
  p->n = n;
  return p;
}
static void start_job(void *a) { int st; json_decref(post(a, &st)); free(a); }
void elo_start(const char *g, const char *opp, int n, const char *tc) { if (signed_in()) job(start_job, rep(g, opp, "start", n, tc)); }

static void show(double before) {
  int d = (int)floor(elo.r + .5) - (int)floor(before + .5);
  elo.down = d < 0;
  snprintf(elo.line, sizeof elo.line, "Elo %d (%+d)", (int)floor(elo.r + .5), d);
}
static void report_job(void *a) {
  Rep *p = a;
  int st, n0 = elo.n;
  double before = elo.known ? elo.r : 2000;
  json_t *j = post(p, &st);
  if (!json_is_number(json_object_get(j, "r")) || *str(j, "error")) snprintf(elo.line, sizeof elo.line, "Your Elo couldn't be updated");
  else if (!json_is_true(json_object_get(j, "pending")) && !json_number_value(json_object_get(j, "pending"))) { keep(j); show(before); }
  else {
    bool ok = false;
    snprintf(elo.line, sizeof elo.line, "Waiting for %s's game to agree…", p->opp);
    for (int i = 0; i < 4 && !ok; i++) { usleep((i == 0 ? 2500 : i == 1 ? 2500 : i == 2 ? 5000 : 10000) * 1000); ok = fetch_now() && elo.n > n0; }
    if (ok) show(before); else snprintf(elo.line, sizeof elo.line, "Not rated: their game didn't confirm the result");
  }
  json_decref(j);
  free(p);
  elo.busy = false;
}
void elo_report(const char *g, const char *opp, const char *res, int n, const char *tc) {
  elo.down = false;
  if (!signed_in()) { strcpy(elo.line, "Not rated"); return; }
  strcpy(elo.line, "Updating your Elo…");
  elo.busy = true;
  job(report_job, rep(g, opp, res, n, tc));
}
