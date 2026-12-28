#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/tone.h"
#include "doctest.h"

namespace {
double energy(const std::vector<int16_t>& t, int channel) {
  double sum = 0;
  for (size_t i = channel; i < t.size(); i += 2) sum += double(t[i]) * t[i];
  return sum;
}
}  // namespace

TEST_CASE("the loops join without a click") {
  for (int rate : {44100, 48000})
    for (const auto& t : {reach_tone(rate), edge_tone(rate)}) {
      REQUIRE(t.size() == size_t(rate) * 2);
      for (int channel : {0, 1}) CHECK(std::abs(t[channel] - t[t.size() - 2 + channel]) < 655);
    }
}

TEST_CASE("the reach sound is on the right") {
  const auto t = reach_tone(48000);
  CHECK(energy(t, 1) > 0);
  CHECK(energy(t, 1) >= 5 * energy(t, 0));
  CHECK(energy(t, 0) > 0);
}

TEST_CASE("the edge sound can be heard, and is the same on both sides") {
  const auto t = edge_tone(48000);
  CHECK(energy(t, 0) > 0);
  CHECK(energy(t, 0) == energy(t, 1));
}

TEST_CASE("the sounds stay well below the loudest possible") {
  for (const auto& t : {reach_tone(48000), edge_tone(48000)}) CHECK(std::abs(*std::ranges::max_element(t, {}, [](int v) { return std::abs(v); })) < 24000);
}

TEST_CASE("a volume takes 20 ms from nothing to full and back") {
  CHECK(faded(0, 1, 10) == doctest::Approx(0.5));
  CHECK(faded(0.5f, 1, 10) == 1);
  CHECK(faded(1, 0, 5) == doctest::Approx(0.75));
  CHECK(faded(0.2f, 0, 500) == 0);
  CHECK(faded(0.3f, 0.3f, 10) == doctest::Approx(0.3));
}

TEST_CASE("the edge sound gets higher off the road even when its loudness stays the same") {
  const RoadMix at_edge = road_mix(false, {1, 0, false}, 0.3f), beyond = road_mix(false, {1, 0, true}, 0.3f);
  CHECK(at_edge.left == beyond.left);
  const RoadMix now = faded(at_edge, beyond, 10);
  CHECK(now.pitch > at_edge.pitch);
  CHECK(now != at_edge);
  CHECK(faded(beyond, at_edge, 10).pitch == at_edge.pitch);
}

TEST_CASE("each road sound has its own loudness") {
  const RoadMix m = road_mix(true, {0, 0.5f, false}, 0.3f);
  CHECK(m.reach == doctest::Approx(0.3));
  CHECK(m.left == 0);
  CHECK(m.right == doctest::Approx(0.15));
  CHECK(road_mix(true, {1, 1, true}, 0).silent());
}

namespace {
// How much of one frequency there is in a sound.
double part(const std::vector<int16_t>& t, double hz, int rate) {
  double a = 0, b = 0;
  for (size_t i = 0; i < t.size(); i++) a += t[i] * std::cos(6.283185 * hz * i / rate), b += t[i] * std::sin(6.283185 * hz * i / rate);
  return std::sqrt(a * a + b * b);
}
}  // namespace

TEST_CASE("the derby's two pulses are far apart: one low, one high") {
  const auto wood = wood_pulse(48000), metal = metal_pulse(48000);
  CHECK(part(wood, 220, 48000) > 10 * part(wood, 1320, 48000));
  CHECK(part(metal, 1320, 48000) > 10 * part(metal, 220, 48000));
}

TEST_CASE("each pulse starts and ends without a click, and is short") {
  for (const auto& t : {wood_pulse(48000), metal_pulse(48000)}) {
    REQUIRE(t.size() > 1000);
    CHECK(t.size() <= 48000 * 65 / 1000);  // the second of a double one comes 70 ms after the first
    CHECK(std::abs(t.front()) < 655);
    CHECK(std::abs(t.back()) < 655);
    CHECK(std::abs(*std::ranges::max_element(t, {}, [](int v) { return std::abs(v); })) < 24000);
  }
}
