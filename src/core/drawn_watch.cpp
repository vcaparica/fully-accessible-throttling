#include "core/drawn_watch.h"

#include <algorithm>
#include <iterator>
#include <utility>

std::vector<int> DrawnWatch::update(int room, std::vector<int> drawn, int64_t now_ms) {
  constexpr int64_t kOpens = 1000;
  std::ranges::sort(drawn);
  if (std::exchange(room_, room) != room) entered_ = now_ms;
  std::vector<int> fresh;
  if (now_ms - entered_ >= kOpens) std::ranges::set_difference(drawn, before_, std::back_inserter(fresh));
  before_ = std::move(drawn);
  return fresh;
}
