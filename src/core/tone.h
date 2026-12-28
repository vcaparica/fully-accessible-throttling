#pragma once
#include <cstdint>
#include <vector>

#include "core/edge.h"

// Both are one second long and join onto themselves without a click. Two channels, left first.
std::vector<int16_t> reach_tone(int rate);  // on the right, where the opponent always is
std::vector<int16_t> edge_tone(int rate);   // low and rough, the same on both sides; the player moves it

// A volume on its way to another one, so that starting and stopping make no click: all the way takes 20 ms.
float faded(float now, float target, int elapsed_ms);

// How the road's sounds are at one moment.
struct RoadMix {
  float reach = 0, left = 0, right = 0;
  float pitch = 1;  // of the edge sound: higher once Ben is off the road
  bool silent() const { return !reach && !left && !right; }
  bool operator==(const RoadMix&) const = default;
};
RoadMix road_mix(bool reach, const EdgeCue& edge, float loudness);
RoadMix faded(const RoadMix& now, const RoadMix& target, int elapsed_ms);  // the pitch changes at once

// The derby's pulses, on one channel: a low wooden one and a high metallic one.
std::vector<int16_t> wood_pulse(int rate);
std::vector<int16_t> metal_pulse(int rate);
