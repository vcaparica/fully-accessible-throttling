#pragma once
#include <algorithm>
#include <vector>

#include "core/things.h"

// After a change of room, the game shows the old room's things for a moment. No thing is in two rooms.
class FreshList {
 public:
  bool is_fresh(int room, const std::vector<Thing>& things) {
    if (room != room_) before_ = std::move(now_), now_.clear(), room_ = room;
    const bool old = std::ranges::any_of(things, [&](const Thing& t) { return std::ranges::find(before_, t.id) != before_.end(); });
    if (old) return false;
    now_.clear();
    for (const Thing& t : things) now_.push_back(t.id);
    return true;
  }

 private:
  int room_ = -1;
  std::vector<int> before_, now_;
};
