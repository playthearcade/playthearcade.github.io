// The Internet: secure requests, and the arcade's realtime channels (WebSockets), each on its own thread so games never wait.
#pragma once
#include <gctypes.h>
#include <jansson.h>
#include <stdbool.h>

#define TITLE_ID 0x000100014152435aULL        // ARCZ
// What the Wii calls itself to the server. It isn't a website, so it doesn't claim to be one: the server has to list it.
#define ARCADE_ORIGIN "wii://the-arcade"

typedef enum { NET_OFF, NET_STARTING, NET_UP, NET_FAILED } NetState;
NetState net_state(void);
void net_begin(void);                         // start connecting (again)
void rand_bytes(void *b, int n);
void rand_id(char *out, int n);               // n random letters and digits, and a 0

double net_now(void);                         // the time by the server's clock, in milliseconds since 1970
// one request, waiting for the answer: call it from a job. Returns the HTTP status, or 0 if the server can't be reached.
int http_json(const char *method, const char *path, const char *token, json_t *body, json_t **out);
// the same, but the answer's body arrives in pieces, as it comes in; fn returns false to stop early
int http_stream(const char *path, bool (*fn)(void *arg, const char *b, int n), void *arg);
int http_get(const char *host, int port, const char *path, bool (*fn)(void *arg, const char *b, int n), void *arg);   // from somewhere else, which is told nothing about the player
void job(void (*fn)(void *), void *arg);      // run fn on a thread of its own
// the easy way to ask the server something: answer is called from net_answers(), on the main thread. signed: as the signed-in player
typedef void (*Answer)(int status, json_t *out, int tag);      // out is only there during the call
bool net_ask(const char *method, const char *path, bool as_player, json_t *body, Answer answer, int tag);   // false: too much waiting already
void net_answers(void);                       // once a frame
extern bool net_clock;                        // net_now() has the server's time, not just this Wii's

typedef enum { CH_JOINING, CH_JOINED, CH_LOST } ChanState;
typedef struct Chan Chan;
Chan *chan_open(const char *topic, const char *key);
Chan *chan_open_chat(const char *token);     // the website's Global chat
Chan *chan_open_live(const char *token);     // the account's own updates: messages, friends
ChanState chan_state(Chan *c);
int chan_http(Chan *c);                       // the status the server refused with, if it did
json_t *chan_recv(Chan *c);                   // the next message, or NULL
void chan_send(Chan *c, json_t *m);           // takes m over
void chan_close(Chan *c);
