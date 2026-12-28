#include "core/derby_mix.h"

#include <vector>

#include "doctest.h"

TEST_CASE("nearer is louder and faster") {
  const Pulse near = pulse({0, 60}, 11, 1), middle = pulse({0, 380}, 11, 1), far = pulse({0, 700}, 11, 1);
  CHECK(near.gap_ms == 150);
  CHECK(middle.gap_ms == 425);
  CHECK(far.gap_ms == 700);
  CHECK(near.left == doctest::Approx(1));
  CHECK(far.left == doctest::Approx(0.25));
  CHECK(pulse({0, 5}, 11, 1) == near);
  CHECK(pulse({0, 950}, 11, 1) == far);
}

TEST_CASE("it is louder on its own side, and never quite silent on the other") {
  const Pulse right = pulse({90, 60}, 11, 1), left = pulse({-90, 60}, 11, 1), some = pulse({30, 60}, 11, 1);
  CHECK(right.right == doctest::Approx(1));
  CHECK(right.left == doctest::Approx(0.1));
  CHECK(left.left == doctest::Approx(1));
  CHECK(left.right == doctest::Approx(0.1));
  CHECK(some.right == doctest::Approx(1));
  CHECK(some.left == doctest::Approx(0.5));
}

TEST_CASE("behind Ben it is lower") {
  CHECK(pulse({90, 60}, 11, 1).pitch == 1);
  CHECK(pulse({91, 60}, 11, 1).pitch == doctest::Approx(0.7));
  CHECK(pulse({180, 60}, 11, 1).pitch == doctest::Approx(0.7));
}

TEST_CASE("straight ahead is a double pulse") {
  CHECK(pulse({10, 60}, 11, 1).twice);
  CHECK(pulse({-10, 60}, 11, 1).twice);
  CHECK_FALSE(pulse({11, 60}, 11, 1).twice);
  CHECK_FALSE(pulse({180, 60}, 11, 1).twice);
}

TEST_CASE("loudness counts, and off is silence") {
  CHECK(pulse({0, 60}, 11, 0.3f).left == doctest::Approx(0.3));
  const Pulse off = pulse({90, 60}, 11, 0);
  CHECK(off.left == 0);
  CHECK(off.right == 0);
}

namespace {
std::vector<int> starts(const std::optional<Pulse>& p, int until, PulseClock clock = {}) {
  std::vector<int> all;
  for (int t = 0; t <= until; t += 10)
    if (clock.due(p, t)) all.push_back(t);
  return all;
}
}  // namespace

TEST_CASE("pulses come at their gap, and a double one has its second soon after") {
  CHECK(starts(Pulse{1, 1, 1, 400, false}, 1000) == std::vector{0, 400, 800});
  CHECK(starts(Pulse{1, 1, 1, 400, true}, 1000) == std::vector{0, 70, 400, 470, 800, 870});
  CHECK(starts({}, 1000).empty());
}

TEST_CASE("coming nearer is heard at once, without waiting for the old gap") {
  PulseClock c;
  CHECK(c.due(Pulse{1, 1, 1, 700, false}, 0));
  CHECK_FALSE(c.due(Pulse{1, 1, 1, 150, false}, 100));
  CHECK(c.due(Pulse{1, 1, 1, 150, false}, 150));
}
