#include "scenes/stadium_watch.h"

#include <cstdlib>

namespace {
constexpr int kStadium = 56;
constexpr std::pair<int, int> kRamming{275, 37};  // where the car stands against the wreck
constexpr int64_t kSameRamming = 4000;
constexpr int kBackX = 262, kEnoughWay = 8;
}  // namespace

std::string StadiumWatch::update(const StadiumSigns& now, int64_t at) {
  if (now.room != kStadium) {
    before_.reset();
    return {};
  }
  if (!before_) {
    before_ = now, ran_ = false, heading_for_ = 0, backed_off_ = true;
    if (now.car) turned_at_ = *now.car;
    return {};
  }
  const StadiumSigns was = *before_;
  before_ = now;
  if (now.on_roof != was.on_roof) {
    ran_ = !now.on_roof;
    return now.on_roof ? "stadium.on" : "stadium.off";
  }
  if (now.burning && !was.burning) return "stadium.fire";
  if (now.burning >= 5 && was.burning < 5 && now.burning < 10) return "stadium.spreads";
  if (!now.car) return {};
  if (!was.car) turned_at_ = *now.car;
  const auto [x, y] = *now.car;
  if (*now.car == kRamming && was.car != now.car) {
    const bool again = at - rammed_ < kSameRamming, caught = std::exchange(ran_, false);
    rammed_ = at, backed_off_ = false, heading_for_ = 0;
    return again ? "" : caught ? "stadium.caught" : "stadium.rams";
  }
  if (!backed_off_) {
    if (x > kBackX) return {};
    backed_off_ = true, turned_at_ = *now.car;
    return "stadium.backs";
  }
  // To and fro in front of the wreck, which lies above.
  const int way = y - turned_at_.second;
  if ((way > 0) == (heading_for_ < 0) && way && heading_for_) turned_at_ = *now.car;  // still going the same way
  if (std::abs(way) < kEnoughWay || (way > 0 ? -1 : 1) == heading_for_) return {};
  heading_for_ = way > 0 ? -1 : 1, turned_at_ = *now.car;
  return heading_for_ < 0 ? "stadium.away" : "stadium.closer";
}

std::string StadiumWatch::now(const StadiumSigns& now) {
  if (now.room != kStadium) return {};
  if (now.on_roof) return "stadium.now.on";
  if (now.car) return "stadium.now.car";
  return now.burning && now.burning < 10 ? "stadium.now.fire" : "";
}
