#include "scenes/meter_watch.h"

#include <utility>

std::string MeterWatch::update(const std::optional<Meters>& now) {
  const std::string was = std::exchange(last_, MeterWatch::now(now));
  return was.empty() || was == last_ ? "" : last_;
}

std::string MeterWatch::now(const std::optional<Meters>& meters) { return !meters ? "" : meters->open ? "wall.open" : meters->black() ? "meters.black" : "meters.running"; }
