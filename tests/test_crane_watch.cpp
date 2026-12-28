#include "scenes/crane_watch.h"

#include "doctest.h"

namespace {
const ModText kWords = ModText::load(std::filesystem::path(FTA_ROOT) / "text", Lang::Pt);
constexpr int kPower = 7, kLeft = 3, kRight = 4, kUp = 5, kDown = 6;

struct Cab {
  CraneWatch watch{kWords};
  Crane crane{.magnet = {1, 2}, .height = 3, .below = 13};
  int64_t time = 0;

  Cab() { settle(); }
  std::string settle() {  // half a second in which nothing moves
    std::string all;
    for (int i = 0; i < 50; i++) all += watch.update(crane, {}, time += 10);
    return all;
  }
  // A control is used, the game takes the controls away for a while, and after is what it leaves behind.
  std::string pull(int control, const Crane& after) {
    std::string all = watch.update(crane, control, time += 10);
    crane = after;
    crane.settled = false;
    for (int i = 0; i < 80; i++) all += watch.update(crane, {}, time += 10);
    CHECK(all.empty());
    crane.settled = true;
    return settle();
  }
  Crane with(auto change) {
    Crane c = crane;
    change(c);
    return c;
  }
};
}  // namespace

TEST_CASE_FIXTURE(Cab, "going into the cab says nothing by itself") {
  CHECK(settle().empty());
  CraneWatch fresh{kWords};
  for (int t = 0; t < 2000; t += 10) CHECK(fresh.update(crane, {}, t).empty());
}

TEST_CASE_FIXTURE(Cab, "before the meat is given, a move tells whether a car is below") {
  CHECK(pull(kRight, with([](Crane& c) { c.magnet = {2, 2}, c.below = 16; })) == "Carro embaixo.");
  CHECK(pull(kRight, with([](Crane& c) { c.magnet = {2, 1}, c.below = 0; })) == "Nada embaixo.");
}

TEST_CASE_FIXTURE(Cab, "coming over the car with the meat is said once, each time it happens") {
  crane.meat = Cell{1, 2}, crane.meat_car = 13;
  settle();
  CHECK(pull(kRight, with([](Crane& c) { c.magnet = {2, 1}, c.below = 0; })) == "Carro com a carne: 1 à esquerda, 1 para perto.");
  CHECK(pull(kLeft, with([](Crane& c) { c.magnet = {1, 2}, c.below = 13; })) == "Sobre o carro com a carne.");
  CHECK(settle().empty());
  CHECK(pull(kRight, with([](Crane& c) { c.magnet = {0, 1}, c.below = 11; })) == "Carro com a carne: 1 à direita, 1 para perto. Carro embaixo.");
  CHECK(pull(kLeft, with([](Crane& c) { c.magnet = {1, 2}, c.below = 13; })) == "Sobre o carro com a carne.");
}

TEST_CASE_FIXTURE(Cab, "another car on top of the one with the meat is told") {
  crane.meat = Cell{1, 1}, crane.meat_car = 13;
  settle();
  CHECK(pull(1, with([](Crane& c) { c.magnet = {1, 1}, c.below = 12; })) == "Sobre o carro com a carne, que está debaixo de outro.");
}

TEST_CASE_FIXTURE(Cab, "a lever that moved nothing says so") {
  CHECK(pull(kUp, crane) == "Não se moveu.");
  CHECK(settle().empty());
}

TEST_CASE_FIXTURE(Cab, "a lever pulled while the last one still moves is not a refusal of its own") {
  auto after = with([](Crane& c) { c.magnet = {2, 2}, c.below = 0, c.settled = false; });
  watch.update(crane, kRight, time += 10);
  crane = after;
  watch.update(crane, kRight, time += 10);
  crane.settled = true;
  CHECK(settle() == "Nada embaixo.");
}

TEST_CASE_FIXTURE(Cab, "up and down tell the height, and when the magnet touches a car") {
  CHECK(pull(kDown, with([](Crane& c) { c.height = 2; })) == "Altura 2.");
  CHECK(pull(kDown, with([](Crane& c) { c.height = 1; })) == "Altura 1.");
  CHECK(pull(kDown, with([](Crane& c) { c.height = 0, c.touching = true; })) == "Altura mínima. Encostado no carro.");
  CHECK(pull(kUp, with([](Crane& c) { c.height = 3, c.touching = false; })) == "Altura máxima.");
}

TEST_CASE_FIXTURE(Cab, "power, taking and dropping are each said once") {
  CHECK(pull(kPower, with([](Crane& c) { c.power = true; })) == "Ímã ligado.");
  CHECK(pull(kPower, with([](Crane& c) { c.power = false; })) == "Ímã desligado.");
  CHECK(pull(kPower, with([](Crane& c) { c.power = true, c.held = 13, c.below = 0; })) == "Ímã ligado. Pegou um carro.");
  CHECK(settle().empty());
  CHECK(pull(kPower, with([](Crane& c) { c.power = false, c.held = 0, c.below = 13; })) == "Ímã desligado. Soltou o carro.");
}

TEST_CASE_FIXTURE(Cab, "power that goes off again by itself is told as off") {
  CHECK(pull(kPower, crane) == "Ímã desligado.");
}

