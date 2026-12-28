#include "core/arrival.h"

bool Arrival::update(int room, bool usual_controls, uint64_t now, bool film) {
  constexpr uint64_t kMoment = 300, kLong = 20000;
  if (film) said_ = -1;
  if (room == said_ && last_ != said_ && now - left_ >= kLong) said_ = -1;  // after a long scene, a sign that the controls are back
  if (room != said_ && last_ == said_) left_ = now;
  if (!usual_controls || !had_ || room != last_) since_ = now;
  last_ = room;
  had_ = usual_controls;
  if (room == said_ || !had_ || now - since_ < kMoment) return false;
  said_ = room;
  return true;
}
