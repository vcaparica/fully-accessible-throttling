#include "scenes/ramp_watch.h"

#include <utility>

namespace {
// The road in the cave, the curve, the fortress, and the riders' meeting after the ramp is lost.
bool in_cave(int room) { return (room >= 48 && room <= 50) || room == 143; }
}  // namespace

std::string RampWatch::update(const RampSigns& now) {
  const RampSigns before = std::exchange(before_, now).value_or(now);
  if (!in_cave(before.room) || !in_cave(now.room)) return {};  // a saved game may have been loaded
  if (now.won) return before.won ? "" : "ramp.won";
  if (now.clearing && !before.clearing) return "ramp.clearing";
  if (now.tied && !before.tied) return "ramp.tied";
  if (now.brought_down && !before.brought_down) return "ramp.down";
  if (before.brought_down && !now.brought_down) return "ramp.lost";
  return {};
}

std::string RampWatch::now(const RampSigns& now) { return in_cave(now.room) && now.tied && !now.won ? "ramp.tied" : ""; }
