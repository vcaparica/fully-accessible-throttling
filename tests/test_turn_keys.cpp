#include "core/turn_keys.h"

#include "doctest.h"

namespace {
// The game looks every 108 ms, and in one look asks for the same key more than once.
struct Look {
  TurnKeys keys;
  int64_t now = 0;
  int left = 0, right = 0;  // steps turned
  void look(bool left_held = false, bool right_held = false) {
    now += 108;
    keys.down(true, right_held, now);
    keys.down(false, left_held, now);
    const bool r = keys.down(true, right_held, now + 1), l = keys.down(false, left_held, now + 1);
    right += r, left += l;
  }
};
}  // namespace

TEST_CASE_FIXTURE(Look, "a press between two looks is one step") {
  keys.pressed(true, 10);
  look();
  CHECK(right == 1);
  look();
  CHECK(right == 1);
  CHECK(left == 0);
}

TEST_CASE_FIXTURE(Look, "a press that lasts over two looks is still one step") {
  keys.pressed(false, 100);
  look(true);
  look(true);
  look();
  CHECK(left == 1);
}

TEST_CASE_FIXTURE(Look, "presses quicker than the looks are all counted") {
  for (int i = 0; i < 4; i++) keys.pressed(true, 10 + 20 * i);
  for (int i = 0; i < 6; i++) look();
  CHECK(right == 4);
}

TEST_CASE_FIXTURE(Look, "held down, it goes on turning after a moment") {
  keys.pressed(true, 100);
  look(false, true);  // 108
  look(false, true);  // 216
  look(false, true);  // 324
  CHECK(right == 1);
  look(false, true);  // 432
  look(false, true);  // 540
  CHECK(right == 3);
  look();
  CHECK(right == 3);
}

TEST_CASE_FIXTURE(Look, "left and right pressed one after the other are both counted, never in one look") {
  keys.pressed(true, 10), keys.pressed(false, 30);
  look();
  CHECK(left + right == 1);
  look();
  CHECK(left == 1);
  CHECK(right == 1);
}

TEST_CASE_FIXTURE(Look, "what was pressed while the game did not look is forgotten") {
  keys.pressed(true, 10);
  now = 2000;
  look();
  CHECK(right == 0);
}
