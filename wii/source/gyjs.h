// Gamble Your Life Away: its page's own code, running here.
#pragma once
#include "gy3d.h"
#include "input.h"
bool js_open(const char *code, int len);           // takes seconds: not on the main thread
extern volatile float js_got;                       // how far that is, 0 to 1
typedef struct { float dt, x, y, sx, sy; bool ptr; u32 down, held, repeat; } Turn;
bool js_frame(const Turn *t);                       // moves everything on; false: it's over, go back to the shelf
void js_ui(void);                                   // and draws the panels
void js_close(void);
extern char js_err[300];
