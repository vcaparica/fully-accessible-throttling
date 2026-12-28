#include "scenes/stadium_watch.h"

#include <vector>

#include "doctest.h"

namespace {
struct Floor {
  StadiumWatch watch;
  StadiumSigns s{.room = 56, .ben = std::pair{288, 37}};
  int64_t t = 0;
  std::string now() { return watch.update(s, t += 100); }
  std::vector<std::string> drive(std::vector<std::pair<int, int>> way) {
    std::vector<std::string> all;
    for (auto p : way) {
      s.car = p;
      if (auto k = now(); !k.empty()) all.push_back(k);
    }
    return all;
  }
};
using Said = std::vector<std::string>;
}  // namespace

TEST_CASE_FIXTURE(Floor, "arriving, or loading a game there, says nothing by itself") {
  s.burning = 4, s.car = {{220, 60}}, s.on_roof = true;
  CHECK(now().empty());
  CHECK(now().empty());
}

TEST_CASE_FIXTURE(Floor, "the wall catches fire, and the fire spreads") {
  now();
  s.burning = 1;
  CHECK(now() == "stadium.fire");
  CHECK(now().empty());
  s.burning = 4;
  CHECK(now().empty());
  s.burning = 5;
  CHECK(now() == "stadium.spreads");
  s.burning = 10;
  CHECK(now().empty());  // the cutscene tells the rest
}

TEST_CASE_FIXTURE(Floor, "the car rams the wreck three times, and that is one event; then it backs off") {
  s.car = {{250, 35}};
  now();
  CHECK(drive({{275, 37}, {274, 38}, {271, 41}, {275, 37}, {271, 41}, {275, 37}, {271, 41}}) == Said{"stadium.rams"});
  CHECK(drive({{268, 43}, {262, 47}, {256, 50}, {250, 53}}) == Said{"stadium.backs"});
}

TEST_CASE_FIXTURE(Floor, "driving to and fro is told at each turn") {
  s.car = {{221, 50}};
  now();
  CHECK(drive({{221, 55}, {219, 65}, {217, 80}, {215, 93}}) == Said{"stadium.away"});
  CHECK(drive({{215, 90}, {217, 80}, {219, 65}, {221, 51}}) == Said{"stadium.closer"});
  CHECK(drive({{221, 52}, {219, 65}}) == Said{"stadium.away"});
}

TEST_CASE_FIXTURE(Floor, "onto the car and off it") {
  s.car = {{215, 90}};
  now();
  s.on_roof = true;
  CHECK(now() == "stadium.on");
  s.on_roof = false;
  CHECK(now() == "stadium.off");
  CHECK(now().empty());
}

TEST_CASE_FIXTURE(Floor, "the car getting Ben is told instead of its ramming") {
  s.car = {{215, 90}}, s.on_roof = true;
  now();
  s.on_roof = false, s.ben = {{180, 100}};
  now();
  s.ben = {{280, 40}};
  CHECK(drive({{275, 37}}) == Said{"stadium.caught"});
  CHECK(drive({{271, 41}, {275, 37}}).empty());
  t += 5000;
  CHECK(drive({{275, 37}, {250, 50}, {275, 37}}).back() == "stadium.rams");
}

TEST_CASE_FIXTURE(Floor, "elsewhere there is nothing to tell, and coming back is an arrival") {
  now();
  s.room = 57, s.burning = 1;
  CHECK(now().empty());
  s.room = 56;
  CHECK(now().empty());
}

TEST_CASE_FIXTURE(Floor, "D tells how things are") {
  CHECK(StadiumWatch::now(s).empty());
  s.burning = 3;
  CHECK(StadiumWatch::now(s) == "stadium.now.fire");
  s.burning = 10, s.car = {{215, 90}};
  CHECK(StadiumWatch::now(s) == "stadium.now.car");
  s.on_roof = true;
  CHECK(StadiumWatch::now(s) == "stadium.now.on");
  s.room = 57;
  CHECK(StadiumWatch::now(s).empty());
}
