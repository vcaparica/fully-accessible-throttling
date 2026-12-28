#include "core/derby_mix.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <utility>

namespace {
constexpr int kNear = 60, kFar = 700;
constexpr int kSecondAfterMs = 70;
}  // namespace

Pulse pulse(const Bearing& b, int reach, float loudness) {
  const float far = static_cast<float>(std::clamp(b.distance, kNear, kFar) - kNear) / (kFar - kNear);
  const float loud = loudness * (1 - 0.75f * far), side = std::sin(static_cast<float>(b.angle) * std::numbers::pi_v<float> / 180);
  return {.left = loud * std::clamp(1 - side, 0.1f, 1.0f),
          .right = loud * std::clamp(1 + side, 0.1f, 1.0f),
          .pitch = std::abs(b.angle) > 90 ? 0.7f : 1.0f,
          .gap_ms = 150 + static_cast<int>(std::lround(550 * far)),
          .twice = straight_at(b, reach)};
}

bool PulseClock::due(const std::optional<Pulse>& p, int64_t now) {
  if (!p) {
    last_.reset();
    return false;
  }
  if (!last_ || now - *last_ >= p->gap_ms) {
    last_ = now;
    second_to_come_ = p->twice;
    return true;
  }
  return now - *last_ >= kSecondAfterMs && std::exchange(second_to_come_, false);
}
