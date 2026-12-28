#include "scenes/derby_watch.h"

#include "doctest.h"

namespace {
struct Arena {
  ModText words = ModText::load(FTA_ROOT "/text", Lang::Pt);
  DerbyWatch watch{words};
  Derby d;
  int64_t t = 0;
  bool driving = false;
  Arena() {
    d.cars = {{Car::Ben, {480, 190, 0}}, {Car::Mo, {850, 75, 0}}, {Car::Blue, {650, 100, 0}}, {Car::Orange, {600, 260, 180, 5}}, {Car::Green, {100, 300, 0, 5}}};
    now();
  }
  CarNow& ben() { return d.cars[Car::Ben]; }
  CarNow& orange() { return d.cars[Car::Orange]; }
  // What is said in the next tenth of a second, one after another.
  std::string now() {
    std::string all;
    for (int i = 0; i < 10; i++, t += 10)
      for (const auto& n : watch.update(d, t, driving)) all += (all.empty() ? "" : " ") + n.text, last = n.priority;
    return all;
  }
  Priority last{};
};
}  // namespace

TEST_CASE_FIXTURE(Arena, "entering the arena says nothing by itself") {
  DerbyWatch fresh(words);
  d.orange_stalled = true, ben().ramp = RampPart::Left;
  CHECK(fresh.update(d, 0).empty());
  CHECK(fresh.update(d, 100).empty());
}

TEST_CASE_FIXTURE(Arena, "up a ramp, into the air and down again") {
  ben().ramp = RampPart::Left;
  CHECK(now() == "Na rampa da esquerda.");
  CHECK(last == Priority::Warning);
  CHECK(now().empty());
  ben().ramp = RampPart::None, ben().air = 4;
  CHECK(now() == "No ar!");
  ben().air = 0, d.landed = Car::Ben;
  CHECK(now() == "De volta ao chão.");
  d.landed.reset();
  CHECK(now().empty());
}

TEST_CASE_FIXTURE(Arena, "falling off the side, and rolling back down") {
  ben().ramp = RampPart::Right;
  CHECK(now() == "Na rampa da direita.");
  ben().ramp = RampPart::None, ben().air = 2;
  CHECK(now() == "Caiu da rampa.");
  ben().air = 0, d.landed = Car::Ben;
  CHECK(now().empty());
  d.landed.reset(), ben().ramp = RampPart::Right;
  now();
  ben().ramp = RampPart::None;
  CHECK(now() == "Saiu da rampa.");
}

TEST_CASE_FIXTURE(Arena, "landing on the orange car is told with its stall, once, and the bounce is not") {
  ben().air = 4;
  now();
  ben() = {560, 240, 0, 5}, d.landed = Car::Ben, d.orange_stalled = true, orange().stun = 20;
  CHECK(now() == "Caiu em cima do carro laranja. Ele parou.");
  CHECK(last == Priority::Warning);
  d.landed.reset(), ben().air = 2, orange().stun = 19;
  CHECK(now().empty());
  ben().air = 0, d.landed = Car::Ben;
  CHECK(now().empty());
  t += 1500;
  d.landed.reset(), ben().air = 2;
  now();
  ben().air = 0, d.landed = Car::Ben, orange().stun = 20;
  CHECK(now().empty());  // the last of its hops
}

TEST_CASE_FIXTURE(Arena, "the stall is found out even when it is seen a moment after the landing") {
  ben().air = 4;
  now();
  ben() = {560, 240, 0, 5}, d.landed = Car::Ben;
  CHECK(watch.update(d, t).empty());
  t += 10, d.orange_stalled = true, orange().stun = 20;
  CHECK(now() == "Caiu em cima do carro laranja. Ele parou.");
}

TEST_CASE_FIXTURE(Arena, "landing on another car") {
  ben().air = 4;
  now();
  ben() = {130, 290, 0, 5}, d.landed = Car::Ben, d.cars[Car::Green].stun = 20;
  CHECK(now() == "Caiu em cima do carro verde.");
}

