// The desktop look's own screens (see "Force desktop UI" in the settings).
#pragma once
#include "shop.h"
void desk_menu(int active, float w);          // the menu down the left
// the Games page; returns the game to show the page of, or -1. fx, fy, fw: where its picture was
int  desk_home(Tex *pics, bool behind, float *fx, float *fy, float *fw);
