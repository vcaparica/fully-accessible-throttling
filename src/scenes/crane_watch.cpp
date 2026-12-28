#include "scenes/crane_watch.h"

#include <cstdlib>
#include <utility>

#include "game/addresses.h"

namespace {
constexpr int kPowerControl = 7;
// After power on, the player has the controls back for a moment before the magnet takes the car.
constexpr int64_t kStill = 300;
// A control that never made the game busy has done nothing.
constexpr int64_t kNoAnswer = 1000;

void add(std::string& text, const std::string& more) { text += (text.empty() || more.empty() ? "" : " ") + more; }
}  // namespace

std::string CraneWatch::update(const std::optional<Crane>& crane, std::optional<int> pulled, int64_t now_ms) {
  if (!crane) {
    told_.reset(), last_.reset(), pulled_.reset(), still_since_.reset();
    return {};
  }
  if (pulled && !pulled_) pulled_ = pulled, pulled_at_ = now_ms, busy_ = false;
  Crane seen = *crane;
  seen.dog.reset();  // it never stands still
  const bool changed = last_ && *last_ != seen;
  last_ = seen;
  if (!crane->settled) {
    busy_ = true;
    still_since_.reset();
    return {};
  }
  if (!still_since_ || changed) still_since_ = now_ms;
  if (now_ms - *still_since_ < kStill || (pulled_ && !busy_ && now_ms - pulled_at_ < kNoAnswer)) return {};
  const auto control = std::exchange(pulled_, std::nullopt);
  if (!told_) {
    told_ = seen;
    return {};
  }
  const Crane before = std::exchange(*told_, seen);

  std::string text;
  if (before.power != seen.power) add(text, words_.get(seen.power ? "crane.power_on" : "crane.power_off"));
  if (seen.held && seen.held != before.held) add(text, words_.get(seen.meat_held ? "crane.took_dog" : "crane.took"));
  if (before.held && !seen.held) add(text, words_.get("crane.dropped"));
  if (before.height != seen.height) {
    add(text, words_.get("crane.height." + std::to_string(seen.height)));
    if (seen.touching) add(text, words_.get("crane.touching"));
  }
  if (before.magnet != seen.magnet) {
    if (seen.meat && !seen.meat_held && seen.meat != seen.magnet) {
      add(text, words_.get("crane.meat_at", {side(seen.magnet, *seen.meat)}));
      if (seen.below) add(text, words_.get("crane.car_below"));
    } else {
      add(text, below(seen));
    }
  }
  // With the dog under the magnet, the power goes off again.
  if (text.empty() && control) text = control != kPowerControl ? words_.get("crane.stuck") : words_.get(seen.power ? "crane.power_on" : "crane.power_off");
  return text;
}

std::string CraneWatch::now(const Crane& crane) const {
  std::string text = words_.get("crane.at", {std::to_string(crane.magnet.column + 1), std::to_string(crane.magnet.row + 1)});
  add(text, words_.get("crane.height." + std::to_string(crane.height)));
  if (crane.touching) add(text, words_.get("crane.touching"));
  add(text, words_.get(crane.power ? "crane.power_on" : "crane.power_off"));
  if (crane.held) add(text, words_.get(crane.meat_held ? "crane.holds_dog" : "crane.holds"));
  add(text, below(crane));
  if (crane.meat && crane.meat != crane.magnet) add(text, words_.get("crane.meat_at", {side(crane.magnet, *crane.meat)}));
  if (crane.dog) add(text, crane.dog == crane.magnet ? words_.get("crane.dog_below") : words_.get("crane.dog_at", {side(crane.magnet, *crane.dog)}));
  return text;
}

std::string CraneWatch::below(const Crane& crane) const {
  if (!crane.below) return words_.get("crane.nothing_below");
  if (!crane.meat || crane.meat_held || crane.meat != crane.magnet) return words_.get("crane.car_below");
  return words_.get(crane.below == crane.meat_car ? "crane.over_meat" : "crane.over_meat_covered");
}

std::string CraneWatch::side(const Cell& from, const Cell& to) const {
  const int across = to.column - from.column, along = to.row - from.row;
  std::string text;
  if (across) text = words_.get(across > 0 ? "crane.right" : "crane.left", {std::to_string(std::abs(across))});
  if (along) text += (text.empty() ? "" : ", ") + words_.get(along > 0 ? "crane.nearer" : "crane.farther", {std::to_string(std::abs(along))});
  return text;
}

std::string YardWatch::update(const Yard& now) {
  const Yard before = before_.value_or(now);
  before_ = now;
  if (now.room != before.room) may_chase_ = before.room == addr::kCraneRoom && before.on_ground;
  if (now.room == addr::kCraneRoom) return now.on_ground && now.meat && !before.meat ? "yard.meat" : "";
  return now.dog_here && std::exchange(may_chase_, false) ? "yard.chase" : "";
}
