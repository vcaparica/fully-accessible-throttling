#pragma once
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

// Lines on their way from the game's thread to the mod's, and whether the player has skipped what was said before them.
class LineBox {
 public:
  using Line = std::vector<uint8_t>;
  struct Taken {
    bool skipped = false, scene = false;  // scene: all of it, not only a line
    std::vector<Line> lines;  // only those that came after the skip
  };

  void add(Line line) {
    std::scoped_lock hold(lock_);
    if (now_.lines.size() < 100) now_.lines.push_back(std::move(line));  // nobody takes them if the mod has stopped
  }
  void skip(bool scene = false) {
    std::scoped_lock hold(lock_);
    now_ = {.skipped = true, .scene = scene || now_.scene, .lines = {}};
  }
  Taken take() {
    std::scoped_lock hold(lock_);
    return std::exchange(now_, {});
  }

 private:
  std::mutex lock_;
  Taken now_;
};
