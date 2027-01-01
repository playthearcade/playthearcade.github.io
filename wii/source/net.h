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

// one request, waiting for the answer: call it from a job. Returns the HTTP status, or 0 if the server can't be reached.
int http_json(const char *method, const char *path, const char *token, json_t *body, json_t **out);
void job(void (*fn)(void *), void *arg);      // run fn on a thread of its own

typedef enum { CH_JOINING, CH_JOINED, CH_LOST } ChanState;
typedef struct Chan Chan;
Chan *chan_open(const char *topic, const char *key);
Chan *chan_open_chat(const char *token);     // the website's Global chat
ChanState chan_state(Chan *c);
int chan_http(Chan *c);                       // the status the server refused with, if it did
json_t *chan_recv(Chan *c);                   // the next message, or NULL
void chan_send(Chan *c, json_t *m);           // takes m over
void chan_close(Chan *c);
