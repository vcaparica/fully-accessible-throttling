#include "scenes/truck_watch.h"

#include "doctest.h"

namespace {
std::string between(Truck a, Truck b) {
  if (!a.room) a.room = b.room = 70;
  TruckWatch watch;
  CHECK(watch.update(a, 0).empty());
  const auto now = watch.update(b, 0);
  return now.empty() ? watch.update(b, 600) : now;
}
}  // namespace

TEST_CASE("the cane and the fan are told when they come into sight") {
  CHECK(between({}, {.cane_out = true}) == "truck.cane.out");
  CHECK(between({.cane_out = true}, {}) == "truck.cane.back");
  CHECK(between({.cane_out = true}, {.cane_taken = true}).empty());  // the game's own lines tell it
  CHECK(between({}, {.fan_seen = true}) == "truck.fan");
}

TEST_CASE("over the abyss it is told where Ben hangs") {
  CHECK(between({.room = 174}, {.room = 174, .hold = 2}) == "abyss.hold2");
  CHECK(between({.room = 174, .hold = 2}, {.room = 174, .hold = 3}) == "abyss.hold3");
  CHECK(between({.room = 174, .hold = 2}, {.room = 174}) == "abyss.up");
}

TEST_CASE("another part of the chase, or the same begun again, is no news") {
  CHECK(between({.room = 70, .fan_seen = true}, {.room = 99}).empty());
  CHECK(between({.room = 170, .hold = 2}, {.room = 174}).empty());
  TruckWatch watch;
  watch.update(Truck{.room = 174, .hold = 1}, 0);
  watch.update(std::nullopt, 0);
  CHECK(watch.update(Truck{.room = 174}, 0).empty());
}

TEST_CASE("D on the truck") {
  CHECK(TruckWatch::now(std::nullopt).empty());
  CHECK(TruckWatch::now(Truck{.room = 70}).empty());
  CHECK(TruckWatch::now(Truck{.room = 70, .fan_seen = true}) == "truck.fan");
  CHECK(TruckWatch::now(Truck{.room = 70, .fan_seen = true, .fan_stopped = true}).empty());
  CHECK(TruckWatch::now(Truck{.room = 174, .hold = 1}) == "abyss.hold1");
}

TEST_CASE("while Ben struggles for the cane it is not said to be gone") {
  TruckWatch watch;
  watch.update(Truck{.room = 70, .cane_out = true}, 0);
  CHECK(watch.update(Truck{.room = 70}, 100).empty());  // for a moment he seems free, before the scene holds him
  CHECK(watch.update(Truck{.room = 70, .free = false}, 200).empty());
  CHECK(watch.update(Truck{.room = 70, .free = false}, 5000).empty());
  CHECK(watch.update(Truck{.room = 70, .cane_taken = true}, 5100).empty());
  CHECK(watch.update(Truck{.room = 70, .cane_taken = true}, 9000).empty());
  watch.update(Truck{.room = 70, .cane_out = true}, 10000);
  CHECK(watch.update(Truck{.room = 70}, 10100).empty());
  CHECK(watch.update(Truck{.room = 70}, 10700) == "truck.cane.back");
  CHECK(watch.update(Truck{.room = 70}, 10800).empty());
}
