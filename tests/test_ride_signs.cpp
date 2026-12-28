#include "core/ride_signs.h"
#include "doctest.h"

TEST_CASE("a film is known by its name alone, in small letters") {
  CHECK(film_name("data\\WR2_BEN.san") == "wr2_ben");
  CHECK(film_name("tomine.SAN") == "tomine");
  CHECK(film_name("DATA/lift.x/liftmace") == "liftmace");
  CHECK(film_name("") == "");
}

TEST_CASE("the road is not a film, though the name of the last film is still there") {
  CHECK(is_film(0, "realride.san"));
  CHECK_FALSE(is_film(9, "realride.san"));
  CHECK_FALSE(is_film(0, nullptr));
}
