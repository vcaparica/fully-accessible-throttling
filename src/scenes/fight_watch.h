#pragma once
#include <optional>

#include "game/game_state.h"

const char* rider_key(int rider);  // 0 to 8

struct FightNews {
  const char* rider = nullptr;    // key of the rider's name, once per appearance
  std::optional<bool> in_reach;   // only when it changes
};

// The game lets Ben strike only in the parts of a ride where the opponent is fully alongside, and never at Father Torque.
bool can_strike(const std::optional<Fight>& fight, int part);

bool sound_wanted(bool in_reach, bool foe_can_fight, bool game_in_front, bool menu_open);

// Turns the state of a bike fight into the moments worth telling.
class FightWatch {
 public:
  FightNews update(const std::optional<Fight>& fight);
  bool in_reach() const { return in_reach_; }

 private:
  std::optional<int> last_rider_;
  bool in_reach_ = false;
};
