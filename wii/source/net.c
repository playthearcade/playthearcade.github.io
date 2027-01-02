#include "net.h"
#include "save.h"
#include <errno.h>
#include <gccore.h>
#include <malloc.h>
#include <network.h>
#include <ogc/lwp_watchdog.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "mbedtls/base64.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/sha1.h"
#include "mbedtls/sha256.h"
#include "mbedtls/ssl.h"

#ifndef ARCADE_HOST
#define ARCADE_HOST "arcade-realtime.arcade-realtime.workers.dev"
#define ARCADE_PORT 443
#endif
#define STACK (96 * 1024)
#define PRIO 50                               // below the game, so the screen never stutters

extern const char roots_pem[];
extern const u32 roots_pem_size;

static u32 ms(void) { return ticks_to_millisecs(gettime()); }

// ---------- randomness ----------
// The Wii has no random number chip a channel can use, so this times calls to its second processor, whose exact
// length wanders, and hashes a lot of those timings together.
static mbedtls_entropy_context ent;
static mbedtls_ctr_drbg_context drbg;
static mutex_t rng_mx = LWP_MUTEX_NULL;

static int jitter(void *ctx, unsigned char *out, size_t len, size_t *olen) {
  mbedtls_sha256_context h;
  u8 d[32];
  mbedtls_sha256_init(&h);
  mbedtls_sha256_starts_ret(&h, 0);
  u64 id;
  for (int i = 0; i < 96; i++) {
    ES_GetTitleID(&id);
    u64 t = gettime();
    mbedtls_sha256_update_ret(&h, (u8 *)&t, sizeof t);
  }
  u32 mac[2] = {0};
  net_get_mac_address(mac);
  mbedtls_sha256_update_ret(&h, (u8 *)mac, sizeof mac);
  time_t now = time(NULL);
  mbedtls_sha256_update_ret(&h, (u8 *)&now, sizeof now);
  mbedtls_sha256_finish_ret(&h, d);
  mbedtls_sha256_free(&h);
  *olen = len < 32 ? len : 32;
  memcpy(out, d, *olen);
  return 0;
}
static int rng(void *ctx, unsigned char *b, size_t n) {
  LWP_MutexLock(rng_mx);
  int r = mbedtls_ctr_drbg_random(&drbg, b, n);
  LWP_MutexUnlock(rng_mx);
  return r;
}
static void rng_init(void) {
  if (rng_mx != LWP_MUTEX_NULL) return;
  LWP_MutexInit(&rng_mx, false);
  mbedtls_entropy_init(&ent);
  mbedtls_entropy_add_source(&ent, jitter, NULL, 32, MBEDTLS_ENTROPY_SOURCE_STRONG);
  mbedtls_ctr_drbg_init(&drbg);
  mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &ent, (const u8 *)"the-arcade-wii", 14);
}
void rand_bytes(void *b, int n) { rng_init(); rng(NULL, b, n); }
void rand_id(char *out, int n) {
  rand_bytes(out, n);
  for (int i = 0; i < n; i++) out[i] = "0123456789abcdefghijklmnopqrstuvwxyz"[(u8)out[i] % 36];
  out[n] = 0;
}

// ---------- threads ----------
typedef struct { void (*fn)(void *); void *arg; lwp_t t; volatile bool used, done; } Job;
static Job jobs[12];

static void *job_main(void *p) { Job *j = p; j->fn(j->arg); j->done = true; return NULL; }
void job(void (*fn)(void *), void *arg) {                        // only ever called from the main thread
  for (;;) {
    for (int i = 0; i < 12; i++) {
      Job *j = &jobs[i];
      if (j->used && j->done) { LWP_JoinThread(j->t, NULL); j->used = false; }
      if (j->used) continue;
      *j = (Job){.fn = fn, .arg = arg, .used = true};
      if (LWP_CreateThread(&j->t, job_main, j, NULL, STACK, PRIO) < 0) { j->used = false; break; }
      return;
    }
    usleep(20000);
  }
}

// ---------- going online ----------
static volatile NetState state;
static mbedtls_ssl_config conf;
static mbedtls_x509_crt roots;

