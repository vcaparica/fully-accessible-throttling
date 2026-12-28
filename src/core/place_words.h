#pragma once
#include <string>

#include "core/mod_text.h"
#include "core/things.h"

// Where a thing is, from where Ben stands: "à esquerda, longe, mais ao fundo".
std::string place_words(int ben_x, int ben_y, const Thing& thing, const ModText& words);
