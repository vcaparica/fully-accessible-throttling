#include "core/tone.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
// Whole numbers of waves fit into the second, and each begins at its top, where it hardly moves.
double wave(int hz, int i, int rate) { return std::cos(2 * std::numbers::pi * hz * i / rate); }
int16_t sample(double v) { return static_cast<int16_t>(std::lround(v * 32767)); }
}  // namespace

std::vector<int16_t> reach_tone(int rate) {
  std::vector<int16_t> t;
  for (int i = 0; i < rate; i++) {
    const double v = 0.45 * wave(440, i, rate) + 0.15 * wave(660, i, rate);
    t.push_back(sample(0.15 * v));
    t.push_back(sample(v));
  }
  return t;
}

std::vector<int16_t> edge_tone(int rate) {
  std::vector<int16_t> t;
  for (int i = 0; i < rate; i++) {
    const double rough = 0.6 + 0.4 * wave(25, i, rate);
    const double v = rough * (0.3 * wave(110, i, rate) + 0.2 * wave(220, i, rate) + 0.15 * wave(330, i, rate));
    t.insert(t.end(), 2, sample(v));
  }
  return t;
}

float faded(float now, float target, int elapsed_ms) {
  const float step = elapsed_ms / 20.0f;
  return now < target ? std::min(target, now + step) : std::max(target, now - step);
}

RoadMix road_mix(bool reach, const EdgeCue& edge, float loudness) {
  return {reach ? loudness : 0, edge.left * loudness, edge.right * loudness, edge.off ? 1.5f : 1.0f};
}

RoadMix faded(const RoadMix& now, const RoadMix& target, int elapsed_ms) {
  return {faded(now.reach, target.reach, elapsed_ms), faded(now.left, target.left, elapsed_ms), faded(now.right, target.right, elapsed_ms), target.pitch};
}

namespace {
// Struck once, then dying away. The first 2 ms and the last 10 ms go from and to nothing.
std::vector<int16_t> struck(int rate, int ms, double fade, double hz, double loud, double hz_above, double loud_above) {
  std::vector<int16_t> t;
  const int length = rate * ms / 1000;
  for (int i = 0; i < length; i++) {
    const double at = double(i) / rate, turn = 2 * std::numbers::pi * at;
    const double shape = std::exp(-at * fade) * std::min(1.0, i / (rate * 0.002)) * std::min(1.0, (length - 1 - i) / (rate * 0.01));
    t.push_back(sample(shape * (loud * std::sin(turn * hz) + loud_above * std::sin(turn * hz_above))));
  }
  return t;
}
}  // namespace

std::vector<int16_t> wood_pulse(int rate) { return struck(rate, 60, 35, 220, 0.6, 440, 0.12); }
std::vector<int16_t> metal_pulse(int rate) { return struck(rate, 60, 20, 1320, 0.35, 3300, 0.15); }
