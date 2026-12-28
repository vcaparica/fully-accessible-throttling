#include "core/bearing.h"

#include "doctest.h"

TEST_CASE("the angle is from the driver's seat, and more is to the right") {
  CHECK(bearing(100, 100, 0, 200, 100) == Bearing{0, 100});
  CHECK(bearing(100, 100, 0, 100, 200) == Bearing{90, 100});  // lower on the screen
  CHECK(bearing(100, 100, 0, 100, 0) == Bearing{-90, 100});
  CHECK(bearing(100, 100, 0, 0, 100) == Bearing{180, 100});
  CHECK(bearing(100, 100, 90, 200, 100) == Bearing{90, 100});
  CHECK(bearing(100, 100, 180, 100, 0) == Bearing{90, 100});
  CHECK(bearing(100, 100, 350, 200, 90).angle == -16);  // not the long way round
  CHECK(bearing(100, 100, 270, 100, 100) == Bearing{0, 0});
}

TEST_CASE("a side is told in taps of the key that turns the car, ten degrees each") {
  const ModText pt = ModText::load(FTA_ROOT "/text", Lang::Pt), en = ModText::load(FTA_ROOT "/text", Lang::En);
  const auto side = [&](int angle) { return side_words({angle, 100}, 18, pt); };
  CHECK(side(0) == "bem à frente");
  CHECK(side(-10) == "bem à frente");
  CHECK(side_words({4, 700}, 18, pt) == "à frente, menos de um toque à direita");
  CHECK(side_words({-4, 700}, 18, pt) == "à frente, menos de um toque à esquerda");
  CHECK(side_words({5, 700}, 18, pt) == "à frente, 1 toque à direita");
  CHECK(side(11) == "à frente, 1 toque à direita");
  CHECK(side(-14) == "à frente, 1 toque à esquerda");
  CHECK(side(15) == "à frente, 2 toques à direita");
  CHECK(side(30) == "à frente, 3 toques à direita");
  CHECK(side(-30) == "à frente, 3 toques à esquerda");
  CHECK(side(90) == "9 toques à direita");
  CHECK(side(-90) == "9 toques à esquerda");
  CHECK(side(130) == "atrás, 13 toques à direita");
  CHECK(side(-130) == "atrás, 13 toques à esquerda");
  CHECK(side(180) == "atrás, 18 toques à direita");
  CHECK(side(-175) == "atrás, 18 toques à esquerda");
  CHECK(side_words({130, 100}, 18, en) == "behind, 13 taps right");
}

TEST_CASE("distance is told in cars, and in the singular for one") {
  const ModText pt = ModText::load(FTA_ROOT "/text", Lang::Pt);
  CHECK(distance_words({0, 60}, pt) == "encostado");
  CHECK(distance_words({0, 74}, pt) == "encostado");
  CHECK(distance_words({0, 80}, pt) == "1 carro");
  CHECK(distance_words({0, 124}, pt) == "2 carros");
  CHECK(distance_words({0, 620}, pt) == "10 carros");
}

TEST_CASE("straight ahead means that driving on gets there") {
  CHECK(straight_at({0, 700}, 8));
  CHECK(straight_at({2, 200}, 8));
  CHECK_FALSE(straight_at({3, 200}, 8));
  CHECK_FALSE(straight_at({-10, 200}, 8));
  CHECK(straight_at({-10, 40}, 8));
  CHECK(straight_at({10, 100}, 20));
  CHECK_FALSE(straight_at({180, 100}, 20));
  CHECK_FALSE(straight_at({91, 5}, 20));
}