static void net_main(void *arg) {
  static bool tls;
  if (!tls) {
    rng_init();
    mbedtls_x509_crt_init(&roots);
    mbedtls_ssl_config_init(&conf);
    if (mbedtls_x509_crt_parse(&roots, (const u8 *)roots_pem, roots_pem_size) < 0) { state = NET_FAILED; return; }
    mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&conf, &roots, NULL);
    mbedtls_ssl_conf_rng(&conf, rng, NULL);
    tls = true;
  }
  for (int i = 0; i < 4; i++) {
    s32 r = net_init();
    if (r >= 0 && net_gethostip()) { state = NET_UP; return; }
    usleep(500000);
  }
  state = NET_FAILED;
}
NetState net_state(void) { return state; }
void net_begin(void) {
  if (state == NET_STARTING || state == NET_UP) return;
  state = NET_STARTING;
  job(net_main, NULL);
}

// ---------- a secure connection ----------
typedef struct { s32 s; mbedtls_ssl_context ssl; volatile bool *quit; } Tls;

static int bio_send(void *c, const u8 *b, size_t n) {
  s32 r = net_send(((Tls *)c)->s, b, n > 4096 ? 4096 : n, 0);
  return r > 0 ? r : r == -EAGAIN ? MBEDTLS_ERR_SSL_WANT_WRITE : -1;
}
static int bio_recv(void *c, u8 *b, size_t n) {
  struct pollsd p = {((Tls *)c)->s, POLLIN, 0};
  s32 r = net_poll(&p, 1, 40);
  if (r == 0) return MBEDTLS_ERR_SSL_WANT_READ;
  if (r < 0) return -1;
  r = net_recv(((Tls *)c)->s, b, n > 4096 ? 4096 : n, 0);
  return r == -EAGAIN ? MBEDTLS_ERR_SSL_WANT_READ : r < 0 ? -1 : r;
}
static void tls_close(Tls *t) {
  if (t->s < 0) return;
  mbedtls_ssl_close_notify(&t->ssl);
  net_close(t->s);
  t->s = -1;
  mbedtls_ssl_free(&t->ssl);
}
static bool want(int r) { return r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE; }

static bool tls_to(Tls *t, const char *host, int port, u32 *addr, volatile bool *quit) {
  t->s = -1; t->quit = quit;
  if (!*addr) {
    struct hostent *h = net_gethostbyname(host);
    if (!h || h->h_addrtype != AF_INET || !h->h_addr_list[0]) return false;
    memcpy(addr, h->h_addr_list[0], 4);
  }
  s32 s = net_socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
  if (s < 0) return false;
  struct sockaddr_in a = {0};
  a.sin_len = 8;
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = *addr;
  if (net_connect(s, (struct sockaddr *)&a, sizeof a) < 0) { net_close(s); *addr = 0; return false; }
  u32 one = 1;
  net_setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  t->s = s;
  mbedtls_ssl_init(&t->ssl);
  if (mbedtls_ssl_setup(&t->ssl, &conf) || mbedtls_ssl_set_hostname(&t->ssl, host)) { tls_close(t); return false; }
  mbedtls_ssl_set_bio(&t->ssl, t, bio_send, bio_recv, NULL);
  u32 t0 = ms();
  for (;;) {
    int r = mbedtls_ssl_handshake(&t->ssl);
    if (!r) return true;
    if (!want(r) || ms() - t0 > 15000 || (quit && *quit)) { SYS_Report("tls: -0x%x verify %x\n", -r, (unsigned)mbedtls_ssl_get_verify_result(&t->ssl)); tls_close(t); return false; }
  }
}
static bool tls_open(Tls *t, volatile bool *quit) { static u32 addr; return tls_to(t, ARCADE_HOST, ARCADE_PORT, &addr, quit); }   // (looked up once)
static bool tls_write(Tls *t, const void *b, int n) {
  const u8 *p = b;
  u32 t0 = ms();
  while (n > 0) {
    int r = mbedtls_ssl_write(&t->ssl, p, n);
    if (r > 0) { p += r; n -= r; }
    else if (!want(r) || ms() - t0 > 10000) return false;
  }
  return true;
}

