#include "scenes/ride_watch.h"

#include "doctest.h"

namespace {
using Keys = std::vector<std::string>;

Keys keys(const std::vector<RideNews>& news) {
  Keys k;
  for (const auto& n : news) k.push_back(n.key);
  return k;
}

Ride riding(int weapon = 6) {
  Ride r;
  r.part = 4, r.weapon = r.chosen = weapon;
  return r;
}

Ride beside(int rider, int action, int distance = 200) {
  Ride r = riding();
  r.part = 3, r.foe_action = action;
  r.fight = Fight{rider, {0, 80, 100, 6}, {0, 100, 100 + distance, -1}};
  return r;
}

RideSigns film(const std::string& path) { return {.films = {film_name(path)}}; }
RideSigns icons(std::set<int> shown, bool cave = false) { return {.icons = std::move(shown), .cave = cave}; }
}  // namespace

TEST_CASE("the weapon is said when it changes, not when the ride begins") {
  RideWatch w;
  CHECK(w.update(riding(6), {}, 0).empty());
  CHECK(w.update(riding(6), {}, 1000).empty());
  CHECK(w.update(riding(0), {}, 1100).empty());
  CHECK(w.update(riding(0), {}, 1400) == std::vector<RideNews>{{Priority::Menu, "weapon.0"}});
  CHECK(w.update(riding(0), {}, 5000).empty());
}

TEST_CASE("changing weapon quickly three times says only the last") {
  RideWatch w;
  w.update(riding(6), {}, 0);
  CHECK(w.update(riding(7), {}, 100).empty());
  CHECK(w.update(riding(0), {}, 300).empty());
  CHECK(w.update(riding(1), {}, 500).empty());
  CHECK(w.update(riding(1), {}, 700).empty());
  CHECK(keys(w.update(riding(1), {}, 800)) == Keys{"weapon.1"});
}

TEST_CASE("the picture in the corner is said at once, and the hand that follows it is not") {
  RideWatch w;
  Ride r = riding(6);
  w.update(r, {}, 0);
  r.chosen = 7;
  w.update(r, {}, 100);
  CHECK(keys(w.update(r, {}, 400)) == Keys{"weapon.7"});
  r.weapon = 7;
  CHECK(w.update(r, {}, 600).empty());
  CHECK(w.update(r, {}, 1000).empty());
}

TEST_CASE("a hand that lags behind two quick changes says nothing wrong") {
  RideWatch w;
  Ride r = riding(6);
  w.update(r, {}, 0);
  r.chosen = 7;
  w.update(r, {}, 100);
  r.chosen = 0;
  w.update(r, {}, 200);
  r.weapon = 7;
  CHECK(w.update(r, {}, 300).empty());
  CHECK(keys(w.update(r, {}, 500)) == Keys{"weapon.0"});
  r.weapon = 0;
  w.update(r, {}, 700);
  CHECK(w.update(r, {}, 1200).empty());
}

TEST_CASE("in the classic way of choosing only the hand changes, and it is said") {
  RideWatch w;
  Ride r = riding(6);
  w.update(r, {}, 0);
  r.weapon = 2;
  w.update(r, {}, 100);
  CHECK(keys(w.update(r, {}, 400)) == Keys{"weapon.2"});
}

TEST_CASE("changing away and back says nothing") {
  RideWatch w;
  w.update(riding(6), {}, 0);
  w.update(riding(7), {}, 100);
  w.update(riding(6), {}, 200);
  CHECK(w.update(riding(6), {}, 600).empty());
}

TEST_CASE("each crash film gives victory or defeat once") {
  for (const char* f : {"rottflip", "wr2_cvko", "wr2_rott", "wr2_vltp", "wr2_vltc", "wr2_vlts", "wr2_cave"}) {
    CAPTURE(f);
    RideWatch w;
    CHECK(w.update(riding(), film(std::string("data\\") + f + ".SAN"), 0) == std::vector<RideNews>{{Priority::Event, "ride.won"}});
    CHECK(w.update(riding(), {}, 100).empty());
  }
  for (const char* f : {"benflip", "WR2_BEN", "wr2_benr", "wr2_benv", "wr2_benc"}) {
    CAPTURE(f);
    CHECK(keys(RideWatch().update(riding(), film(std::string("data\\") + f + ".san"), 0)) == Keys{"ride.lost"});
  }
}