TEST_CASE_FIXTURE(Cab, "power and the car taken a moment later are one piece of news") {
  crane.power = true;
  std::string all;
  for (int i = 0; i < 20; i++) all += watch.update(crane, i ? std::nullopt : std::optional(kPower), time += 10);
  crane.settled = false;
  for (int i = 0; i < 100; i++) all += watch.update(crane, {}, time += 10);
  crane.settled = true, crane.held = 13, crane.below = 0;
  CHECK(all + settle() == "Ímã ligado. Pegou um carro.");
}

TEST_CASE_FIXTURE(Cab, "the car with the dog is told apart from the others") {
  crane.meat = Cell{1, 2}, crane.meat_car = 13;
  settle();
  CHECK(pull(kPower, with([](Crane& c) { c.power = true, c.held = 13, c.below = 0, c.meat_held = true; })) == "Ímã ligado. Pegou o carro com o cachorro.");
  CHECK(pull(kUp, with([](Crane& c) { c.height = 1; })) == "Altura 1.");
  CHECK(pull(kRight, with([](Crane& c) { c.magnet = {2, 2}, c.meat = Cell{2, 2}, c.below = 16; })) == "Carro embaixo.");
}

TEST_CASE_FIXTURE(Cab, "what the mouse did is told as well") {
  crane.magnet = {2, 2}, crane.below = 0;
  CHECK(settle() == "Nada embaixo.");
}

TEST_CASE_FIXTURE(Cab, "coming back to the cab is a new beginning") {
  watch.update({}, {}, time += 10);
  crane.magnet = {3, 3};
  CHECK(settle().empty());
}

TEST_CASE_FIXTURE(Cab, "a lever pulled just before leaving is forgotten") {
  watch.update(crane, 8, time += 10);
  watch.update({}, {}, time += 10);
  CHECK(settle().empty());
}

TEST_CASE_FIXTURE(Cab, "D tells place, power, car, meat and dog, in that order") {
  crane.dog = Cell{3, 1};
  CHECK(watch.now(crane) == "Ímã na coluna 2, fileira 3. Altura máxima. Ímã desligado. Carro embaixo. Cachorro: 2 à direita, 1 para o fundo.");
  crane.dog.reset(), crane.meat = Cell{3, 2}, crane.meat_car = 10, crane.power = true, crane.below = 0;
  CHECK(watch.now(crane) == "Ímã na coluna 2, fileira 3. Altura máxima. Ímã ligado. Nada embaixo. Carro com a carne: 2 à direita.");
  crane.meat = crane.magnet, crane.held = 10, crane.meat_held = true;
  CHECK(watch.now(crane) == "Ímã na coluna 2, fileira 3. Altura máxima. Ímã ligado. Segurando o carro com o cachorro. Nada embaixo.");
  crane.meat = Cell{0, 0}, crane.held = 13, crane.meat_held = false;
  CHECK(watch.now(crane) == "Ímã na coluna 2, fileira 3. Altura máxima. Ímã ligado. Segurando um carro. Nada embaixo. Carro com a carne: 1 à esquerda, 2 para o fundo.");
  crane.meat = crane.magnet, crane.held = 0, crane.below = 10, crane.height = 0, crane.touching = true;
  CHECK(watch.now(crane) == "Ímã na coluna 2, fileira 3. Altura mínima. Encostado no carro. Ímã ligado. Sobre o carro com a carne.");
  crane.meat.reset(), crane.dog = crane.magnet, crane.below = 0, crane.touching = false;
  CHECK(watch.now(crane).ends_with("Nada embaixo. Cachorro embaixo do ímã."));
}

namespace {
constexpr Yard kYard{.room = 28, .on_ground = true, .dog_here = true};
}

TEST_CASE("the meat given is said once, on the ground") {
  YardWatch y;
  CHECK(y.update(kYard).empty());
  Yard fed = kYard;
  fed.meat = true, fed.dog_here = false;
  CHECK(y.update(fed) == "yard.meat");
  CHECK(y.update(fed).empty());
  y.update({.room = 91, .on_ground = true, .meat = true});
  CHECK(y.update(fed).empty());  // coming back
}

TEST_CASE("a saved game with the meat given says nothing") {
  YardWatch y;
  CHECK(y.update({.room = 28, .on_ground = true, .meat = true}).empty());
}

TEST_CASE("the dog chasing Ben out is said once") {
  YardWatch y;
  y.update(kYard);
  Yard out = kYard;
  out.room = 91, out.dog_here = false;
  CHECK(y.update(out).empty());  // the dog comes a little later
  out.dog_here = true;
  CHECK(y.update(out) == "yard.chase");
  CHECK(y.update(out).empty());
}

TEST_CASE("the dog in the junkyard after something else is no chase from the ground") {
  YardWatch y;
  y.update({.room = 80});
  CHECK(y.update({.room = 91, .on_ground = true, .dog_here = true}).empty());
  y.update({.room = 28, .on_ground = false});  // the cab
  CHECK(y.update({.room = 91, .on_ground = false, .dog_here = true}).empty());
}
