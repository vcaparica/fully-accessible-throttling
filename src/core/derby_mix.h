#pragma once
#include <cstdint>
#include <optional>

#include "core/bearing.h"

// How one of the derby's sounds is at one moment.
struct Pulse {
  float left = 0, right = 0;  // loudness on each side
  float pitch = 1;            // lower behind Ben
  int gap_ms = 0;             // from the start of one to the start of the next
  bool twice = false;         // driving on gets there
  bool operator==(const Pulse&) const = default;
};
Pulse pulse(const Bearing& b, int reach, float loudness);  // reach: as for straight_at

// Tells when a pulse starts. To be asked all the time.
class PulseClock {
 public:
  bool due(const std::optional<Pulse>& p, int64_t now_ms);

 private:
  std::optional<int64_t> last_;
  bool second_to_come_ = false;
};
