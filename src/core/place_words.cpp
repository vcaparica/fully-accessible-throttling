#include "core/place_words.h"

#include <algorithm>

namespace {
// Of a screen that is 320 wide and 200 high.
constexpr int kHere = 16, kFar = 160, kLevel = 24;
}  // namespace

std::string place_words(int ben_x, int ben_y, const Thing& thing, const ModText& words) {
  const int side = ben_x - std::clamp(ben_x, thing.x, thing.x + thing.width);  // above 0: it is to the left
  const int depth = thing.y + thing.height - ben_y;                           // above 0: it is nearer the front
  std::string text;
  auto add = [&](const char* key) { text += (text.empty() ? "" : ", ") + words.get(key); };
  if (std::abs(side) >= kHere) add(side > 0 ? "place.left" : "place.right");
  if (std::abs(side) >= kFar) add("place.far");
  if (std::abs(depth) > kLevel) add(depth > 0 ? "place.front" : "place.back");
  if (text.empty()) add("place.here");
  return text;
}
