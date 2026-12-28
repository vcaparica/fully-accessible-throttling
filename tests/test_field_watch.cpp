#include "scenes/field_watch.h"

#include "doctest.h"

namespace {
const ModText kWords = ModText::load(FTA_ROOT "/text", Lang::Pt);

struct Crossing {
  FieldWatch watch{kWords};
  Field field;
  int64_t t = 0;
  Crossing() { field.ben = middle_of({10, 8}), field.carried = 1; }
  std::vector<std::string> pass(int ms = 100) {
    std::vector<std::string> all;
    for (auto& n : watch.update(field, t += ms)) all.push_back(n.text);
    return all;
  }
  Answer step(Key k) { return watch.step(k, t); }
};
using Said = std::vector<std::string>;
}  // namespace

TEST_CASE_FIXTURE(Crossing, "a step goes to the middle of the next square, and says what is there and ahead") {
  CHECK(pass().empty());
  field.ground[10][7] = Ground::Tracks;
  const Answer a = step(Key::StepUp);
  CHECK(a.text.empty());
  CHECK(a.order == Order{Action::WalkToPoint, middle_of({10, 7}).first, middle_of({10, 7}).second});
  field.ben.second -= 2;
  CHECK(pass().empty());
  field.ben = middle_of({10, 7});
  CHECK(pass() == Said{"Pegadas. À frente, chão intacto."});
  CHECK(pass().empty());
}

TEST_CASE("German nouns keep their capital inside a sentence") {
  const ModText german = ModText::load(FTA_ROOT "/text", Lang::De);
  FieldWatch watch{german};
  Field field;
  field.ben = middle_of({10, 8}), field.carried = 1;
  field.ground[10][7] = Ground::Crater, field.ground[9][8] = Ground::Tracks;
  watch.update(field, 0);
  const std::string text = watch.now();
  CAPTURE(text);
  CHECK(text.find("Vorn: Krater.") != std::string::npos);
  CHECK(text.find("Links: Spuren.") != std::string::npos);
  CHECK(text.find("Rechts: unberührter Boden.") != std::string::npos);
}

TEST_CASE_FIXTURE(Crossing, "marks at the sides are told as well, but not where Ben came from") {
  field.ground[10][8] = field.ground[11][8] = field.ground[9][8] = field.ground[11][7] = Ground::Tracks;
  field.ground[12][8] = Ground::Crater;
  pass();
  step(Key::StepRight), field.ben = middle_of({11, 8});
  CHECK(pass() == Said{"Pegadas. À frente, pegadas. À direita, cratera."});
}

TEST_CASE_FIXTURE(Crossing, "a slanting way on is told when there is none straight ahead") {
  field.ground[10][7] = field.ground[9][6] = Ground::Tracks;
  pass();
  step(Key::StepUp), field.ben = middle_of({10, 7});
  CHECK(pass() == Said{"Pegadas. À frente, chão intacto. Na diagonal, à frente e à esquerda, pegadas."});
}

TEST_CASE_FIXTURE(Crossing, "a bunny in the way is told") {
  field.bunnies = {middle_of({10, 6})};
  pass();
  step(Key::StepUp), field.ben = middle_of({10, 7});
  CHECK(pass() == Said{"Chão intacto. À frente, um coelho."});
}

TEST_CASE_FIXTURE(Crossing, "Ben refuses, for whatever reason, in the same words") {
  pass();
  step(Key::StepUp);
  CHECK(pass(300).empty());
  CHECK(pass(500) == Said{"Ben fica onde está."});
  CHECK(pass(500).empty());
}

TEST_CASE_FIXTURE(Crossing, "a foot set on a square and drawn back is a refusal too") {
  pass();
  step(Key::StepUp);
  field.ben.second -= 3;
  REQUIRE(square_at(field.ben.first, field.ben.second) == Square{10, 7});
  CHECK(pass().empty());
  field.ben.second += 1;
  CHECK(pass().empty());
  CHECK(pass(800) == Said{"Ben fica onde está."});
}

TEST_CASE_FIXTURE(Crossing, "stopping short of the middle is arriving as well") {
  pass();
  step(Key::StepRight);
  field.ben.first += 6;
  CHECK(pass().empty());
  CHECK(pass(300).size() == 1);
}

