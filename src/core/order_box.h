#pragma once
#include <mutex>
#include <optional>

#include "core/explorer.h"

// One order on its way from the mod's thread to the game's.
class OrderBox {
 public:
  void give(const Order& order, uint64_t now_ms);
  // Without the usual controls the order is thrown away, never kept for later.
  std::optional<Order> take(bool usual_controls, uint64_t now_ms);

 private:
  std::mutex lock_;
  std::optional<Order> waiting_;
  uint64_t time_ = 0;
};
