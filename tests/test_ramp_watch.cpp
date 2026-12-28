#include "scenes/ramp_watch.h"

#include "doctest.h"

namespace {
constexpr RampSigns kUp{.room = 50}, kDown{.room = 50, .brought_down = true}, kTied{.room = 50, .brought_down = true, .tied = true},
    kCurve{.room = 49, .brought_down = true, .tied = true}, kClearing{.room = 49, .brought_down = true, .tied = true, .clearing = true},
    kWon{.room = 50, .brought_down = true, .tied = true, .won = true};

std::string twice(RampWatch& w, const RampSigns& s) {
  const auto first = w.update(s);
  CHECK(w.update(s).empty());
  return first;
}
}  // namespace

TEST_CASE("each step of the ramp is said once") {
  RampWatch w;
  CHECK(twice(w, kUp).empty());
  CHECK(twice(w, kDown) == "ramp.down");
  CHECK(twice(w, kTied) == "ramp.tied");
  CHECK(twice(w, kCurve).empty());
  CHECK(twice(w, kClearing) == "ramp.clearing");
  CHECK(twice(w, kCurve).empty());
  CHECK(twice(w, kWon) == "ramp.won");
}

TEST_CASE("a ramp lost can be taken and told again") {
  RampWatch w;
  w.update(kCurve);
  CHECK(twice(w, {.room = 143, .brought_down = true, .tied = true}).empty());
  CHECK(twice(w, {.room = 48}) == "ramp.lost");
  CHECK(twice(w, kUp).empty());
  CHECK(twice(w, kDown) == "ramp.down");
  CHECK(twice(w, {.room = 48}) == "ramp.lost");  // Ben left it on the ground and rode away
}

TEST_CASE("entering a cave room with the ramp already tied says nothing by itself") {
  RampWatch w;
  CHECK(w.update(kCurve).empty());
  RampWatch loaded;
  loaded.update({.room = 0});  // the main menu, then a saved game
  CHECK(loaded.update(kCurve).empty());
  RampWatch after;
  after.update({.room = 0});
  CHECK(after.update({.room = 53, .won = true}).empty());
}

TEST_CASE("skipping the scene of the reflectors still tells that the ramp is won") {
  RampWatch w;
  w.update(kCurve);
  CHECK(twice(w, kWon) == "ramp.won");
}

TEST_CASE("the ramp won is not lost afterwards") {
  RampWatch w;
  w.update(kWon);
  CHECK(w.update({.room = 48, .won = true}).empty());
}

TEST_CASE("the ramp tied to the motorcycle can be asked for, in the cave") {
  CHECK(RampWatch::now(kTied) == "ramp.tied");
  CHECK(RampWatch::now(kCurve) == "ramp.tied");
  CHECK(RampWatch::now(kDown).empty());  // the picture of the place has it
  CHECK(RampWatch::now(kWon).empty());
  CHECK(RampWatch::now({.room = 45, .tied = true}).empty());
}
