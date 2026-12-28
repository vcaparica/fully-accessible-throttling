#pragma once
#include <optional>
#include <string>

struct RampSigns {
  int room = 0;
  bool brought_down = false, tied = false;
  bool clearing = false;  // Ben is pushing it over the reflectors
  bool won = false;
};

// Tells what has become of the Cavefish's ramp. Gives the key of the mod's own words, or nothing.
class RampWatch {
 public:
  std::string update(const RampSigns& now);
  static std::string now(const RampSigns& now);  // for whoever asks

 private:
  std::optional<RampSigns> before_;
};