TEST_CASE("each pick-up film names what was taken") {
  const std::pair<const char*, const char*> films[] = {{"liftchay", "ride.took.0"}, {"liftsaw", "ride.took.1"}, {"liftmace", "ride.took.2"},
                                                       {"liftbord", "ride.took.3"}, {"getnitro", "ride.took.booster"}, {"liftgog", "ride.took.goggles"}};
  for (const auto& [f, key] : films) CHECK(keys(RideWatch().update(riding(), film(f), 0)) == Keys{key});
}

TEST_CASE("a film that tells nothing is not told") { CHECK(RideWatch().update(riding(), film("minedriv"), 0).empty()); }

TEST_CASE("a way is said once while its sign stays, and again after it has been away") {
  RideWatch w;
  CHECK(w.update(riding(), icons({9}), 0) == std::vector<RideNews>{{Priority::Warning, "way.mine.left"}});
  CHECK(w.update(riding(), icons({9}), 100).empty());
  CHECK(w.update(riding(), {}, 200).empty());          // flickers
  CHECK(w.update(riding(), icons({9}), 900).empty());
  CHECK(w.update(riding(), {}, 1000).empty());
  CHECK(keys(w.update(riding(), icons({9}), 2000)) == Keys{"way.mine.left"});
}

TEST_CASE("every sign has its words") {
  const std::pair<int, const char*> all[] = {{9, "way.mine.left"}, {10, "way.mine.right"}, {8, "way.stop"}, {7, "way.highway"}, {6, "way.left"}, {20, "ride.goggles"}};
  for (const auto& [icon, key] : all) CHECK(keys(RideWatch().update(riding(), icons({icon}), 0)) == Keys{key});
  CHECK(keys(RideWatch().update(riding(), icons({6}, true), 0)) == Keys{"way.cave"});
  CHECK(RideWatch().update(riding(), icons({23, 100}), 0).empty());
}

TEST_CASE("two ways together are both said, left first") {
  CHECK(keys(RideWatch().update(riding(), icons({8, 9, 10}), 0)) == Keys{"way.mine.left", "way.stop", "way.mine.right"});
}

TEST_CASE("the goggles' sign, which comes and goes, is not repeated all the time") {
  RideWatch w;
  w.update(riding(), icons({20}), 0);
  w.update(riding(), {}, 100);
  CHECK(w.update(riding(), icons({20}), 6000).empty());
  w.update(riding(), {}, 6100);
  CHECK(keys(w.update(riding(), icons({20}), 27000)) == Keys{"ride.goggles"});
}

TEST_CASE("taking a way is said once") {
  for (const char* f : {"mineexit", "tomine", "toranch"}) {
    RideWatch w;
    w.update(riding(), icons({9}), 0);
    CHECK(keys(w.update(riding(), film(f), 100)) == Keys{"way.taken"});
    CHECK(w.update(riding(), {}, 200).empty());
  }
}

TEST_CASE("the ride out of the Mine Road is two films but one way") {
  RideWatch w;
  w.update(riding(), film("mineexit"), 0);
  CHECK(w.update(riding(), film("toranch"), 3000).empty());
  CHECK(keys(w.update(riding(), film("tomine"), 20000)) == Keys{"way.taken"});
}

TEST_CASE("putting the goggles on is said, and taking them off") {
  RideWatch w;
  w.update(riding(), {}, 0);
  Ride with = riding();
  with.part = 17;
  CHECK(w.update(with, {}, 100) == std::vector<RideNews>{{Priority::Event, "ride.goggles_on"}});
  CHECK(w.update(with, {}, 200).empty());
  CHECK(keys(w.update(riding(), {}, 300)) == Keys{"ride.goggles_off"});
  CHECK(w.now(with) == Keys{"weapon.6", "ride.goggles_on"});
}

