#include "core/turn_keys.h"

namespace {
constexpr int64_t kOneLookMs = 50;        // the game asks more than once in a look
constexpr int64_t kGoesOnMs = 300;        // held for so long, the car goes on turning
constexpr int64_t kForgottenMs = 700;     // pressed while the picture was elsewhere
}  // namespace

void TurnKeys::pressed(bool right, int64_t now) {
  std::scoped_lock hold(lock_);
  waiting_.push_back({right, now});
  last_[right] = now;
}

bool TurnKeys::down(bool right, bool held, int64_t now) {
  std::scoped_lock hold(lock_);
  if (now - look_ >= kOneLookMs) {
    look_ = now, step_ = -1;
    while (!waiting_.empty() && now - waiting_.front().when > kForgottenMs) waiting_.pop_front();
    if (!waiting_.empty()) step_ = waiting_.front().right, waiting_.pop_front();
  }
  if (step_ >= 0) return step_ == int(right);
  return held && now - last_[right] >= kGoesOnMs;
}
