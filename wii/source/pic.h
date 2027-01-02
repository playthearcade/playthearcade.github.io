// Pictures that come from the Internet: JPEGs, decoded into textures.
#pragma once
#include "gfx.h"

typedef struct { Tex t; void *data; int bytes; } Pic;
// From a data: address, as the server sends them. Slow (up to a tenth of a second), so call these from a job.
// NULL if it isn't a picture this can read, or there's no room for more.
Pic *pic_poster(const char *data_url);
Pic *pic_avatar(const char *data_url);               // small and round
void pic_free(Pic *p);
char *pic_encode(const u8 *rgb, int w, int h);        // as a data: address; free it
// a whole screen's picture from a pack, kept until pic_field_free (there's one at a time)
bool pic_field(Tex *t, const void *jpg, int len);
void pic_field_free(Tex *t);