TEST_CASE_FIXTURE(Crossing, "a slow walk is not a refusal") {
  pass();
  step(Key::StepRight);
  for (int i = 0; i < 9; i++) {
    field.ben.first++;
    if (square_at(field.ben.first, field.ben.second) == Square{10, 8}) CHECK(pass(300).empty());
  }
}

TEST_CASE_FIXTURE(Crossing, "while Ben walks a step is not taken: every step has its own word") {
  pass();
  step(Key::StepUp);
  CHECK_FALSE(step(Key::StepUp).order);
  CHECK_FALSE(step(Key::StepRight).order);
  field.ben = middle_of({10, 7});
  CHECK_FALSE(pass().empty());
  CHECK(step(Key::StepUp).order->second == middle_of({10, 6}).second);
}

TEST_CASE_FIXTURE(Crossing, "the edges") {
  field.ben = middle_of({0, 5});
  pass();
  CHECK(step(Key::StepLeft).text == "Borda do campo.");
  CHECK_FALSE(step(Key::StepLeft).order);
  field.ben = middle_of({24, 5}), pass();
  CHECK(step(Key::StepRight).text == "Borda do campo.");
}

TEST_CASE_FIXTURE(Crossing, "along the front of the field, and into it") {
  field.ben = {200, 192};
  pass();
  const Order front{Action::WalkToPoint, middle_of({16, 12}).first, middle_of({16, 12}).second};
  CHECK(step(Key::StepUp).order == front);  // first to the front of the field
  field.ground[16][11] = Ground::Tracks;
  field.ben = middle_of({16, 12});
  CHECK(pass() == Said{"Ben está antes do campo. À frente, pegadas."});
  CHECK(step(Key::StepLeft).order == Order{Action::WalkToPoint, middle_of({15, 12}).first, middle_of({15, 12}).second});
  field.ben = middle_of({15, 12});
  CHECK(pass() == Said{"Ben está antes do campo. À frente, chão intacto. Na diagonal, à frente e à direita, pegadas."});
  CHECK(step(Key::StepDown).text == "Ben está antes do campo.");
  CHECK(step(Key::StepUp).order == Order{Action::WalkToPoint, middle_of({15, 11}).first, middle_of({15, 11}).second});
}

TEST_CASE_FIXTURE(Crossing, "the front of the field is shorter than the field") {
  field.ben = middle_of({6, 12}), pass();
  CHECK(step(Key::StepLeft).text == "Borda do campo.");
  field.ben = middle_of({22, 12}), pass();
  CHECK(step(Key::StepRight).text == "Borda do campo.");
  field.ben = {270, 190}, pass();
  CHECK(step(Key::StepLeft).order->object == middle_of({22, 12}).first);
}

TEST_CASE_FIXTURE(Crossing, "out of the field again") {
  field.ben = middle_of({16, 11}), pass();
  CHECK(step(Key::StepDown).order == Order{Action::WalkToPoint, middle_of({16, 12}).first, middle_of({16, 12}).second});
  pass(800);
  field.ben = middle_of({2, 11}), pass();
  CHECK(step(Key::StepDown).text == "Borda do campo.");
}

TEST_CASE_FIXTURE(Crossing, "from the front, D tells where the first row is marked") {
  field.ben = middle_of({16, 12});
  field.ground[13][11] = field.ground[17][11] = Ground::Tracks;
  pass();
  CHECK(watch.now() == "Ben está antes do campo. À frente, chão intacto. Marcas na primeira fileira: 1 à frente, 1 à direita; 1 à frente, 3 à esquerda. Nenhuma cratera de explosão no campo.");
}

TEST_CASE_FIXTURE(Crossing, "from the last row, the other side") {
  field.ben = middle_of({4, 0});
  pass();
  const Answer over = step(Key::StepUp);
  CHECK(over.text.empty());
  CHECK(over.order->second < 95);
  CHECK(pass(200).empty());
  field.ben.second = 90;
  CHECK(pass() == Said{"Ben chega ao outro lado."});
}