// ---------- requests ----------
bool net_clock;
static double ahead;                          // the server's clock minus this Wii's, in milliseconds
double net_now(void) { return time(NULL) * 1000.0 + ahead; }
static void set_clock(const char *head) {     // from "date: fri, 01 jan 2027 09:43:00 gmt"
  static const char mon[] = "janfebmaraprmayjunjulaugsepoctnovdec";
  const char *d = strstr(head, "\ndate: ");
  int day, y, h, mi, s;
  char m[4];
  if (!d || sscanf(d + 7, "%*3c, %d %3s %d %d:%d:%d", &day, m, &y, &h, &mi, &s) != 6) return;
  const char *at = strstr(mon, m);
  if (!at) return;
  int mo = (at - mon) / 3 + 1;
  if (mo < 3) { mo += 12; y--; }
  double days = 365.0 * y + y / 4 - y / 100 + y / 400 + (153 * (mo - 3) + 2) / 5 + day - 719469;
  ahead = (days * 86400 + h * 3600 + mi * 60 + s - time(NULL)) * 1000;
  net_clock = true;
}
int http_json(const char *method, const char *path, const char *token, json_t *body, json_t **out) {
  if (out) *out = NULL;
  Tls t;
  char *b = body ? json_dumps(body, JSON_COMPACT) : NULL, *q = NULL, *buf = NULL;
  int status = 0, len = 0, cap = 8192;
  if (body) json_decref(body);
  if (!tls_open(&t, NULL)) { free(b); return 0; }
  q = malloc(1024 + (b ? strlen(b) : 0));
  int n = sprintf(q, "%s %s HTTP/1.1\r\nHost: %s\r\nOrigin: %s\r\nUser-Agent: TheArcade-Wii\r\nx-arcade-dev: %s\r\nAccept: application/json\r\nConnection: close\r\n",
                  method, path, ARCADE_HOST, ARCADE_ORIGIN, save.dev);
  if (token && *token) n += sprintf(q + n, "Authorization: Bearer %s\r\n", token);
  if (b) n += sprintf(q + n, "Content-Type: application/json\r\nContent-Length: %d\r\n\r\n%s", (int)strlen(b), b);
  else n += sprintf(q + n, "\r\n");
  if (tls_write(&t, q, n)) {
    buf = malloc(cap + 1);
    u32 t0 = ms();
    while (ms() - t0 < 15000 && cap < 2048 * 1024) {
      int r = mbedtls_ssl_read(&t.ssl, (u8 *)buf + len, cap - len);
      if (r > 0) { len += r; if (len == cap) buf = realloc(buf, (cap *= 2) + 1); }
      else if (!want(r)) break;
    }
    buf[len] = 0;
    char *h = strstr(buf, "\r\n\r\n");
    if (h && sscanf(buf, "HTTP/1.%*d %d", &status) == 1 && out) {
      *h = 0; h += 4;
      for (char *p = buf; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
      set_clock(buf);
      if (strstr(buf, "transfer-encoding: chunked")) {
        char *r = h, *w = h;
        for (;;) {
          char *e;
          long k = strtol(r, &e, 16);
          e = strstr(e, "\r\n");
          if (k <= 0 || !e || e + 2 + k > buf + len) break;
          memmove(w, e + 2, k); w += k; r = e + 2 + k + 2;
        }
        *w = 0;
      }
      *out = json_loads(h, 0, NULL);
    }
  }
  tls_close(&t);
  free(b); free(q); free(buf);
  return status;
}

// ---------- asking, without waiting ----------
#define ASKS 32
typedef struct { volatile int st; u32 no; char method[8], path[72], token[128]; json_t *body, *out; int status, tag; Answer fn; } Ask;     // st: 1 waiting, 2 going, 3 answered
static Ask asks[ASKS];
static void ask_job(void *a) { Ask *k = a; k->status = http_json(k->method, k->path, k->token, k->body, &k->out); k->st = 3; }
bool net_ask(const char *method, const char *path, bool as_player, json_t *body, Answer fn, int tag) {
  static u32 no;
  for (int i = 0; i < ASKS; i++) if (!asks[i].st) {
    Ask *k = &asks[i];
    memset(k, 0, sizeof *k);
    snprintf(k->method, sizeof k->method, "%s", method); snprintf(k->path, sizeof k->path, "%s", path);
    if (as_player) snprintf(k->token, sizeof k->token, "%s", save.token);
    k->body = body; k->fn = fn; k->tag = tag; k->no = ++no; k->st = 1;
    return true;
  }
  json_decref(body);
  return false;
}
void net_answers(void) {
  int going = 0;
  Ask *first = NULL;
  for (int i = 0; i < ASKS; i++) {
    Ask *k = &asks[i];
    if (k->st == 3) { Ask done = *k; k->st = 0; if (done.fn) done.fn(done.status, done.out, done.tag); json_decref(done.out); }
    else if (k->st == 2) going++;
    else if (k->st == 1 && (!first || (s32)(k->no - first->no) < 0)) first = k;
  }
  if (first && going < 2) { first->st = 2; job(ask_job, first); }       // two at a time: each secure connection is work for the Wii
}

int http_get(const char *host, int port, const char *path, bool (*fn)(void *, const char *, int), void *arg) {
  Tls t;
  u32 addr = 0;
  char q[1024], *buf;
  int status = 0, n = snprintf(q, sizeof q, "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: TheArcade-Wii\r\nConnection: close\r\n", path, host);
  if (n < 800 && !strcmp(host, ARCADE_HOST)) n += snprintf(q + n, sizeof q - n, "Origin: %s\r\nx-arcade-dev: %s\r\nAccept: application/json\r\n", ARCADE_ORIGIN, save.dev);
  if (n < (int)sizeof q) n += snprintf(q + n, sizeof q - n, "\r\n");
  if (n >= (int)sizeof q || !(buf = malloc(8193))) return 0;
  if (!tls_to(&t, host, port, &addr, NULL)) { free(buf); return 0; }
  int len = 0;
  bool body = false, chunked = false, ok = tls_write(&t, q, n);
  long left = 0;                               // of this chunk; the line with the next one's size comes at 0
  for (u32 heard = ms(); ok && ms() - heard < 15000;) {
    int r = mbedtls_ssl_read(&t.ssl, (u8 *)buf + len, 8192 - len);
    if (r <= 0) { if (want(r)) continue; break; }
    heard = ms();
    buf[len += r] = 0;
    char *p = buf, *end = buf + len;
    if (!body) {
      char *h = strstr(buf, "\r\n\r\n");
      if (!h) { if (len == 8192) break; continue; }
      *h = 0;
      if (sscanf(buf, "HTTP/1.%*d %d", &status) != 1) break;
      for (char *c = buf; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
      set_clock(buf);
      chunked = strstr(buf, "transfer-encoding: chunked") != NULL;
      body = true;
      p = h + 4;
    }
    if (!chunked) { ok = fn(arg, p, end - p); p = end; }
    while (ok && p < end) {
      if (left > 0) {
        int k = left < end - p ? left : end - p;
        ok = fn(arg, p, k);
        p += k; left -= k;
      } else {                                 // "\r\n" after the last chunk, then the size in hex
        char *s = p;
        while (s < end && (*s == '\r' || *s == '\n')) s++;
        char *e = memchr(s, '\n', end - s);
        if (!e) { if (end - p > 64) ok = false; break; }
        left = strtol(s, NULL, 16);
        p = e + 1;
        if (left <= 0) ok = false;             // the end
      }
    }
    len = end - p;
    memmove(buf, p, len);
  }
  tls_close(&t);
  free(buf);
  return status;
}
int http_stream(const char *path, bool (*fn)(void *, const char *, int), void *arg) { return http_get(ARCADE_HOST, ARCADE_PORT, path, fn, arg); }

// ---------- realtime channels ----------
typedef struct Msg { struct Msg *next; json_t *j; } Msg;
struct Chan {
  char topic[64], key[24];
  bool chat, live;
  char token[128];
  volatile ChanState st;
  volatile bool quit;
  volatile int http;
  mutex_t mx;
  Msg *in, **in_end, *out, **out_end;
};
static void push(Chan *c, Msg ***end, json_t *j) {
  Msg *m = malloc(sizeof *m);
  m->next = NULL; m->j = j;
  LWP_MutexLock(c->mx);
  **end = m; *end = &m->next;
  LWP_MutexUnlock(c->mx);
}
static json_t *pop(Chan *c, Msg **head, Msg ***end) {
  json_t *j = NULL;
  LWP_MutexLock(c->mx);
  Msg *m = *head;
  if (m) { *head = m->next; if (!*head) *end = head; j = m->j; free(m); }
  LWP_MutexUnlock(c->mx);
  return j;
}
static bool ws_send(Tls *t, int op, const char *d, int n) {
  u8 *f = malloc(n + 14), mask[4];
  int k = 2;
  rng(NULL, mask, 4);
  f[0] = 0x80 | op;
  if (n < 126) f[1] = 0x80 | n;
  else if (n < 65536) { f[1] = 0x80 | 126; f[2] = n >> 8; f[3] = n; k = 4; }
  else { f[1] = 0x80 | 127; memset(f + 2, 0, 4); f[6] = n >> 24; f[7] = n >> 16; f[8] = n >> 8; f[9] = n; k = 10; }
  memcpy(f + k, mask, 4); k += 4;
  for (int i = 0; i < n; i++) f[k + i] = d[i] ^ mask[i & 3];
  bool ok = tls_write(t, f, k + n);
  free(f);
  return ok;
}
static bool ws_hello(Chan *c, Tls *t, u8 *buf, int *len) {
  char q[1024], topic[192], acc[64], path[256], proto[192] = "";
  u8 nonce[16], k64[32], dig[20];
  size_t n;
  char *w = topic;
  for (const char *p = c->topic; *p && w < topic + 180; p++) {
    if ((*p | 32) >= 'a' && (*p | 32) <= 'z') *w++ = *p;
    else if ((*p >= '0' && *p <= '9') || *p == '-' || *p == '_') *w++ = *p;
    else w += sprintf(w, "%%%02X", (u8)*p);
  }
  *w = 0;
  rng(NULL, nonce, 16);
  mbedtls_base64_encode(k64, sizeof k64, &n, nonce, 16);
  if (c->chat) {
    snprintf(path, sizeof path, "/chat/ws?u=%.16s&n=Guest", c->key);
    snprintf(proto, sizeof proto, "Sec-WebSocket-Protocol: arcade%s%s\r\n", c->token[0] ? ", " : "", c->token);
  } else if (c->live) {
    snprintf(path, sizeof path, "/acct/ws");
    snprintf(proto, sizeof proto, "Sec-WebSocket-Protocol: arcade, %s\r\n", c->token);
  } else snprintf(path, sizeof path, "/ws?topic=%s&key=%s", topic, c->key);
  int l = snprintf(q, sizeof q, "GET %s HTTP/1.1\r\nHost: %s\r\nOrigin: %s\r\nUser-Agent: TheArcade-Wii\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %s\r\n%s\r\n",
                   path, ARCADE_HOST, ARCADE_ORIGIN, k64, proto);
  if (!tls_write(t, q, l)) return false;
  u32 t0 = ms();
  *len = 0;
  while (ms() - t0 < 10000 && !c->quit && *len < 4000) {
    int r = mbedtls_ssl_read(&t->ssl, buf + *len, 1);          // a byte at a time: what follows the headers is frames
    if (r == 1) {
      buf[++*len] = 0;
      if (*len >= 4 && !memcmp(buf + *len - 4, "\r\n\r\n", 4)) {
        int st = 0;
        sscanf((char *)buf, "HTTP/1.%*d %d", &st);
        if (st != 101) { c->http = st; return false; }
        mbedtls_sha1_context h;
        mbedtls_sha1_init(&h);
        mbedtls_sha1_starts_ret(&h);
        mbedtls_sha1_update_ret(&h, k64, strlen((char *)k64));
        mbedtls_sha1_update_ret(&h, (const u8 *)"258EAFA5-E914-47DA-95CA-C5AB0DC85B11", 36);
        mbedtls_sha1_finish_ret(&h, dig);
        mbedtls_base64_encode((u8 *)acc, sizeof acc, &n, dig, 20);
        *len = 0;
        return strstr((char *)buf, acc) != NULL;
      }
    } else if (!want(r)) return false;
  }
  return false;
}
#ifdef TRACE
#define PING_MS 7000           // the emulator runs slowly, and the server drops whoever is quiet for 90 s
#else
#define PING_MS 25000
#endif
static void chan_main(void *arg) {
  Chan *c = arg;
  Tls t;
  int cap = 16384, len = 0, mlen = 0, mcap = 0;
  u8 *buf = malloc(cap);
  char *msg = NULL;                           // a message that came in pieces
  for (u32 t0 = ms(); state != NET_UP && !c->quit && state != NET_FAILED && ms() - t0 < 25000;) usleep(50000);
  if (state == NET_UP && !c->quit && tls_open(&t, &c->quit)) {
    if (ws_hello(c, &t, buf, &len)) {
      if (c->live) c->st = CH_JOINED;
      u32 ping = ms(), heard = ping;
      bool ok = true;
      while (ok) {
        json_t *j;
        while (ok && (j = pop(c, &c->out, &c->out_end))) {
          char *s = json_dumps(j, JSON_COMPACT);
          json_decref(j);
          ok = s && ws_send(&t, 1, s, strlen(s));
          free(s);
        }
        if (c->quit) { ws_send(&t, 8, "\x03\xe8", 2); break; }
        if (ms() - ping > PING_MS) { ping = ms(); ok = ok && (c->live ? ws_send(&t, 9, "", 0) : ws_send(&t, 1, "ping", 4)); }
        if (ms() - heard > 70000) break;
        int r = mbedtls_ssl_read(&t.ssl, buf + len, cap - len);
        if (r > 0) { len += r; heard = ms(); } else if (!want(r)) break;
        // take every whole frame out of the buffer
        int at = 0;
        while (ok && len - at >= 2) {
          u8 *f = buf + at;
          int op = f[0] & 15, h = 2;
          u32 n = f[1] & 127;
          if (n == 126) { if (len - at < 4) break; n = f[2] << 8 | f[3]; h = 4; }
          else if (n == 127) { if (len - at < 10) break; n = f[6] << 24 | f[7] << 16 | f[8] << 8 | f[9]; h = 10; }
          if (n > 512 * 1024 || f[1] & 128) { ok = false; break; }
          if (h + (int)n > len - at) { if (h + (int)n > cap) { memmove(buf, f, len - at); len -= at; at = 0; cap = h + n + 1024; buf = realloc(buf, cap); } break; }
          if (op == 8) ok = false;
          else if (op == 9) ok = ws_send(&t, 10, (char *)f + h, n);
          else if (op <= 1) {
            if (mlen + (int)n + 1 > mcap) msg = realloc(msg, mcap = mlen + n + 1024);
            memcpy(msg + mlen, f + h, n); mlen += n;
            if (f[0] & 128) {
              json_t *m = json_loadb(msg, mlen, 0, NULL);
              mlen = 0;
              if (m) {
                const char *ty = json_string_value(json_object_get(m, "t"));
                if (ty && (!strcmp(ty, "joined") || !strcmp(ty, "hello"))) c->st = CH_JOINED;
                push(c, &c->in_end, m);
              }
            }
          }
          at += h + n;
        }
        if (at) { memmove(buf, buf + at, len - at); len -= at; }
      }
    }
    tls_close(&t);
  }
  free(buf); free(msg);
  c->st = CH_LOST;
  while (!c->quit) usleep(50000);             // the game still holds it
  json_t *j;
  while ((j = pop(c, &c->in, &c->in_end)) || (j = pop(c, &c->out, &c->out_end))) json_decref(j);
  LWP_MutexDestroy(c->mx);
  free(c);
}
static Chan *chan_start(Chan *c) {
  net_begin();
  c->in_end = &c->in; c->out_end = &c->out;
  LWP_MutexInit(&c->mx, false);
  job(chan_main, c);
  return c;
}
Chan *chan_open(const char *topic, const char *key) {
  Chan *c = calloc(1, sizeof *c);
  snprintf(c->topic, sizeof c->topic, "%s", topic);
  snprintf(c->key, sizeof c->key, "%s", key);
  return chan_start(c);
}
Chan *chan_open_chat(const char *token) {
  Chan *c = calloc(1, sizeof *c);
  c->chat = true;
  rand_id(c->key, 12);
  snprintf(c->token, sizeof c->token, "%s", token);
  return chan_start(c);
}
Chan *chan_open_live(const char *token) {
  Chan *c = calloc(1, sizeof *c);
  c->live = true;
  snprintf(c->token, sizeof c->token, "%s", token);
  return chan_start(c);
}
ChanState chan_state(Chan *c) { return c->st; }
int chan_http(Chan *c) { return c->http; }
json_t *chan_recv(Chan *c) { return pop(c, &c->in, &c->in_end); }
void chan_send(Chan *c, json_t *m) { push(c, &c->out_end, m); }
void chan_close(Chan *c) { if (c) c->quit = true; }
