#include <string>

#include "core/reach.h"
#include "doctest.h"
#include "scenes/fight_watch.h"

TEST_CASE("the hand reaches from 40 to 104") {
  CHECK(in_reach(6, 100, 140));
  CHECK(in_reach(6, 100, 204));
  CHECK_FALSE(in_reach(6, 100, 139));
  CHECK_FALSE(in_reach(6, 100, 205));
}

TEST_CASE("each weapon has its own reach") {
  const int lowest[] = {80, 40, 80, 40, 80, 80, 40, 50}, highest[] = {135, 125, 130, 125, 120, 104, 104, 104};
  for (int w = 0; w < 8; w++) {
    CAPTURE(w);
    CHECK_FALSE(in_reach(w, 0, lowest[w] - 1));
    CHECK(in_reach(w, 0, lowest[w]));
    CHECK(in_reach(w, 0, highest[w]));
    CHECK_FALSE(in_reach(w, 0, highest[w] + 1));
  }
}

TEST_CASE("no weapon counts as the hand, an unknown one never reaches") {
  CHECK(in_reach(-1, 100, 140));
  CHECK_FALSE(in_reach(-1, 100, 205));
  CHECK_FALSE(in_reach(8, 100, 140));
  CHECK_FALSE(in_reach(-2, 100, 140));
}

TEST_CASE("out of reach is too far or too near, by the weapon") {
  CHECK_FALSE(too_near(6, 100, 205));
  CHECK(too_near(6, 100, 139));
  CHECK(too_near(-1, 100, 139));
  CHECK(too_near(0, 0, 60));
  CHECK_FALSE(too_near(6, 0, 60));
  CHECK_FALSE(too_near(8, 0, 1));
}

TEST_CASE("an opponent on the wrong side is out of reach") { CHECK_FALSE(in_reach(6, 200, 100)); }

namespace {
Fight fight(int rider, int damage, int distance = 200) { return {rider, {0, 80, 100, 6}, {damage, 100, 100 + distance, -1}}; }
std::string name(const FightNews& n) { return n.rider ? n.rider : ""; }
}  // namespace

TEST_CASE("every rider has the right name") {
  const char* names[] = {"rottwheeler", "rottwheeler", "rottwheeler", "vulture", "vulture", "vulture", "vulture", "cavefish", "torque"};
  for (int r = 0; r < 9; r++) CHECK(name(FightWatch().update(fight(r, 0))) == std::string("rider.") + names[r]);
}

TEST_CASE("a rider is announced once per appearance") {
  FightWatch w;
  CHECK(name(w.update(std::nullopt)) == "");
  CHECK(name(w.update(fight(2, 0))) == "rider.rottwheeler");
  CHECK(name(w.update(fight(2, 0))) == "");
  CHECK(name(w.update(fight(2, 30))) == "");
  CHECK(name(w.update(fight(4, 0))) == "rider.vulture");
  CHECK(name(w.update(std::nullopt)) == "");
  CHECK(name(w.update(fight(4, 0))) == "rider.vulture");
}

TEST_CASE("a beaten opponent is out of reach") {
  FightWatch w;
  CHECK(w.update(fight(4, 90, 90)).in_reach == true);
  CHECK(w.update(fight(4, 100, 90)).in_reach == false);
}

TEST_CASE("nobody can be struck while still coming alongside, nor Father Torque ever") {
  Fight near = fight(4, 0, 90);
  CHECK(can_strike(near, 3));
  CHECK(can_strike(near, 21));
  CHECK_FALSE(can_strike(near, 13));
  CHECK_FALSE(can_strike(fight(8, 0, 90), 3));
  CHECK_FALSE(can_strike(fight(4, 100, 90), 3));  // beaten
  CHECK_FALSE(can_strike(std::nullopt, 3));
}

TEST_CASE("no sound in a menu, or when the game is not in front, or when the opponent is beaten") {
  CHECK(sound_wanted(true, true, true, false));
  CHECK_FALSE(sound_wanted(false, true, true, false));
  CHECK_FALSE(sound_wanted(true, false, true, false));
  CHECK_FALSE(sound_wanted(true, true, false, false));
  CHECK_FALSE(sound_wanted(true, true, true, true));
}

TEST_CASE("the watch knows whether the opponent is within reach now") {
  FightWatch w;
  CHECK_FALSE(w.in_reach());
  w.update(fight(4, 0, 90));
  CHECK(w.in_reach());
  w.update(fight(4, 0, 90));
  CHECK(w.in_reach());
  w.update(std::nullopt);
  CHECK_FALSE(w.in_reach());
}

TEST_CASE("reach is told only when it changes") {
  FightWatch w;
  CHECK_FALSE(w.update(fight(4, 0, 200)).in_reach);
  CHECK(w.update(fight(4, 0, 90)).in_reach == true);
  CHECK_FALSE(w.update(fight(4, 0, 95)).in_reach);
  CHECK(w.update(fight(4, 0, 110)).in_reach == false);
  w.update(fight(4, 0, 90));
  CHECK(w.update(std::nullopt).in_reach == false);
  CHECK_FALSE(w.update(std::nullopt).in_reach);
}
