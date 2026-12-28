#include "core/reach.h"

namespace {
// The game's own table, at a60d90 and a60da0 in the program.
constexpr int kLowest[] = {80, 40, 80, 40, 80, 80, 40, 50}, kHighest[] = {135, 125, 130, 125, 120, 104, 104, 104};
constexpr int kNone = -1, kHand = 6;
}  // namespace

bool in_reach(int weapon, int ben_x, int foe_x) {
  if (weapon == kNone) weapon = kHand;
  if (weapon < 0 || weapon > 7) return false;
  const int distance = foe_x - ben_x;
  return distance >= kLowest[weapon] && distance <= kHighest[weapon];
}

bool too_near(int weapon, int ben_x, int foe_x) {
  if (weapon == kNone) weapon = kHand;
  return weapon >= 0 && weapon <= 7 && foe_x - ben_x < kLowest[weapon];
}
