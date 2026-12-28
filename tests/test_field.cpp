#include "core/field.h"

#include "doctest.h"

namespace {
const ModText kWords = ModText::load(FTA_ROOT "/text", Lang::Pt);
}

TEST_CASE("the squares of the minefield") {
  CHECK(square_at(35, 95) == Square{0, 0});
  CHECK(square_at(284, 154) == Square{24, 11});
  CHECK_FALSE(square_at(34, 100));
  CHECK_FALSE(square_at(200, 192));
  CHECK(middle_of({3, 11}) == std::pair{70, 152});
  CHECK(square_at(70, 152) == Square{3, 11});
}

TEST_CASE("far and near in squares, also from outside the field") {
  CHECK(squares_words(middle_of({6, 9}), middle_of({4, 6}), kWords) == "3 à frente, 2 à esquerda");
  CHECK(squares_words(middle_of({6, 9}), middle_of({7, 9}), kWords) == "1 à direita");
  CHECK(squares_words(middle_of({6, 9}), middle_of({6, 10}), kWords) == "1 atrás");
  CHECK(squares_words(middle_of({6, 9}), middle_of({6, 9}), kWords) == "aqui");
  CHECK(squares_words({200, 192}, middle_of({16, 11}), kWords) == "8 à frente");
}
