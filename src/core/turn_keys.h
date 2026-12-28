#pragma once
#include <cstdint>
#include <deque>
#include <mutex>

// Left and Right in the derby. The game looks at the keys every 108 ms and turns the car one step for each look
// that finds one down, so a quick press could be missed and a longer one count twice. Here each press is one step.
class TurnKeys {
 public:
  void pressed(bool right, int64_t now_ms);  // from the game's window; not when Windows repeats the key
  // What the game is to be told in this look. held: what it would have seen.
  bool down(bool right, bool held, int64_t now_ms);

 private:
  struct Press {
    bool right;
    int64_t when;
  };
  std::mutex lock_;
  std::deque<Press> waiting_;
  int64_t last_[2] = {-1000, -1000};  // when each was pressed, left first
  int64_t look_ = -1000;              // when the game began to look
  int step_ = -1;                     // what this look answers a press with: 0 left, 1 right, -1 nothing
};
