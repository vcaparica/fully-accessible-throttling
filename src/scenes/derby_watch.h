#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "core/bearing.h"
#include "core/borders.h"
#include "core/mod_text.h"
#include "core/speech_queue.h"
#include "core/text_clean.h"
#include "game/game_state.h"

// How far from the middle a car going straight on still gets onto a ramp, or into a car.
constexpr int kRampReach = 8, kCarReach = 20;

struct DerbyNews {
  Priority priority;
  std::string text;
  std::string kind = {};  // of two events of one kind only the newer one matters; "car": what became of the orange car
  bool operator==(const DerbyNews&) const = default;
};

// A warning cuts the one before it. What became of the orange car is then said again after the new one.
class Warnings {
 public:
  std::string join(const std::string& text, bool of_the_car, int64_t now_ms);

 private:
  std::string kept_;
  int64_t until_ = 0;
};

// Turns what the arena shows into words, and answers the driver's questions.
class DerbyWatch {
 public:
  explicit DerbyWatch(const ModText& words) : words_(words) {}
  // Nothing while the picture is inside a car: the arena goes on from where it was.
  std::vector<DerbyNews> update(const std::optional<Derby>& derby, int64_t now_ms, bool driving = false);
  void reset();  // another derby, or a loaded game

  // 1 orange car, 2 left ramp, 3 right ramp, 4 blue car, 5 Mo's, 6 green car. A ramp asked for is then followed.
  std::string tell(int key, const Derby& derby);
  std::string place(const Derby& derby) const;  // for the key D
  RampPart ramp_followed() const { return followed_; }
  Bearing to_orange(const Derby& derby) const;
  Bearing to_ramp(const Derby& derby) const;    // the one followed: the end that a car can climb

 private:
  std::string car_name(Car car) const;
  std::string gap(const CarNow& car) const;
  std::string ramp_key(const std::string& what, RampPart ramp) const;
  void ben(const Derby& derby, int64_t now_ms, std::vector<DerbyNews>& news);
  void orange(const Derby& derby, std::vector<DerbyNews>& news);
  void stuck(const Derby& derby, int64_t now_ms, bool driving, std::vector<DerbyNews>& news);
  void crashes(const Derby& derby, int64_t now_ms, std::vector<DerbyNews>& news);

  const ModText& words_;
  Borders borders_;
  std::optional<Derby> before_;
  RampPart followed_ = RampPart::Left, orange_was_on_ = RampPart::None;
  std::optional<int64_t> came_down_, on_a_car_;  // when Ben did
  std::optional<int64_t> turned_;                // when Ben last did
  std::string direction_;                        // told last
  int64_t free_ = 0;                             // when Ben last moved, or did not try to
  bool told_stuck_ = false, away_ = false;       // away: the picture is inside a car
  bool jumped_ = false;                           // not just fallen off a side
  std::map<Car, int64_t> touched_;               // when Ben last did
};
