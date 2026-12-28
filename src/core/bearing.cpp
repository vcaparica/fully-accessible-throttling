#include "core/bearing.h"

#include <cmath>
#include <cstdlib>
#include <numbers>

Bearing bearing(int x, int y, int heading, int to_x, int to_y) {
  if (x == to_x && y == to_y) return {};
  const double way = std::atan2(y - to_y, to_x - x) * 180 / std::numbers::pi;  // as the heading is counted
  int angle = (heading - static_cast<int>(std::lround(way))) % 360;
  if (angle > 180) angle -= 360;
  if (angle <= -180) angle += 360;
  return {angle, static_cast<int>(std::lround(std::hypot(to_x - x, to_y - y)))};
}

bool straight_at(const Bearing& b, int reach) { return std::abs(b.angle) < 90 && b.distance * std::sin(std::abs(b.angle) * std::numbers::pi / 180) <= reach; }

std::string side_words(const Bearing& b, int reach, const ModText& words) {
  const int off = std::abs(b.angle);
  if (straight_at(b, reach)) return words.get("side.straight");
  const std::string along = off <= 67 ? words.get("side.ahead") : off > 112 ? words.get("side.behind") : "";
  // One tap of Left or Right turns the car by ten degrees.
  const int taps = (off + 5) / 10;
  const std::string side = b.angle > 0 ? "taps.right." : "taps.left.";
  const std::string turn = taps > 1 ? words.get(side + "many", {std::to_string(taps)}) : words.get(side + (taps ? "one" : "less"));
  return along + (along.empty() ? "" : ", ") + turn;
}

std::string distance_words(const Bearing& b, const ModText& words) {
  if (b.distance < kCarLength * 6 / 5 + 1) return words.get("distance.touching");
  const int cars = (b.distance + kCarLength / 2) / kCarLength;
  return cars == 1 ? words.get("distance.one") : words.get("distance.many", {std::to_string(cars)});
}
