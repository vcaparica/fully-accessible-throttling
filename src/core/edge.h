#pragma once
#include <optional>

#include "core/ride_signs.h"

// How near Ben is to each edge of the road: 0 far, 1 at the edge or beyond it.
struct EdgeCue {
  float left = 0, right = 0;
  bool off = false;  // off the road, and being hurt
};
EdgeCue edge_cue(const std::optional<RoadEdges>& edges, int ben_x);
