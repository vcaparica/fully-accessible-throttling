#include "core/edge.h"
#include "doctest.h"

namespace {
const RoadEdges road{40, 280};
}

TEST_CASE("in the middle of the road both edges are quiet") {
  const auto c = edge_cue(road, 160);
  CHECK(c.left == 0);
  CHECK(c.right == 0);
  CHECK_FALSE(c.off);
}

TEST_CASE("the edge that comes nearer grows, the other one does not") {
  CHECK(edge_cue(road, 219).right == 0);
  CHECK(edge_cue(road, 250).right == doctest::Approx(0.5));
  CHECK(edge_cue(road, 250).left == 0);
  CHECK(edge_cue(road, 70).left == doctest::Approx(0.5));
  CHECK(edge_cue(road, 70).right == 0);
  CHECK(edge_cue(road, 280).right == 1);
  CHECK_FALSE(edge_cue(road, 280).off);
}

TEST_CASE("beyond an edge Ben is off the road, on that side") {
  CHECK(edge_cue(road, 281).off);
  CHECK(edge_cue(road, 320).right == 1);
  CHECK(edge_cue(road, 39).off);
  CHECK(edge_cue(road, 0).left == 1);
}

TEST_CASE("where the road has no edges there is nothing to hear") {
  const auto c = edge_cue(std::nullopt, 320);
  CHECK(c.right == 0);
  CHECK_FALSE(c.off);
}