TEST_CASE("a ride that begins with the goggles of the ride before says nothing of them") {
  RideWatch w;
  Ride with = riding();
  with.part = 17;
  CHECK(w.update(with, {}, 0).empty());
  CHECK(w.update(with, {}, 1000).empty());
  CHECK(w.update(riding(), {}, 1100).empty());
  CHECK(keys(w.update(with, {}, 5000)) == Keys{"ride.goggles_on"});
}

TEST_CASE("a ride that really begins with the goggles on says so") {
  RideWatch w;
  Ride with = riding();
  with.part = 17;
  CHECK(w.update(with, {}, 0).empty());
  CHECK(keys(w.update(with, {}, 2000)) == Keys{"ride.goggles_on"});
}

TEST_CASE("Tab is for the goggles where their sign shows and while they are on, not in a fight") {
  RideWatch w;
  w.update(riding(), icons({20}), 0);
  CHECK(w.goggles_key(riding()));
  w.update(riding(), {}, 100);
  CHECK_FALSE(w.goggles_key(riding()));
  Ride with = riding();
  with.part = 17;
  CHECK(w.goggles_key(with));
}

TEST_CASE("the booster is warned of when it starts, once") {
  RideWatch w;
  CHECK(w.update(beside(6, 1), {}, 0).empty());
  CHECK(w.update(beside(6, 0x5e), {}, 100) == std::vector<RideNews>{{Priority::Warning, "trick.booster"}});
  CHECK(w.update(beside(6, 0x5e), {}, 200).empty());
  CHECK(w.update(beside(6, 0x5f), {}, 300).empty());
}

TEST_CASE("oil is warned of each time it is sprayed") {
  RideWatch w;
  w.update(beside(7, 0x62), {}, 0);
  CHECK(w.update(beside(7, 0x5a), {}, 100) == std::vector<RideNews>{{Priority::Warning, "trick.oil"}});
  CHECK(w.update(beside(7, 0x5a), {}, 200).empty());
  CHECK(w.update(beside(7, 0x62), {}, 300).empty());
  CHECK(keys(w.update(beside(7, 0x5a), {}, 400)) == Keys{"trick.oil"});
}

TEST_CASE("head up and head down are each said when they begin, and as he appears") {
  RideWatch w;
  CHECK(w.update(beside(7, 1), {}, 0).empty());
  CHECK(keys(w.update(beside(7, 0x62), {}, 100)) == Keys{"trick.head_down"});
  CHECK(keys(w.update(beside(7, 0x64), {}, 200)) == Keys{"trick.head_up"});
  CHECK(w.update(beside(7, 0x63), {}, 300).empty());
  CHECK(keys(w.update(beside(7, 0x65), {}, 400)) == Keys{"trick.head_down"});
  CHECK(w.update(beside(7, 0x62), {}, 500).empty());
}

TEST_CASE("another rider with the same number in memory gives no warning") {
  RideWatch w;
  w.update(beside(2, 1), {}, 0);
  for (int action : {0x5a, 0x5e, 0x62, 0x63, 0x64, 0x65}) CHECK(w.update(beside(2, action), {}, action).empty());
  CHECK(w.update(beside(7, 0x5e), {}, 900).empty());
  CHECK(w.update(beside(6, 0x5a), {}, 950).empty());
}

TEST_CASE("a trick left in memory by the rider before is not the new one's") {
  RideWatch w;
  CHECK(w.update(beside(6, 0x5e), {}, 0).empty());
  CHECK(w.update(beside(6, 0x5e), {}, 100).empty());
}

TEST_CASE("D tells the rider, reach, weapon, ways and edge, in that order") {
  RideWatch w;
  Ride r = beside(4, 1, 90);
  r.ben_x = 100;
  RideSigns s = icons({7});
  s.edges = RoadEdges{90, 280};
  w.update(r, s, 0);
  CHECK(w.now(r) == Keys{"rider.vulture", "ride.in_reach", "weapon.6", "way.highway", "edge.left"});
}

