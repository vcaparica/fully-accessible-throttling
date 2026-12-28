#pragma once
#include <utility>

// Notices that the game takes the controls away where the player had them: a scene begins.
class ControlWatch {
 public:
  bool update(int room, bool control) {
    const bool lost = std::exchange(had_, control) && !control && room == room_;
    room_ = room;
    return lost;
  }

 private:
  int room_ = -1;
  bool had_ = false;
};
