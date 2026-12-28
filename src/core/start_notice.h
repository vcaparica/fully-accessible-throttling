#pragma once
#include <cstdint>
#include <string>

#include "core/mod_text.h"

// When to say that the mod is off: only once the game's window has been in front for a
// while, because the screen reader announces the window first, and then once more.
class StartNotice {
 public:
  bool due(bool in_front, int64_t now_ms);
  bool finished() const { return said_ == 2; }

 private:
  int64_t front_since_ = -1;
  int said_ = 0;
};

// The first thing the player hears from the mod.
std::string greeting(const ModText& words, bool dialogue_on);