TEST_CASE("D tells whether the opponent is too far or too near, and Father Torque has no reach") {
  RideWatch w;
  w.update(beside(4, 1, 200), {}, 0);
  CHECK(w.now(beside(4, 1, 200)) == Keys{"rider.vulture", "ride.too_far", "weapon.6"});
  CHECK(w.now(beside(4, 1, 105)) == Keys{"rider.vulture", "ride.too_far", "weapon.6"});
  CHECK(w.now(beside(4, 1, 39)) == Keys{"rider.vulture", "ride.too_near", "weapon.6"});
  // Not fully alongside, or beaten: Ben cannot strike at any distance.
  Ride r = beside(4, 1, 200);
  r.part = 4;
  CHECK(w.now(r) == Keys{"rider.vulture", "ride.out_of_reach", "weapon.6"});
  r = beside(4, 1, 39);
  r.fight->foe.damage = r.fight->foe.max_damage;
  CHECK(w.now(r) == Keys{"rider.vulture", "ride.out_of_reach", "weapon.6"});
  CHECK(w.now(beside(8, 1, 90)) == Keys{"rider.torque", "weapon.6"});
}

TEST_CASE("D with nobody alongside tells weapon and ways") {
  RideWatch w;
  Ride r = riding(3);
  r.ben_x = 300;
  RideSigns s = icons({9, 20});
  s.edges = RoadEdges{40, 280};
  w.update(r, s, 0);
  CHECK(w.now(r) == Keys{"weapon.3", "way.mine.left", "ride.goggles", "edge.off_right"});
  w.update(r, {}, 100);
  CHECK(w.now(r) == Keys{"weapon.3"});
}

TEST_CASE("after the ride everything starts anew") {
  RideWatch w;
  w.update(riding(6), {}, 0);
  CHECK(w.update(std::nullopt, {}, 100).empty());
  w.update(riding(0), {}, 200);
  CHECK(w.update(riding(0), {}, 900).empty());
}

TEST_CASE("two quick changes in the classic way of choosing say the last weapon") {
  RideWatch w;
  Ride r = riding(6);
  w.update(r, {}, 0);
  r.weapon = 0;
  w.update(r, {}, 5000);
  r.weapon = 1;
  w.update(r, {}, 5100);
  CHECK(keys(w.update(r, {}, 5400)) == Keys{"weapon.1"});
  CHECK(w.now(r) == Keys{"weapon.1"});
}

TEST_CASE("what an opponent says is a shout from the moment they appear until after the crash") {
  RideWatch w;
  Ride coming = beside(4, 1);
  coming.part = 13;
  CHECK_FALSE(w.shouting(0));
  w.update(coming, {}, 0);
  CHECK(w.shouting(0));
  w.update(riding(), {}, 100);
  CHECK_FALSE(w.shouting(100));
  w.update(riding(), film("wr2_vltc"), 200);
  CHECK(w.shouting(4000));
  CHECK_FALSE(w.shouting(5300));
}

TEST_CASE("Father Torque does not shout") {
  RideWatch w;
  w.update(beside(8, 1), {}, 0);
  CHECK_FALSE(w.shouting(0));
}

TEST_CASE("a fight skipped with the game's key is said") {
  RideWatch w;
  w.update(beside(4, 1), {}, 0);
  w.update(beside(4, 1), {}, 100, true);
  CHECK(w.update(riding(), {}, 600) == std::vector<RideNews>{{Priority::Event, "ride.skipped"}});
  CHECK(w.update(riding(), {}, 700).empty());
}

TEST_CASE("a fight that ends by itself is not a skipped one") {
  RideWatch left, won, early;
  left.update(beside(6, 1), {}, 0);
  CHECK(left.update(riding(), {}, 600).empty());
  won.update(beside(4, 1), {}, 0, true);
  CHECK(keys(won.update(riding(), film("wr2_vltc"), 600)) == Keys{"ride.won"});
  early.update(beside(4, 1), {}, 0, true);
  early.update(beside(4, 1), {}, 100);
  CHECK(early.update(riding(), {}, 9000).empty());
}
