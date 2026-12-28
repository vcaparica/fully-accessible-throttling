#include "core/fresh_list.h"

#include "doctest.h"

namespace {
std::vector<Thing> things(std::initializer_list<int> ids) {
  std::vector<Thing> all;
  for (int id : ids) all.push_back({id, 0, 0, 8, 8, ""});
  return all;
}
}  // namespace

TEST_CASE("the things of the room before are not those of the new one") {
  FreshList f;
  CHECK(f.is_fresh(28, things({192, 193})));
  CHECK(f.is_fresh(28, things({192, 193, 195})));
  CHECK_FALSE(f.is_fresh(91, things({192, 193})));  // one of them could not be touched any more
  CHECK_FALSE(f.is_fresh(91, things({195})));
  CHECK(f.is_fresh(91, things({461, 462})));
  CHECK_FALSE(f.is_fresh(28, things({461, 462})));
  CHECK(f.is_fresh(28, things({192})));
}

TEST_CASE("a room with nothing to touch is fresh, and so is the first one") {
  FreshList f;
  CHECK(f.is_fresh(1, {}));
  CHECK(f.is_fresh(2, things({5})));
  CHECK(f.is_fresh(3, {}));
  CHECK(f.is_fresh(2, things({5})));
}
