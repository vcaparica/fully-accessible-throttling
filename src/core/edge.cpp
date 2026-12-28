#include "core/edge.h"

#include <algorithm>

EdgeCue edge_cue(const std::optional<RoadEdges>& edges, int ben_x) {
  if (!edges) return {};
  constexpr float kHeardFrom = 60;
  auto near = [](int distance) { return std::clamp(1 - distance / kHeardFrom, 0.0f, 1.0f); };
  const int left = ben_x - edges->left, right = edges->right - ben_x;
  return {near(left), near(right), left < 0 || right < 0};
}
