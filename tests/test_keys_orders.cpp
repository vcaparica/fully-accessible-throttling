#include "core/arrival.h"
#include "core/key_box.h"
#include "core/order_box.h"
#include "doctest.h"

TEST_CASE("of two orders given before the game takes one, the later is left") {
  OrderBox box;
  box.give({Action::Look, 1}, 0);
  box.give({Action::Kick, 2}, 0);
  CHECK(box.take(true, 10) == Order{Action::Kick, 2});
  CHECK_FALSE(box.take(true, 10));
}

TEST_CASE("an order is dropped, not kept, when control is lost") {
  OrderBox box;
  box.give({Action::Look, 1}, 0);
  CHECK_FALSE(box.take(false, 10));
  CHECK_FALSE(box.take(true, 10));
}

TEST_CASE("keys are the game's until the mod keeps them") {
  KeyBox box;
  CHECK_FALSE(box.down(0x27, false, false));
  CHECK(box.take().empty());
  box.keep(true, false);
  CHECK(box.down(0x27, false, false));
  CHECK(box.down(0x0D, false, false));
  CHECK(box.down('E', false, false));
  CHECK(box.take() == std::vector{Key::Right, Key::Enter, Key::Look});
  CHECK(box.take().empty());
}

TEST_CASE("every key has its meaning") {
  KeyBox box;
  box.keep(true, true);
  for (int code : {0x25, 0x26, 0x27, 0x28, 0x0D, 0x1B, int('E'), int('T'), int('K'), int('P'), int('W'), int('I'), int('D')}) CHECK(box.down(code, false, false));
  CHECK(box.take() == std::vector{Key::Left, Key::Up, Key::Right, Key::Down, Key::Enter, Key::Escape, Key::Look, Key::Mouth, Key::Kick, Key::Hands, Key::Walk,
                                  Key::Carried, Key::Describe});
}

TEST_CASE("other keys, and those with Control, always go to the game") {
  KeyBox box;
  box.keep(true, true);
  CHECK_FALSE(box.down(0x09, false, false));  // Tab
  CHECK_FALSE(box.down('E', false, true));
  CHECK(box.take().empty());
}

TEST_CASE("escape is the game's unless there is something to stop") {
  KeyBox box;
  box.keep(true, false);
  CHECK_FALSE(box.down(0x1B, false, false));
  box.keep(true, true);
  CHECK(box.down(0x1B, false, false));
}

TEST_CASE("a held key goes through things, but gives no second order") {
  KeyBox box;
  box.keep(true, false);
  box.down(0x27, false, false);
  CHECK(box.down(0x27, true, false));
  box.down(0x0D, false, false);
  CHECK(box.down(0x0D, true, false));  // still not for the game
  CHECK(box.take() == std::vector{Key::Right, Key::Right, Key::Enter});
}

TEST_CASE("a key goes up where it went down") {
  KeyBox box;
  box.keep(true, false);
  box.down(0x0D, false, false);
  CHECK(box.character());
  box.keep(false, false);
  CHECK(box.down(0x0D, true, false));  // held on into a cutscene: must not skip anything there
  CHECK(box.up(0x0D));
  CHECK_FALSE(box.up(0x0D));
  CHECK_FALSE(box.down(0x27, false, false));
  CHECK_FALSE(box.character());
  box.keep(true, false);
  CHECK_FALSE(box.up(0x27));
}

TEST_CASE("keys pressed before control was lost are forgotten") {
  KeyBox box;
  box.keep(true, false);
  box.down(0x0D, false, false);
  box.keep(false, false);
  box.keep(true, false);
  CHECK(box.take().empty());
}

TEST_CASE("arriving is said once a room, when the controls have been there for a moment") {
  Arrival a;
  CHECK_FALSE(a.update(27, false, 0));
  CHECK_FALSE(a.update(27, true, 1000));
  CHECK_FALSE(a.update(27, false, 1200));
  CHECK_FALSE(a.update(27, true, 1300));
  CHECK_FALSE(a.update(27, true, 1599));
  CHECK(a.update(27, true, 1600));
  CHECK_FALSE(a.update(27, true, 1700));
  CHECK_FALSE(a.update(27, false, 9000));
  CHECK_FALSE(a.update(27, true, 9999));
  CHECK_FALSE(a.update(27, true, 12000));
  a.update(20, true, 13000);
  CHECK(a.update(20, true, 13300));
}

TEST_CASE("the place is told again after a long scene elsewhere: the player has the controls back") {
  Arrival a;
  a.update(70, true, 0);
  a.update(70, true, 100);
  REQUIRE(a.update(70, true, 400));
  a.update(65, false, 1000);  // a short look elsewhere
  a.update(70, true, 20900);
  a.update(70, true, 21000);
  CHECK_FALSE(a.update(70, true, 21400));
  a.update(133, false, 30000);
  a.update(134, false, 40000);
  a.update(70, false, 50000);
  a.update(70, true, 51000);
  CHECK_FALSE(a.update(70, true, 51200));
  CHECK(a.update(70, true, 51400));
  CHECK_FALSE(a.update(70, true, 90000));
}

TEST_CASE("the place is told again after a film, however short: a film of a loss, and the rest skipped") {
  Arrival a;
  a.update(70, true, 0, false);
  a.update(70, true, 100, false);
  REQUIRE(a.update(70, true, 400, false));
  a.update(1, false, 1000, true);
  a.update(164, false, 6000, false);
  a.update(70, true, 8000, false);
  a.update(70, true, 8100, false);
  CHECK(a.update(70, true, 8400, false));
  CHECK_FALSE(a.update(70, true, 9000, false));
}

TEST_CASE("the game's skip keys are noticed, but stay the game's") {
  KeyBox box;
  CHECK(box.take_skip() == Skip::None);
  CHECK_FALSE(box.down(0xBE, false, false));  // the period
  CHECK(box.take_skip() == Skip::Line);
  CHECK(box.take_skip() == Skip::None);
  CHECK_FALSE(box.down(0x08, false, false));  // Backspace
  CHECK(box.take_skip() == Skip::Scene);
}

TEST_CASE("the number keys are kept only when asked for") {
  KeyBox box;
  box.keep(true, false);
  CHECK_FALSE(box.down('1', false, false));
  box.keep(true, false, true);
  CHECK(box.down('1', false, false));
  CHECK(box.down('9', false, false));
  CHECK(box.down(0x62, false, false));  // the 2 of the number pad
  CHECK_FALSE(box.down('0', false, false));
  CHECK(box.take() == std::vector{Key::One, Key::Nine, Key::Two});
}

TEST_CASE("an order the game did not take at once, as during a film, is forgotten") {
  OrderBox box;
  box.give({Action::Look, 1}, 1000);
  CHECK(box.take(true, 1400) == Order{Action::Look, 1});
  box.give({Action::Look, 1}, 1000);
  CHECK_FALSE(box.take(true, 1600));
}

TEST_CASE("Shift with an arrow is a step where there are squares, and an arrow elsewhere") {
  KeyBox box;
  box.keep(true, false);
  CHECK(box.down(0x26, false, false, true));
  CHECK(box.take() == std::vector{Key::Up});
  box.keep(true, false, false, true);
  for (int code : {0x25, 0x26, 0x27, 0x28}) CHECK(box.down(code, false, false, true));
  CHECK(box.down(0x26, false, false));
  CHECK(box.take() == std::vector{Key::StepLeft, Key::StepUp, Key::StepRight, Key::StepDown, Key::Up});
  CHECK(box.down(0x26, true, false, true));  // held: no second step
  CHECK(box.take().empty());
}
