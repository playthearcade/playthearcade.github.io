// Newer versions of The Arcade: looked for on GitHub once each time it starts, and saved to the SD card if the player says yes.
#pragma once
#include <stdbool.h>
extern const char app_version[];
void update_check(bool asked);                // asked: the player pressed the button, so say what was found either way
bool update_showing(void);                    // its window is open: block what's behind it
void update_window(void);                     // draw that last
void update_finish(void);                     // before leaving: let go of the SD card safely
