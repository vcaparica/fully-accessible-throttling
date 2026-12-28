#pragma once
#include <cstdint>
#include <vector>

// Notices the things that a room begins to show while the player is in it.
class DrawnWatch {
 public:
  std::vector<int> update(int room, std::vector<int> drawn, int64_t now_ms);

 private:
  int room_ = -1;
  int64_t entered_ = 0;
  std::vector<int> before_;  // sorted
};