TEST_CASE_FIXTURE(Arena, "the orange car moving again is said at once") {
  d.orange_stalled = true;
  CHECK(now() == "O carro laranja parou.");
  d.orange_stalled = false;
  CHECK(now() == "O carro laranja voltou a andar.");
  CHECK(last == Priority::Warning);
}

TEST_CASE_FIXTURE(Arena, "the orange car partly on the ramp, then over it: two events that nothing drops") {
  orange() = {926, 290, 90, 3, 0, 0, RampPart::Right};
  CHECK(now() == "Carro laranja em parte na rampa da direita.");
  CHECK(last == Priority::Change);
  CHECK(now().empty());
  orange() = {926, 215, 90, 4, 0, 2};
  CHECK(now().empty());  // still falling
  orange() = {926, 190, 90, 1};
  CHECK(now() == "Carro laranja passou por cima da rampa da direita.");
  CHECK(last == Priority::Change);
  CHECK(now().empty());
}

TEST_CASE_FIXTURE(Arena, "the orange car slipping back is not over") {
  orange() = {926, 290, 90, 3, 0, 0, RampPart::Right};
  now();
  orange() = {926, 320, 90, 3};
  CHECK(now() == "Carro laranja saiu da rampa.");
}

TEST_CASE_FIXTURE(Arena, "the left ramp has its high end on the right") {
  orange() = {300, 230, 0, 3, 0, 0, RampPart::Left};
  CHECK(now() == "Carro laranja em parte na rampa da esquerda.");
  orange() = {420, 230, 0, 3};
  CHECK(now() == "Carro laranja passou por cima da rampa da esquerda.");
}

TEST_CASE_FIXTURE(Arena, "a crash names the car, and pushing it is one long crash") {
  d.cars[Car::Green] = {530, 190, 0, 5, 6}, ben().stun = 6;
  CHECK(now() == "Batida: carro verde.");
  CHECK(last == Priority::Event);
  for (int i = 0; i < 40; i++) {
    ben().stun = d.cars[Car::Green].stun = i % 2 ? 6 : 2;
    CHECK(now().empty());
  }
  d.cars[Car::Green] = {100, 300, 0, 5}, ben().stun = 0;
  for (int i = 0; i < 25; i++) now();
  d.cars[Car::Green] = {530, 190, 0, 5, 6}, ben().stun = 6;
  CHECK(now() == "Batida: carro verde.");
}

TEST_CASE_FIXTURE(Arena, "crashes between other cars, and into a wall, name nobody") {
  d.cars[Car::Green] = {600, 300, 0, 5, 6}, orange().stun = 6;
  CHECK(now().empty());
  ben().stun = 5;
  CHECK(now().empty());
}

TEST_CASE_FIXTURE(Arena, "a car that is only near is not the one Ben has hit") {
  ben() = {480, 190, 0}, d.cars[Car::Mo] = {480, 240, 0, 10};  // side by side, half a car apart
  now();
  ben().stun = 7;  // a wall
  CHECK(now().empty());
  ben().stun = 0;
  now();
  d.cars[Car::Mo] = {480, 220, 0, 10}, ben().stun = 7;
  CHECK(now() == "Batida: carro de Mo.");
}

TEST_CASE_FIXTURE(Arena, "a crash does not hide a landing in the same moment") {
  ben().air = 4;
  now();
  ben() = {560, 240, 0, 5, 6}, d.landed = Car::Ben, d.orange_stalled = true, orange().stun = 20;
  d.cars[Car::Green] = {540, 270, 0, 5, 6};
  CHECK(now().find("Caiu em cima do carro laranja. Ele parou.") != std::string::npos);
}

TEST_CASE_FIXTURE(Arena, "borders are news") {
  ben().y = 40;
  CHECK(now() == "Borda de cima, no centro.");
  CHECK(last == Priority::Event);
}

