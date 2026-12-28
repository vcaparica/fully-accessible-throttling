#include "core/borders.h"

#include "doctest.h"

TEST_CASE("each of the eight areas is named") {
  const auto first = [](int x, int y) { return Borders{}.update(x, y); };
  CHECK(first(30, 90) == "border.top.left");
  CHECK(first(150, 40) == "border.top.left");
  CHECK(first(480, 40) == "border.top.center");
  CHECK(first(850, 40) == "border.top.right");
  CHECK(first(30, 190) == "border.middle.left");
  CHECK(first(930, 190) == "border.middle.right");
  CHECK(first(100, 360) == "border.bottom.left");
  CHECK(first(480, 360) == "border.bottom.center");
  CHECK(first(800, 360) == "border.bottom.right");
  CHECK(first(480, 190).empty());
  CHECK(first(480, 340).empty());  // there is still room below
  CHECK(first(30, 60) == "border.top.left");  // the left wall, high up
}

TEST_CASE("staying at a border, or trembling at its margin, says it once") {
  Borders b;
  CHECK(b.update(480, 50) == "border.top.center");
  CHECK(b.update(480, 50).empty());
  CHECK(b.update(480, 65).empty());
  CHECK(b.update(480, 50).empty());
  CHECK(b.update(480, 120).empty());
  CHECK(b.update(480, 50) == "border.top.center");
}

TEST_CASE("sliding into the next area says the new one, and not back and forth at the seam") {
  Borders b;
  b.update(300, 40);
  CHECK(b.update(345, 40).empty());  // just over the seam at 328
  CHECK(b.update(380, 40) == "border.top.center");
  CHECK(b.update(320, 40).empty());
  CHECK(b.update(270, 40) == "border.top.left");
}

TEST_CASE("reaching the corner itself, where two walls meet, is news in its area; leaving it for the same area is not") {
  Borders b;
  CHECK(b.update(150, 40) == "border.top.left");
  CHECK(b.update(35, 40) == "corner.top.left");
  CHECK(b.update(77, 40).empty());  // thrown back by the wall
  CHECK(b.update(32, 40).empty());
  CHECK(b.update(150, 40).empty());
  CHECK(b.update(40, 40) == "corner.top.left");
  CHECK(b.update(32, 190) == "border.middle.left");
  CHECK(Borders{}.update(925, 370) == "corner.bottom.right");
}

TEST_CASE("the nine parts of the arena have names") {
  CHECK(Borders::area(480, 190) == "area.middle.center");
  CHECK(Borders::area(100, 300) == "area.bottom.left");
  CHECK(Borders::area(900, 100) == "area.top.right");
}
