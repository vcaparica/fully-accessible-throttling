#include "core/film_lines.h"
#include "doctest.h"

TEST_CASE("a line shown over many pictures of a film is read once") {
  FilmLines f;
  CHECK(f.is_new(2001, "Um.", 1000));
  for (uint64_t t = 1100; t < 5000; t += 100) CHECK_FALSE(f.is_new(2001, "Um.", t));
  CHECK(f.is_new(2002, "Dois.", 5000));
}

TEST_CASE("two lines on the screen together are each read once") {
  FilmLines f;
  CHECK(f.is_new(1, "Um.", 1000));
  CHECK(f.is_new(2, "Dois.", 1000));
  CHECK_FALSE(f.is_new(1, "Um.", 1100));
  CHECK_FALSE(f.is_new(2, "Dois.", 1100));
}

TEST_CASE("the same words are read again when they come back later or as another line") {
  FilmLines f;
  CHECK(f.is_new(505, "Ahhhf!", 1000));
  CHECK(f.is_new(506, "Ahhhf!", 1100));
  CHECK(f.is_new(505, "Ahhhf!", 9000));
}

TEST_CASE("names in the credits and road signs are not dialogue") {
  FilmLines f;
  CHECK_FALSE(f.is_new(2, "^f02Roy Conrad", 1000));
  CHECK_FALSE(f.is_new(5000, "^f01SA\xCD" "DA", 1000));
  CHECK_FALSE(f.is_new(3, "", 1000));
}
