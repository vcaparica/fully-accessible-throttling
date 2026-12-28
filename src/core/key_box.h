#pragma once
#include <mutex>
#include <optional>
#include <vector>

enum class Key { Left, Up, Right, Down, Enter, Escape, Look, Mouth, Kick, Hands, Walk, Carried, Describe, One, Two, Three, Four, Five, Six, Seven, Eight, Nine, StepLeft, StepUp, StepRight, StepDown };

enum class Skip { None, Line, Scene };

// Which keys the mod keeps for itself. The game's thread asks for each key; the mod's thread takes them.
class KeyBox {
 public:
  void keep(bool ours, bool escape_too, bool digits_too = false, bool steps_too = false);  // steps: Shift with an arrow
  // True: the game must not see it. codes are those of Windows.
  bool down(int code, bool repeated, bool with_control, bool with_shift = false);
  bool up(int code);
  bool character() const;  // the one that Windows makes out of the last key pressed
  std::vector<Key> take();
  Skip take_skip();  // the player has skipped a line or a scene in the game

 private:
  mutable std::mutex lock_;
  bool ours_ = false, escape_ = false, digits_ = false, steps_ = false, last_kept_ = false;
  Skip skip_ = Skip::None;
  std::vector<int> held_;  // kept while going down, so their going up is kept as well
  std::vector<Key> pressed_;
};
