#include "core/control_watch.h"

#include "doctest.h"

TEST_CASE("a scene begins when the controls are taken away, once") {
  ControlWatch w;
  CHECK_FALSE(w.update(174, true));
  CHECK(w.update(174, false));
  CHECK_FALSE(w.update(174, false));
  CHECK_FALSE(w.update(174, true));
  CHECK(w.update(174, false));
}

TEST_CASE("arriving somewhere without the controls is no scene of that place") {
  ControlWatch w;
  CHECK_FALSE(w.update(3, false));
  CHECK_FALSE(w.update(3, true));
  CHECK_FALSE(w.update(174, false));
  CHECK_FALSE(w.update(174, false));
}
