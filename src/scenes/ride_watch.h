#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/ride_signs.h"
#include "core/speech_queue.h"
#include "game/game_state.h"

struct RideNews {
  Priority priority;
  std::string key;  // of the mod's own words
  bool operator==(const RideNews&) const = default;
};

// Turns what a ride shows into the moments worth telling.
class RideWatch {
 public:
  std::vector<RideNews> update(const std::optional<Ride>& ride, const RideSigns& signs, int64_t now_ms, bool skip_key = false);
  bool shouting(int64_t now_ms) const;  // what is said now is shouted in a fight, and must not hold back the news
  // For the key D: who is alongside, whether they are within reach, the weapon, the ways, the edge of the road.
  std::vector<std::string> now(const Ride& ride) const;
  bool goggles_key(const Ride& ride) const;  // they can be put on or taken off now
  void forget_edges();                       // a menu was open or the game was not in front: an edge still near is news again

 private:
  bool crashed_lately(int64_t now_ms) const;
  void weapon(const Ride& ride, int64_t now_ms, std::vector<RideNews>& news);
  void ways(const RideSigns& signs, int64_t now_ms, std::vector<RideNews>& news);
  void tricks(const Ride& ride, std::vector<RideNews>& news);
  void edges(const Ride& ride, const RideSigns& signs, int64_t now_ms, std::vector<RideNews>& news);

  std::optional<int> chosen_, in_hand_, said_weapon_;
  int wanted_weapon_ = 0;
  int64_t weapon_changed_ = 0, chosen_changed_ = 0;
  std::map<std::string, int64_t> seen_;  // when each way was last there
  RideSigns signs_;
  std::optional<int64_t> began_;
  bool was_without_ = false, goggles_on_ = false, fighting_ = false;
  std::optional<int64_t> skip_key_, crash_;
  std::optional<int64_t> way_taken_;
  std::optional<int> foe_, foe_action_;
  std::optional<bool> head_up_;
  bool near_told_[2] = {}, off_told_[2] = {};            // left and right: said, and not yet left behind
  std::optional<int64_t> edges_seen_;                    // when the road last had edges
  std::map<std::string, int64_t> way_said_;              // when each way was last said
};