TEST_CASE_FIXTURE(Arena, "coming back from inside the car says only what has changed") {
  CHECK(watch.update({}, t).empty());
  t += 3000;
  CHECK(now().empty());
  watch.update({}, t);
  d.orange_stalled = true;
  CHECK(now() == "O carro laranja parou.");
  watch.reset();
  d.orange_stalled = false;
  CHECK(now().empty());
}

TEST_CASE_FIXTURE(Arena, "the keys tell where a car is and how it is") {
  ben() = {480, 190, 0};
  orange() = {600, 260, 180, 5};
  CHECK(watch.tell(1, d) == "Carro laranja: à frente, 3 toques à direita, 2 carros. Andando.");
  d.orange_stalled = true;
  CHECK(watch.tell(1, d) == "Carro laranja: à frente, 3 toques à direita, 2 carros. Parado. Dele até a subida da rampa da esquerda: 5 carros e meio para a esquerda, meio carro para cima.");
  orange() = {926, 290, 90, 3, 0, 0, RampPart::Right};
  CHECK(watch.tell(1, d) == "Carro laranja: à frente, 1 toque à direita, 7 carros. Parado. Na rampa da direita.");
  CHECK(watch.tell(4, d) == "Carro azul: à frente, 3 toques à esquerda, 3 carros.");
  CHECK(watch.tell(5, d).starts_with("Carro de Mo: "));
  CHECK(watch.tell(6, d).starts_with("Carro verde: atrás"));
}

TEST_CASE_FIXTURE(Arena, "how far the stalled orange car is from the ramp followed") {
  watch.tell(3, d);
  d.orange_stalled = true;
  const auto to_ramp = [&](int x, int y) {
    orange() = {x, y, 180};
    const auto text = watch.tell(1, d);
    return text.substr(text.find("Parado. ") + 8);
  };
  CHECK(to_ramp(616, 306) == "Dele até a subida da rampa da direita: 5 carros para a direita.");
  CHECK(to_ramp(864, 337) == "Dele até a subida da rampa da direita: 1 carro para a direita, meio carro para cima.");
  CHECK(to_ramp(930, 213) == "Dele até a subida da rampa da direita: 1 carro e meio para baixo.");
  CHECK(to_ramp(930, 314) == "Está bem na subida da rampa da direita.");
}

TEST_CASE_FIXTURE(Arena, "a ramp is told from its way in, with the side Ben is on, and is then followed") {
  CHECK(watch.ramp_followed() == RampPart::Left);
  ben() = {100, 239, 0};
  CHECK(watch.tell(2, d) == "Rampa da esquerda: bem à frente, 3 carros. Você está do lado da subida.");
  CHECK(watch.to_ramp(d) == Bearing{0, 159});
  ben() = {100, 224, 0};
  CHECK(watch.tell(2, d) == "Rampa da esquerda: à frente, 1 toque à direita, 3 carros. Você está do lado da subida.");
  ben() = {480, 239, 180};
  CHECK(watch.tell(2, d) == "Rampa da esquerda: bem à frente, 4 carros. Você está do lado alto.");
  ben() = {320, 340, 90};
  CHECK(watch.tell(2, d).ends_with("Você está ao lado dela."));
  ben() = {926, 340, 90};
  CHECK(watch.tell(3, d).ends_with("Você está do lado da subida."));
  CHECK(watch.ramp_followed() == RampPart::Right);
  ben() = {926, 100, 270};
  CHECK(watch.tell(3, d).ends_with("Você está do lado alto."));
  ben() = {926, 260, 90, 0, 0, 0, RampPart::Right};
  CHECK(watch.tell(3, d) == "Você está na rampa da direita.");
}

TEST_CASE_FIXTURE(Arena, "a finished turn tells the new direction, once, and exactly level is told apart") {
  ben().heading = 40;
  std::string all;
  for (int i = 0; i < 6; i++) all += now();
  CHECK(all == "Para cima e para a direita.");
  CHECK(last == Priority::Event);
  all.clear();
  for (int h = 50; h <= 90; h += 10) ben().heading = h, all += now();  // turning all the time
  CHECK(all.empty());
  for (int i = 0; i < 6; i++) all += now();
  CHECK(all == "Bem para cima.");
  ben().heading = 100, all.clear();
  for (int i = 0; i < 6; i++) all += now();
  CHECK(all == "Para cima, um pouco à esquerda.");
  ben().heading = 110, all.clear();
  for (int i = 0; i < 6; i++) all += now();
  CHECK(all.empty());
}

