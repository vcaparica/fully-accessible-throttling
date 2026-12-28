#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

struct StadiumSigns {
  int room = 0, burning = 0;  // parts of the wall, of ten
  bool on_roof = false;       // Ben, on the blue car
  std::optional<std::pair<int, int>> car, ben;
  bool operator==(const StadiumSigns&) const = default;
};

// Tells what happens on the stadium's floor after the derby. Gives the key of the mod's own words, or nothing.
class StadiumWatch {
 public:
  std::string update(const StadiumSigns& now, int64_t now_ms);
  static std::string now(const StadiumSigns& now);  // for the key D

 private:
  std::optional<StadiumSigns> before_;
  int64_t rammed_ = -100000;
  bool backed_off_ = true;
  bool ran_ = false;                    // Ben has jumped off the car and is on his own
  int heading_for_ = 0;                 // the car: 1 to the wreck, -1 away from it
  std::pair<int, int> turned_at_{0, 0};
};
