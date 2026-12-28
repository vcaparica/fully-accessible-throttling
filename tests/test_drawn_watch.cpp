#include "core/drawn_watch.h"

#include "doctest.h"

using Ids = std::vector<int>;

TEST_CASE("what is drawn in a room while Ben is there is news") {
  DrawnWatch w;
  CHECK(w.update(130, {545}, 0).empty());
  CHECK(w.update(130, {545}, 2000).empty());
  CHECK(w.update(130, {554, 545}, 3000) == Ids{554});
  CHECK(w.update(130, {554, 545}, 3100).empty());
  CHECK(w.update(130, {545}, 3200).empty());
  CHECK(w.update(130, {545, 554}, 3300) == Ids{554});
}

TEST_CASE("what a room draws as it opens is not news") {
  DrawnWatch w;
  w.update(130, {}, 0);
  CHECK(w.update(45, {554}, 1000).empty());
  CHECK(w.update(45, {554, 555}, 1900).empty());
  CHECK(w.update(45, {554, 555, 556}, 2100) == Ids{556});
}
