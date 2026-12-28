#pragma once
#include <cstdint>
#include <optional>
#include <string>

// The last chase: what happens on the truck and over the abyss without a word from anybody.
struct Truck {
  int room = 0;
  bool fan_seen = false, fan_stopped = false, cane_out = false, cane_taken = false;
  bool free = true;  // the player can act
  int hold = 0;  // over the abyss: 1 to 3 from the cab on
};

class TruckWatch {
 public:
  std::string update(const std::optional<Truck>& now, int64_t at);  // a key of text\\*.txt, or nothing
  static std::string now(const std::optional<Truck>& truck);

 private:
  std::optional<Truck> before_;
  bool cane_away_ = false;  // from Ripburger's hand: whether Ben has it is known when he is free again
  int64_t free_since_ = 0;
};
