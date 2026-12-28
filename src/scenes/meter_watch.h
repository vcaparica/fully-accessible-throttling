#pragma once
#include <array>
#include <optional>
#include <string>

struct Meters {
  std::array<int, 4> value{};
  bool open = false;  // the wall
  bool black() const { return value == std::array{3, 3, 3, 3}; }
};

// The four meters by the factory wall: now all of them black, now lit, until the wall opens. All that is returned is a key of text\\*.txt.
class MeterWatch {
 public:
  std::string update(const std::optional<Meters>& now);
  static std::string now(const std::optional<Meters>& meters);

 private:
  std::string last_;
};
