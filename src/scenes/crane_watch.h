#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "core/mod_text.h"
#include "game/game_state.h"

struct Yard {
  int room = 0;
  bool on_ground = false;  // Ben was last below the crane, not in its cab
  bool meat = false;       // the dog has it
  bool dog_here = false;   // in the same room as Ben
};

// Tells what the dog does. Gives the key of the mod's own words, or nothing.
class YardWatch {
 public:
  std::string update(const Yard& now);

 private:
  std::optional<Yard> before_;
  bool may_chase_ = false;  // Ben has just come from the ground
};

// Tells what the crane's controls have done, when it stands still again.
class CraneWatch {
 public:
  // The words may change their content with the language, but not their place.
  explicit CraneWatch(const ModText& words) : words_(words) {}
  // pulled: the control just used from the keyboard, 1 to 8. Empty when there is nothing to say.
  std::string update(const std::optional<Crane>& crane, std::optional<int> pulled, int64_t now_ms);
  std::string now(const Crane& crane) const;  // for the key D

 private:
  std::string side(const Cell& from, const Cell& to) const;
  std::string below(const Crane& crane) const;

  const ModText& words_;
  std::optional<Crane> told_, last_;
  std::optional<int> pulled_;
  std::optional<int64_t> still_since_;
  int64_t pulled_at_ = 0;
  bool busy_ = false;  // the game has answered the control
};
