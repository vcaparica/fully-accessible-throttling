#pragma once
#include <optional>

#include "core/derby_mix.h"
#include "core/tone.h"

// The sounds of the road and of the derby, apart from the game's own and at their own loudness.
// Nothing is loaded before the first sound is needed. For one thread only.
class RideSounds {
 public:
  RideSounds();
  ~RideSounds();
  RideSounds(const RideSounds&) = delete;
  RideSounds& operator=(const RideSounds&) = delete;
  // To be called all the time, with what should be heard now. Loudness from 0, off, to 3.
  // False when something should be heard and there is no device for it.
  bool set(bool reach, const EdgeCue& edge, int loudness);
  // The same for the derby: the orange car, and the ramp.
  bool set_pulses(const std::optional<Pulse>& wood, const std::optional<Pulse>& metal);
  static float volume(int loudness);

 private:
  bool ready(bool wanted);  // opens the device when first wanted
  PulseClock wood_clock_, metal_clock_;
  struct Device;
  Device* device_ = nullptr;
  unsigned long long last_ = 0, try_again_ = 0;
  RoadMix now_;
};
