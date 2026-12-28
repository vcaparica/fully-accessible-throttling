#include "scenes/meter_watch.h"

#include "doctest.h"

namespace {
std::string between(std::array<int, 4> a, std::array<int, 4> b) {
  MeterWatch watch;
  CHECK(watch.update(Meters{a}).empty());
  return watch.update(Meters{b});
}
}  // namespace

TEST_CASE("the meters tell when they turn black and when they light up again") {
  CHECK(between({1, 3, 3, 3}, {3, 3, 3, 3}) == "meters.black");
  CHECK(between({3, 3, 3, 3}, {3, 3, 3, 5}) == "meters.running");
  CHECK(between({1, 1, 1, 1}, {1, 1, 1, 3}).empty());
  CHECK(between({3, 3, 3, 3}, {3, 3, 3, 3}).empty());
}

TEST_CASE("coming back to the wall is no change") {
  MeterWatch watch;
  watch.update(Meters{{3, 3, 3, 3}});
  CHECK(watch.update(std::nullopt).empty());
  CHECK(watch.update(Meters{{1, 1, 1, 1}}).empty());
  CHECK(MeterWatch::now(std::nullopt).empty());
  CHECK(MeterWatch::now(Meters{{3, 3, 3, 3}}) == "meters.black");
  CHECK(MeterWatch::now(Meters{{1, 3, 5, 3}}) == "meters.running");
}

TEST_CASE("the wall opens, and from then on the meters no longer matter") {
  MeterWatch watch;
  watch.update(Meters{{3, 3, 3, 3}});
  CHECK(watch.update(Meters{{3, 3, 3, 3}, true}) == "wall.open");
  CHECK(watch.update(Meters{{1, 1, 1, 1}, true}).empty());
  CHECK(MeterWatch::now(Meters{{3, 3, 3, 3}, true}) == "wall.open");
}
