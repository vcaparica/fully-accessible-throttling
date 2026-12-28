#pragma once
#include <cstdint>
#include <set>
#include <vector>

// The truck's computer goes on saying the same lines for as long as its monitor is open, and into the film after it.
// They are heard from the game itself; the screen reader says each of them once.
class AlarmLines {
 public:
  using Line = std::vector<uint8_t>;
  // Takes out of lines what the alarm has said already.
  void filter(std::vector<Line>& lines, int room);

 private:
  std::set<Line> said_;
};
