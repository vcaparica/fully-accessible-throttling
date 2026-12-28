#include "core/line_box.h"
#include "doctest.h"

TEST_CASE("skipping drops the lines before it and keeps the one after it") {
  LineBox box;
  box.add({1});
  box.skip();
  box.add({2});
  const auto taken = box.take();
  CHECK(taken.skipped);
  CHECK_FALSE(taken.scene);
  box.skip(true);
  CHECK(box.take().scene);
  CHECK(taken.lines == std::vector<LineBox::Line>{{2}});
  CHECK_FALSE(box.take().skipped);
}
