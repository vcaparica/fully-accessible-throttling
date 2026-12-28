#include "scenes/fight_watch.h"

#include "core/reach.h"

bool can_strike(const std::optional<Fight>& fight, int part) {
  constexpr int kTorque = 8;
  return fight && (part == 3 || part == 21) && fight->rider != kTorque && fight->foe.damage < fight->foe.max_damage;
}

bool sound_wanted(bool in_reach, bool foe_can_fight, bool game_in_front, bool menu_open) {
  return in_reach && foe_can_fight && game_in_front && !menu_open;
}

const char* rider_key(int rider) {
  static constexpr const char* kNames[] = {"rider.rottwheeler", "rider.rottwheeler", "rider.rottwheeler",
                                           "rider.vulture",     "rider.vulture",     "rider.vulture",
                                           "rider.vulture",     "rider.cavefish",    "rider.torque"};
  return kNames[rider];
}

FightNews FightWatch::update(const std::optional<Fight>& fight) {
  FightNews news;
  const std::optional<int> rider = fight ? std::optional(fight->rider) : std::nullopt;
  if (rider && rider != last_rider_) news.rider = rider_key(*rider);
  const bool reach = fight && fight->foe.damage < fight->foe.max_damage &&
                     ::in_reach(fight->ben.weapon, fight->ben.x, fight->foe.x);
  if (reach != in_reach_) news.in_reach = in_reach_ = reach;
  last_rider_ = rider;
  return news;
}
