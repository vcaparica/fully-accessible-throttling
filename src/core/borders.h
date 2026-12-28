#pragma once
#include <string>

// Names the part of the arena's border that Ben has come to. Gives the key of the mod's own words, or nothing.
class Borders {
 public:
  std::string update(int x, int y);
  static std::string area(int x, int y);  // of the nine parts of the arena, for whoever asks

 private:
  std::string said_;
  int row_ = -1, column_ = -1;  // while at a border
  bool at_left_ = false, at_right_ = false, at_top_ = false, at_bottom_ = false;
};
