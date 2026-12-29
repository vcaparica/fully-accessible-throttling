#include "core/menu_walk.h"
#include "doctest.h"

TEST_CASE("Up and Down move one button") {
  CHECK(menu_step(5, 0, Arrow::Down) == 1);
  CHECK(menu_step(5, 3, Arrow::Up) == 2);
}

TEST_CASE("the list stops at both ends, on the button that is there") {
  CHECK(menu_step(5, 4, Arrow::Down) == 4);
  CHECK(menu_step(5, 0, Arrow::Up) == 0);
  CHECK(menu_step(1, 0, Arrow::Down) == 0);
}

TEST_CASE("with nothing highlighted, Down takes the first button and Up the last") {
  CHECK(menu_step(5, std::nullopt, Arrow::Down) == 0);
  CHECK(menu_step(5, std::nullopt, Arrow::Up) == 4);
  CHECK(menu_step(3, 7, Arrow::Down) == 0);  // the list has become shorter
  CHECK(menu_step(3, 3, Arrow::Up) == 2);
}

TEST_CASE("Left and Right lead nowhere") {
  for (Arrow key : {Arrow::Left, Arrow::Right}) {
    CHECK_FALSE(menu_step(5, 2, key));
    CHECK_FALSE(menu_step(5, std::nullopt, key));
  }
}

TEST_CASE("an empty list leads nowhere") {
  for (Arrow key : {Arrow::Up, Arrow::Down, Arrow::Left, Arrow::Right}) CHECK_FALSE(menu_step(0, std::nullopt, key));
}

TEST_CASE("two refused moves running give a menu's arrow keys back to the game") {
  MenuTrust trust;
  CHECK(trust.ours(1));
  trust.moved(1, false);
  CHECK(trust.ours(1));
  trust.moved(1, false);
  CHECK_FALSE(trust.ours(1));
  CHECK_FALSE(trust.ours(1));
}

TEST_CASE("a move that arrives clears the count") {
  MenuTrust trust;
  trust.moved(1, false);
  trust.moved(1, true);
  trust.moved(1, false);
  CHECK(trust.ours(1));
}

TEST_CASE("the keys are given back for that menu only") {
  MenuTrust trust;
  trust.moved(1, false);
  trust.moved(2, false);  // another menu: counted from nothing
  CHECK(trust.ours(2));
  trust.moved(2, false);
  CHECK_FALSE(trust.ours(2));
  CHECK(trust.ours(1));
  trust.moved(1, false);
  CHECK(trust.ours(1));
}
