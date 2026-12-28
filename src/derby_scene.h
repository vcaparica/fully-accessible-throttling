#pragma once
#include <cstdint>
#include <map>

#include "core/mod_text.h"
#include "game/game_state.h"
#include "ride_sounds.h"
#include "scenes/derby_watch.h"

// Everything told and sounded in the derby's arena.
class DerbyScene {
 public:
  DerbyScene(const ModText& words, const ModText& rooms, RideSounds& sounds) : words_(words), rooms_(rooms), watch_(words), sounds_(sounds) {}
  // listening: the game is in front and no menu is open.
  void update(const GameState& state, bool menu_open, bool listening, int loudness);

 private:
  const ModText &words_, &rooms_;
  DerbyWatch watch_;
  Warnings warnings_;
  RideSounds& sounds_;
  std::map<int, bool> down_;
  bool told_no_sound_ = false;
  uint64_t place_told_ = 0;
};
