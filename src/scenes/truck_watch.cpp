#include "scenes/truck_watch.h"

#include <utility>

namespace {
constexpr int kAbyss = 174;
constexpr int64_t kFreeAgain = 500;  // when Ben takes the cane he seems free for a moment
std::string hold(int n) { return n >= 1 && n <= 3 ? "abyss.hold" + std::to_string(n) : ""; }
}  // namespace

std::string TruckWatch::update(const std::optional<Truck>& now, int64_t at) {
  const auto was = std::exchange(before_, now);
  if (!was || !now || was->room != now->room) return cane_away_ = false, "";
  if (now->room == kAbyss && now->hold != was->hold) return now->hold ? hold(now->hold) : "abyss.up";
  if (now->cane_out && !was->cane_out) return cane_away_ = false, "truck.cane.out";
  if (was->cane_out && !now->cane_out) cane_away_ = true, free_since_ = at;
  if (!now->free) free_since_ = at;
  if (cane_away_ && at - free_since_ >= kFreeAgain) {
    cane_away_ = false;
    if (!now->cane_taken) return "truck.cane.back";
  }
  if (now->fan_seen && !was->fan_seen) return "truck.fan";
  return {};
}

std::string TruckWatch::now(const std::optional<Truck>& t) {
  if (!t) return {};
  if (t->room == kAbyss) return hold(t->hold);
  return t->cane_out ? "truck.cane.out" : t->fan_seen && !t->fan_stopped ? "truck.fan" : "";
}
