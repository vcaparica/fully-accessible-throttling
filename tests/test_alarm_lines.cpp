#include "core/alarm_lines.h"

#include "doctest.h"

TEST_CASE("the alarm of the truck's computer is said once for each time the monitor is opened") {
  AlarmLines alarm;
  using Lines = std::vector<AlarmLines::Line>;
  const auto left = [&](Lines lines, int room) {
    alarm.filter(lines, room);
    return lines;
  };
  const AlarmLines::Line stolen{1, 2}, back{3}, ben{4};
  CHECK(left({stolen, stolen}, 170) == Lines{stolen});
  CHECK(left({stolen, back}, 170) == Lines{back});
  CHECK(left({}, 1).empty());
  CHECK(left({back, ben}, 1) == Lines{ben});  // into the film
  CHECK(left({ben, ben}, 1) == Lines{ben, ben});
  CHECK(left({}, 150).empty());
  CHECK(left({stolen}, 170) == Lines{stolen});
  CHECK(left({ben}, 174) == Lines{ben});
  CHECK(left({ben, ben}, 174) == Lines{ben, ben});
}