TEST_CASE_FIXTURE(Arena, "driving without moving is told once, with what is in the way") {
  const auto after = [&](int tenths) {
    std::string all;
    for (int i = 0; i < tenths; i++) all += now();
    return all;
  };
  CHECK(after(20).empty());  // standing still by choice
  driving = true;
  CHECK(after(8).empty());
  CHECK(after(20) == "Não sai do lugar.");
  CHECK(last == Priority::Event);
  ben() = {410, 230, 180}, driving = false;
  after(5), driving = true;
  CHECK(after(20) == "Não sai do lugar. Rampa da esquerda.");
  ben() = {600, 310, 90}, orange() = {600, 260, 180, 0}, driving = false;
  after(5), driving = true;
  CHECK(after(20) == "Não sai do lugar. Carro laranja.");
  for (int i = 0; i < 20; i++) {
    ben().x += 5;
    CHECK(now().find("Não sai") == std::string::npos);
  }
}

TEST_CASE_FIXTURE(Arena, "every heading says on which side of straight it is") {
  const auto facing = [&](int heading) {
    ben() = {480, 190, heading};
    return watch.place(d).substr(std::string("No centro. Virado ").size());
  };
  CHECK(facing(0) == "bem para a direita.");
  CHECK(facing(20) == "para a direita, um pouco para cima.");
  CHECK(facing(30) == "para cima e para a direita.");
  CHECK(facing(60) == "para cima e para a direita.");
  CHECK(facing(70) == "para cima, um pouco à direita.");
  CHECK(facing(90) == "bem para cima.");
  CHECK(facing(110) == "para cima, um pouco à esquerda.");
  CHECK(facing(160) == "para a esquerda, um pouco para cima.");
  CHECK(facing(200) == "para a esquerda, um pouco para baixo.");
  CHECK(facing(250) == "para baixo, um pouco à esquerda.");
  CHECK(facing(290) == "para baixo, um pouco à direita.");
  CHECK(facing(320) == "para baixo e para a direita.");
  CHECK(facing(350) == "para a direita, um pouco para baixo.");
}

TEST_CASE_FIXTURE(Arena, "D tells the place and where the car points") {
  ben() = {480, 340, 0};
  CHECK(watch.place(d) == "Embaixo, no centro. Virado bem para a direita.");
  ben() = {480, 190, 130};
  CHECK(watch.place(d) == "No centro. Virado para cima e para a esquerda.");
  ben() = {300, 230, 350, 0, 0, 0, RampPart::Left};
  CHECK(watch.place(d) == "No meio, à esquerda. Virado para a direita, um pouco para baixo. Na rampa da esquerda.");
}

TEST_CASE_FIXTURE(Arena, "holding the arrow through a scene inside the car is not being stuck") {
  driving = true, ben().x += 1;
  now();
  for (int i = 0; i < 30; i++, t += 100) watch.update({}, t, true);
  CHECK(watch.update(d, t, true).empty());
  t += 500;
  CHECK(watch.update(d, t, true).empty());
}

TEST_CASE("what became of the orange car is not lost when another warning cuts it") {
  Warnings w;
  CHECK(w.join("O carro laranja voltou a andar.", true, 0) == "O carro laranja voltou a andar.");
  CHECK(w.join("No ar!", false, 800) == "No ar! O carro laranja voltou a andar.");
  CHECK(w.join("Caiu da rampa.", false, 1500) == "Caiu da rampa. O carro laranja voltou a andar.");
  CHECK(w.join("No ar!", false, 9000) == "No ar!");
  w.join("O carro laranja voltou a andar.", true, 20000);
  CHECK(w.join("O carro laranja parou.", true, 20500) == "O carro laranja parou.");
}
