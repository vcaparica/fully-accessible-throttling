#include "scenes/ride_watch.h"

#include <algorithm>
#include <format>
#include <utility>

#include "core/edge.h"
#include "core/reach.h"
#include "scenes/fight_watch.h"

namespace {
constexpr int kGogglesIcon = 20, kGogglesPart = 17;
constexpr int kBoosterRider = 6, kCavefish = 7, kTorque = 8;
constexpr int kBoosterLit = 0x5e, kOil = 0x5a, kHeadDown = 0x62, kHeadUp = 0x63, kHeadRises = 0x64, kHeadSinks = 0x65;

const std::map<std::string, const char*> kFilms = {
    {"rottflip", "ride.won"},  {"wr2_cvko", "ride.won"},  {"wr2_rott", "ride.won"},  {"wr2_vltp", "ride.won"},  {"wr2_vltc", "ride.won"},
    {"wr2_vlts", "ride.won"},  {"wr2_cave", "ride.won"},  {"benflip", "ride.lost"},  {"wr2_ben", "ride.lost"},  {"wr2_benr", "ride.lost"},
    {"wr2_benv", "ride.lost"}, {"wr2_benc", "ride.lost"}, {"liftchay", "ride.took.0"}, {"liftsaw", "ride.took.1"}, {"liftmace", "ride.took.2"},
    {"liftbord", "ride.took.3"}, {"getnitro", "ride.took.booster"}, {"liftgog", "ride.took.goggles"},
    {"mineexit", "way.taken"}, {"tomine", "way.taken"},   {"toranch", "way.taken"}};

struct Sign {
  const char* key;
  int64_t away_ms;  // shorter than this, it is still the same sign
};
constexpr int64_t kFlicker = 1000, kGoggles = 20'000;

// From left to right.
std::vector<Sign> signs_shown(const RideSigns& signs) {
  constexpr std::pair<int, Sign> all[] = {{6, {"way.left", kFlicker}},      {7, {"way.highway", kFlicker}},     {9, {"way.mine.left", kFlicker}},
                                          {8, {"way.stop", kFlicker}},      {10, {"way.mine.right", kFlicker}}, {kGogglesIcon, {"ride.goggles", kGoggles}}};
  std::vector<Sign> shown;
  for (const auto& [icon, sign] : all)
    if (signs.icons.contains(icon)) shown.push_back(icon == 6 && signs.cave ? Sign{"way.cave", kFlicker} : sign);
  return shown;
}
}  // namespace

std::vector<RideNews> RideWatch::update(const std::optional<Ride>& ride, const RideSigns& signs, int64_t now_ms, bool skip_key) {
  std::vector<RideNews> news;
  for (const auto& film : signs.films)
    if (const auto found = kFilms.find(film); found != kFilms.end()) {
      const std::string key = found->second;
      if (key == "ride.won" || key == "ride.lost") crash_ = now_ms;
      constexpr int64_t kSameWay = 10'000;  // the film of leaving one road and the film of coming to the other
      if (key == "way.taken" && now_ms - std::exchange(way_taken_, now_ms).value_or(now_ms - kSameWay) < kSameWay) continue;
      news.push_back({Priority::Event, key});
    }
  if (!ride) {
    *this = {};
    return news;
  }
  // For a moment a new ride still has the part the one before ended with.
  constexpr int64_t kLeftOver = 2000;
  if (!began_) began_ = now_ms;
  const bool on = ride->part == kGogglesPart;
  was_without_ |= !on;
  if (on != goggles_on_ && (was_without_ || now_ms - *began_ >= kLeftOver)) {
    goggles_on_ = on;
    news.push_back({Priority::Event, on ? "ride.goggles_on" : "ride.goggles_off"});
  }
  if (skip_key) skip_key_ = now_ms;
  const bool fighting = ride->fight && ride->fight->rider != kTorque;
  constexpr int64_t kSkipTakes = 2000;
  if (fighting_ && !fighting && skip_key_ && now_ms - *skip_key_ < kSkipTakes && !crashed_lately(now_ms)) news.push_back({Priority::Event, "ride.skipped"});
  fighting_ = fighting;
  weapon(*ride, now_ms, news);
  ways(signs, now_ms, news);
  tricks(*ride, news);
  edges(*ride, signs, now_ms, news);
  return news;
}

bool RideWatch::crashed_lately(int64_t now_ms) const {
  constexpr int64_t kCrash = 5000;  // its film, and what is shouted in it
  return crash_ && now_ms - *crash_ < kCrash;
}

bool RideWatch::shouting(int64_t now_ms) const { return fighting_ || crashed_lately(now_ms); }

void RideWatch::weapon(const Ride& ride, int64_t now_ms, std::vector<RideNews>& news) {
  constexpr int64_t kSettled = 300, kHandFollows = 1500;
  if (!said_weapon_) said_weapon_ = wanted_weapon_ = ride.weapon, chosen_ = ride.chosen, in_hand_ = ride.weapon, chosen_changed_ = now_ms - kHandFollows;
  if (ride.chosen != chosen_) {
    wanted_weapon_ = ride.chosen, weapon_changed_ = chosen_changed_ = now_ms;
  } else if (ride.weapon != in_hand_ && now_ms - chosen_changed_ >= kHandFollows) {
    wanted_weapon_ = ride.weapon, weapon_changed_ = now_ms;
  }
  chosen_ = ride.chosen, in_hand_ = ride.weapon;
  if (wanted_weapon_ == said_weapon_ || now_ms - weapon_changed_ < kSettled) return;
  said_weapon_ = wanted_weapon_;
  news.push_back({Priority::Menu, std::format("weapon.{}", wanted_weapon_)});
}

