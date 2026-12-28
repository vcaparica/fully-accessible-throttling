#pragma once
#include "core/key_box.h"

// Puts the box between Windows and the game's window. To be called often: the window can change.
void watch_keys(KeyBox& box);
