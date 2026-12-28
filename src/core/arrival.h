#pragma once
#include <cstdint>

// When to say where Ben is: once in each room, when the player has had the controls for a moment,
// and again after a film or a long scene elsewhere: a sign that the controls are back.
class Arrival {
 public:
  bool update(int room, bool usual_controls, uint64_t now, bool film = false);
  bool done(int room) const { return room == said_; }

 private:
  int said_ = -1, last_ = -1;
  uint64_t since_ = 0, left_ = 0;
  bool had_ = false;
};