void RideWatch::ways(const RideSigns& signs, int64_t now_ms, std::vector<RideNews>& news) {
  signs_ = signs;
  for (const Sign& sign : signs_shown(signs)) {
    const auto before = seen_.find(sign.key);
    if (before == seen_.end() || now_ms - before->second >= sign.away_ms) news.push_back({Priority::Warning, sign.key});
    seen_[sign.key] = now_ms;
  }
}

void RideWatch::tricks(const Ride& ride, std::vector<RideNews>& news) {
  const std::optional<int> rider = ride.fight ? std::optional(ride.fight->rider) : std::nullopt;
  const int action = ride.foe_action;
  // What a new opponent's arm seems to be doing at first is left from the one before.
  const bool begins = rider && rider == foe_ && action != foe_action_;
  if (rider != foe_) head_up_.reset();
  foe_ = rider, foe_action_ = action;
  if (begins && rider == kBoosterRider && action == kBoosterLit) news.push_back({Priority::Warning, "trick.booster"});
  if (rider != kCavefish) return;
  if (begins && action == kOil) news.push_back({Priority::Warning, "trick.oil"});
  const bool up = action == kHeadUp || action == kHeadRises, down = action == kHeadDown || action == kHeadSinks;
  if ((up || down) && head_up_ != up) {
    head_up_ = up;
    news.push_back({Priority::Warning, up ? "trick.head_up" : "trick.head_down"});
  }
}

void RideWatch::forget_edges() {
  for (int s : {0, 1}) near_told_[s] = off_told_[s] = false;
}

// Said without being asked, because a sound on one side tells nothing to one ear.
void RideWatch::edges(const Ride& ride, const RideSigns& signs, int64_t now_ms, std::vector<RideNews>& news) {
  // kNear is farther out than where the edge sound starts (kHeardFrom in core/edge.cpp, 60): in the game Ben
  // left the road less than a second after 60, too soon to hear a side and steer.
  constexpr int kNear = 100, kAway = 120, kBackOn = 20;
  constexpr int64_t kGone = 1500;  // edges away for less are the same edges: between two films the game may give none
  constexpr int64_t kCut = 2500;   // a warning drops the one being said; a way this young may not have been heard to its end
  constexpr const char* kSide[] = {"left", "right"};
  for (const auto& n : news)
    if (n.key.starts_with("way.")) way_said_[n.key] = now_ms;
  if (!signs.edges) return;
  if (edges_seen_ && now_ms - *edges_seen_ >= kGone) forget_edges();
  edges_seen_ = now_ms;
  const int distance[] = {ride.ben_x - signs.edges->left, signs.edges->right - ride.ben_x};
  for (int s : {0, 1}) {
    if (distance[s] >= kAway) near_told_[s] = false;
    if (distance[s] >= kBackOn) off_told_[s] = false;
  }
  const int nearer = distance[0] < distance[1] ? 0 : 1;  // as the key D
  std::string key;
  if (distance[nearer] < 0) {
    near_told_[nearer] = true;  // coming back on the road is not coming near
    if (!std::exchange(off_told_[nearer], true)) key = std::string("edge.off_") + kSide[nearer];
  } else if (distance[nearer] < kNear && !std::exchange(near_told_[nearer], true)) {
    key = std::string("edge.near_") + kSide[nearer];
  }
  if (key.empty()) return;
  // The ways still shown that this line cuts are said again behind it; what is told in this pass comes last.
  std::vector<RideNews> first{{Priority::Warning, key}};
  for (const Sign& sign : signs_shown(signs)) {
    const auto said = way_said_.find(sign.key);
    if (said == way_said_.end() || said->second == now_ms || now_ms - said->second >= kCut) continue;
    first.push_back({Priority::Warning, sign.key});
    said->second = now_ms;
  }
  news.insert(news.begin(), first.begin(), first.end());
}

bool RideWatch::goggles_key(const Ride& ride) const { return signs_.icons.contains(kGogglesIcon) || ride.part == kGogglesPart; }

std::vector<std::string> RideWatch::now(const Ride& ride) const {
  std::vector<std::string> keys;
  if (const auto& f = ride.fight) {
    keys.push_back(rider_key(f->rider));
    const int weapon = f->ben.weapon, ben = f->ben.x, foe = f->foe.x;
    if (f->rider != kTorque)
      keys.push_back(!can_strike(f, ride.part) ? "ride.out_of_reach" : in_reach(weapon, ben, foe) ? "ride.in_reach" : too_near(weapon, ben, foe) ? "ride.too_near" : "ride.too_far");
  }
  keys.push_back(std::format("weapon.{}", said_weapon_ ? wanted_weapon_ : ride.weapon));
  if (ride.part == kGogglesPart) keys.push_back("ride.goggles_on");
  for (const Sign& sign : signs_shown(signs_)) keys.push_back(sign.key);
  const auto edge = edge_cue(signs_.edges, ride.ben_x);
  if (edge.left > 0 || edge.right > 0) keys.push_back(std::string(edge.off ? "edge.off_" : "edge.") + (edge.left > edge.right ? "left" : "right"));
  return keys;
}
