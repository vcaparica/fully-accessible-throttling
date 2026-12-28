#include "core/order_box.h"

#include <utility>

namespace {
constexpr uint64_t kLifeMs = 500;  // the game asks many times a second, but not during a film
}

void OrderBox::give(const Order& order, uint64_t now_ms) {
  std::scoped_lock hold(lock_);
  waiting_ = order;
  time_ = now_ms;
}

std::optional<Order> OrderBox::take(bool usual_controls, uint64_t now_ms) {
  std::scoped_lock hold(lock_);
  const auto order = std::exchange(waiting_, {});
  return usual_controls && now_ms - time_ <= kLifeMs ? order : std::nullopt;
}