TEST_CASE_FIXTURE(Crossing, "an explosion tells where, and only the newest waits") {
  pass();
  field.ground[8][5] = Ground::Crater;
  CHECK(pass() == Said{"Explosão. Cratera: 3 à frente, 2 à esquerda."});
  field.ground[1][5] = field.ground[2][5] = Ground::Crater;
  const auto news = watch.update(field, t += 100);
  REQUIRE(news.size() == 2);
  CHECK(news[0].kind == news[1].kind);
  CHECK_FALSE(news[0].kind.empty());
}

TEST_CASE_FIXTURE(Crossing, "the box, the bunnies and the battery") {
  pass();
  field.box_open = true, field.bunnies = {{152, 184}};
  CHECK(pass() == Said{"Os coelhos saem da caixa, um atrás do outro."});
  field.bunnies.push_back({152, 184});
  CHECK(pass().empty());
  field.bunnies.pop_back(), field.carried = 2;
  CHECK(pass() == Said{"Ben pegou um coelho."});
  field.box_open = false, field.bunnies.clear();
  CHECK(pass().empty());
  field.bunnies = {{152, 184}}, field.carried = 1;
  CHECK(pass() == Said{"Coelho no chão."});
  field.battery = true;
  CHECK(pass() == Said{"Uma pilha caiu no chão."});
}

TEST_CASE_FIXTURE(Crossing, "D tells the ground around, the rows left and the craters, nearest first") {
  CHECK(watch.now().empty());
  field.ground[10][8] = field.ground[10][9] = Ground::Tracks, field.ground[9][8] = field.ground[3][3] = Ground::Crater;
  pass();
  CHECK(watch.now() == "Pegadas. À frente, chão intacto. Atrás, pegadas. À esquerda, cratera. À direita, chão intacto. Faltam 8 fileiras para o outro lado. Crateras: 1 à esquerda; 5 à frente, 7 à esquerda.");
  field.ben = middle_of({4, 0}), field.ground = {};
  pass();
  CHECK(watch.now() == "Chão intacto. Atrás, chão intacto. À esquerda, chão intacto. À direita, chão intacto. Última fileira antes do outro lado. Nenhuma cratera de explosão no campo.");
  field.ben = {200, 192}, pass();
  CHECK(watch.now() == "Ben está antes do campo. Nenhuma marca na primeira fileira. Nenhuma cratera de explosão no campo.");
}

TEST_CASE_FIXTURE(Crossing, "beyond the field, D does not say Ben is in front of it") {
  field.ben = {80, 88};
  pass();
  CHECK(watch.now().starts_with("Ben está do outro lado do campo."));
}

TEST_CASE_FIXTURE(Crossing, "nothing old is said after leaving the field or loading a game") {
  pass();
  step(Key::StepUp);
  CHECK(watch.update(std::nullopt, t += 1000).empty());
  CHECK_FALSE(watch.here());
  field.ground[8][5] = Ground::Crater, field.box_open = true, field.battery = true;
  CHECK(pass(2000).empty());
}

TEST_CASE_FIXTURE(Crossing, "if Ben sets off late, his arrival is told all the same") {
  pass();
  step(Key::StepUp);
  CHECK(pass(800) == Said{"Ben fica onde está."});
  field.ben.second -= 3;
  CHECK(pass().empty());
  field.ben = middle_of({10, 7});
  CHECK(pass() == Said{"Chão intacto. À frente, chão intacto."});
  CHECK(pass().empty());
}

TEST_CASE_FIXTURE(Crossing, "after a refusal another step is taken at once, and an old one is forgotten") {
  pass();
  step(Key::StepUp), pass(800);
  CHECK(step(Key::StepLeft).order);
  field.ben = middle_of({9, 8});
  CHECK(pass().size() == 1);
  step(Key::StepUp), pass(800), pass(4000);
  field.ben = middle_of({9, 7});
  CHECK(pass(1000).empty());
}

TEST_CASE_FIXTURE(Crossing, "one row left") {
  field.ben = middle_of({4, 1}), pass();
  CHECK(watch.now().find("Falta 1 fileira para o outro lado.") != std::string::npos);
}

TEST_CASE_FIXTURE(Crossing, "the battery waits for an explosion to be told") {
  pass();
  field.battery = true;
  const auto news = watch.update(field, t += 100);
  REQUIRE(news.size() == 1);
  CHECK(news[0].kind == "battery");  // said as a change, which is not too old after three seconds
}
