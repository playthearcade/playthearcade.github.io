#pragma once
#include "ui.h"
void chat_scene(void);
void shop_leave(void);                    // ask whether to go back to the Wii Menu
void chat_leave(void);
void social_scene(void);
void social_open(int what);               // 0: the posts, 1: friends and messages
int  social_where(void);
void social_badge(float x, float y);      // how many unread messages, if any
float menu_width(Scene s);               // in the desktop look: how much of this screen the menu on the left takes, 0 if it has none
void menu_draw(Scene now, float w);
void account_scene_from(Scene back);      // sign in, sound and so on; then back to where it was opened
