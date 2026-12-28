#include <process.h>

#include <filesystem>
#include <fstream>

#include "core/explorer.h"
#include "core/place_words.h"
#include "doctest.h"

namespace {
ModText words(const std::string& name, const std::string& lines) {
  const auto folder = std::filesystem::temp_directory_path() / ("fta_explorer" + std::to_string(_getpid()));
  std::filesystem::create_directories(folder);
  std::ofstream(folder / (name + ".pt.txt"), std::ios::binary) << lines;
  return ModText::load(folder, Lang::Pt, name + ".");
}

const Thing kSign{183, 0, 8, 120, 40, "Placa"}, kChain{187, 216, 16, 24, 136, "Corrente"};
const Thing kExit{185, 296, 0, 24, 200, "", true, ExitWay::Right};

struct Room {
  UiText game;
  ModText own = ModText::load(std::filesystem::path(FTA_ROOT) / "text", Lang::Pt);
  ModText mine = words("names", "153 = Gazua\n155 = Carne\n");
  ModText rooms = words("rooms", "27.name = Portão do ferro-velho\n27.text = Um portão alto.\n132.name = Jogo da faca\n132.arrive = Seis, cinco.\n20.name = Torre de gasolina\n");
  Explorer e{Names{game, mine, own}, own, rooms};
  void now(std::vector<Thing> things, std::vector<int> carried = {}, int room = 27) { e.update(room, std::move(things), std::move(carried), 160, 180); }
};
}  // namespace

TEST_CASE("where a thing is, from Ben") {
  const auto own = ModText::load(std::filesystem::path(FTA_ROOT) / "text", Lang::Pt);
  auto at = [&](int x, int y, int w, int h) { return place_words(160, 150, Thing{1, x, y, w, h, ""}, own); };
  CHECK(at(100, 100, 100, 50) == "aqui");           // Ben is in front of it
  CHECK(at(170, 140, 10, 10) == "aqui");            // 10 units away
  CHECK(at(80, 140, 40, 10) == "à esquerda");
  CHECK(at(200, 140, 10, 10) == "à direita");
  CHECK(at(320, 140, 10, 10) == "à direita, longe");
  CHECK(at(319, 140, 10, 10) == "à direita");
  CHECK(at(200, 100, 10, 10) == "à direita, mais ao fundo");
  CHECK(at(200, 116, 10, 10) == "à direita");       // 24 units is still level
  CHECK(at(200, 165, 10, 10) == "à direita, mais à frente");
}

TEST_CASE_FIXTURE(Room, "things are gone through from left to right, and around") {
  now({kExit, kChain, kSign});
  CHECK(e.next(1) == "Placa, à esquerda, mais ao fundo");
  CHECK(e.next(1) == "Corrente, à direita, mais ao fundo");
  CHECK(e.next(1) == "Saída à direita");
  CHECK(e.next(1).starts_with("Placa"));
  CHECK(e.next(-1) == "Saída à direita");
}

TEST_CASE_FIXTURE(Room, "a thing without a name, that is no way out, is not there") {
  now({kSign, Thing{211, 88, 112, 96, 32, ""}, kExit});
  CHECK(e.next(1).starts_with("Placa"));
  CHECK(e.next(1) == "Saída à direita");
}

TEST_CASE_FIXTURE(Room, "going back first gives the last thing") {
  now({kSign, kChain});
  CHECK(e.next(-1).starts_with("Corrente"));
}

TEST_CASE_FIXTURE(Room, "something that is seen only for a moment becomes the chosen thing without a word") {
  now({kSign, kChain});
  e.next(1), e.next_action(1);
  Thing cane{378, 200, 100, 10, 10, "Cane"};
  cane.hands_first = true;
  now({kSign, kChain, cane});
  e.point_at(378);
  CHECK(e.news().empty());
  CHECK(e.act().order == Order{Action::Hands, 378});
  e.point_at(999);  // not there
  CHECK(e.act().order == Order{Action::Hands, 378});
}

TEST_CASE_FIXTURE(Room, "when it is gone, what was chosen before it is chosen again") {
  now({kSign, kChain});
  e.next(1), e.next(1);
  const auto before = e.act(Action::Hands).order;
  Thing cane{378, 200, 100, 10, 10, "Cane"};
  now({kSign, kChain, cane});
  e.point_at(378);
  now({kSign, kChain});
  CHECK(e.act(Action::Hands).order == before);
  now({kSign, kChain, cane});
  e.point_at(378), e.next(1);  // the player has gone on
  const auto after = e.act(Action::Hands).order;
  now({kSign, kChain});
  CHECK(e.act(Action::Hands).order == after);
}

TEST_CASE_FIXTURE(Room, "it does not close the list of carried things nor stop their use") {
  now({kSign, kChain}, {153});
  e.open_or_close(), e.next(1);
  e.point_at(kChain.id);
  CHECK(e.busy());
  CHECK(e.next(1) == "Gazua");
}

TEST_CASE_FIXTURE(Room, "an empty room says so") {
  now({});
  CHECK(e.next(1) == "Nada aqui");
  CHECK(e.act().text == "Nada aqui");
  CHECK_FALSE(e.act().order);
}

TEST_CASE_FIXTURE(Room, "the actions, in order, and around") {
  now({kSign});
  e.next(1);
  CHECK(e.next_action(1).text == "Mãos");
  CHECK(e.next_action(1).text == "Chutar");
  CHECK(e.next_action(1).text == "Boca");
  CHECK(e.next_action(1).text == "Andar");
  CHECK(e.next_action(1).text == "Olhar");
  CHECK(e.next_action(-1).text == "Andar");
}

TEST_CASE_FIXTURE(Room, "enter looks first, and does the chosen action after that") {
  now({kSign});
  e.next(1);
  auto a = e.act();
  CHECK(a.text == "Olhar");
  CHECK(a.order == Order{Action::Look, 183});
  e.next_action(1);
  CHECK(e.act().order == Order{Action::Hands, 183});
}

TEST_CASE_FIXTURE(Room, "a new choice goes back to the first action") {
  now({kSign, kChain});
  e.next(1);
  e.next_action(1);
  e.next(1);
  CHECK(e.act().order == Order{Action::Look, 187});
}

TEST_CASE_FIXTURE(Room, "a letter does its action at once and keeps the chosen one") {
  now({kSign});
  e.next(1);
  auto a = e.act(Action::Kick);
  CHECK(a.text == "Chutar");
  CHECK(a.order == Order{Action::Kick, 183});
  CHECK(e.act().order == Order{Action::Look, 183});
}

TEST_CASE_FIXTURE(Room, "enter with nothing chosen says the first thing and does nothing") {
  now({kSign});
  auto a = e.act();
  CHECK(a.text.starts_with("Placa"));
  CHECK_FALSE(a.order);
}

TEST_CASE_FIXTURE(Room, "an exit can only be walked to") {
  now({kExit});
  e.next(1);
  CHECK(e.next_action(1).text == "Andar");
  CHECK(e.act().order == Order{Action::Walk, 185});
  CHECK(e.act(Action::Kick).order == std::nullopt);
  CHECK(e.act(Action::Kick).text == "Chutar: aqui não. Enter: Andar.");
}

TEST_CASE_FIXTURE(Room, "walking to an object is walking to its foot") {
  now({kChain});
  e.next(1);
  CHECK(e.act(Action::Walk).order == Order{Action::WalkToPoint, 228, 152});
}

TEST_CASE_FIXTURE(Room, "the choice stays while the thing is there") {
  now({kSign, kChain});
  e.next(1);
  e.next(1);
  now({kChain, kExit, kSign});
  CHECK(e.act().order == Order{Action::Look, 187});
}

TEST_CASE_FIXTURE(Room, "a thing that has gone is not acted on") {
  now({kSign, kChain, kExit});
  e.next(1);
  e.next(1);
  now({kSign, kExit});
  auto a = e.act();
  CHECK_FALSE(a.order);
  CHECK(a.text == "Corrente não está mais aqui");
  CHECK_FALSE(e.act(Action::Kick).order);
  CHECK(e.next(1) == "Saída à direita");  // goes on from where it was
}

TEST_CASE_FIXTURE(Room, "another room starts anew") {
  now({kSign, kChain});
  e.next(1);
  e.next(1);
  now({kSign, kChain}, {}, 28);
  CHECK_FALSE(e.act().order);
}

TEST_CASE_FIXTURE(Room, "things alike have numbers that do not change when Ben walks") {
  Thing a{1, 0, 100, 20, 50, "Monitor"}, b{2, 30, 100, 20, 50, "Monitor"}, c{3, 300, 100, 20, 80, "Monitor"};
  now({a, b, c});
  CHECK(e.next(1) == "Monitor 1, à esquerda, mais ao fundo");
  CHECK(e.next(1) == "Monitor 2, à esquerda, mais ao fundo");
  CHECK(e.next(1) == "Monitor 3, à direita");
  e.update(27, {a, b, c}, {}, 20, 150);
  CHECK(e.next(1) == "Monitor 1, aqui");
  CHECK(e.next(1) == "Monitor 2, aqui");
}

TEST_CASE_FIXTURE(Room, "two exits the same way get their places") {
  now({Thing{10, 0, 20, 40, 100, "", true, ExitWay::Away}, Thing{11, 250, 20, 40, 100, "", true, ExitWay::Away}});
  CHECK(e.next(1) == "Saída ao fundo 1, à esquerda, mais ao fundo");
}

TEST_CASE_FIXTURE(Room, "an exit already taken says where it leads") {
  now({kExit});
  e.next(1);
  e.act();
  now({kSign}, {}, 20);
  now({kExit}, {}, 27);
  CHECK(e.next(1) == "Saída à direita: Torre de gasolina");
}

TEST_CASE_FIXTURE(Room, "a part of the floor can only be walked onto") {
  Thing floor{23159, 137, 128, 56, 11, ""};
  floor.step_on = true;
  now({floor});
  e.next(1);
  CHECK(e.act().order == Order{Action::WalkToPoint, 165, 139});
  CHECK_FALSE(e.act(Action::Look).order);
}

TEST_CASE_FIXTURE(Room, "an exit into a close-up is not taken for the way to the rest of that room") {
  rooms = words("cab", "27.name = Portão do ferro-velho\n28.name = Pátio dos carros\n28.close = Cabine do guindaste\n");
  Explorer yard{Names{game, mine, own}, own, rooms};
  Thing lever = kSign;
  lever.click = Thing::Click::Place;
  yard.update(27, {kExit}, {}, 0, 0);
  yard.next(1);
  yard.act();
  yard.update(28, {lever}, {}, 0, 0);
  yard.update(27, {kExit}, {}, 0, 0);
  CHECK(yard.next(1) == "Saída à direita: Cabine do guindaste");
  yard.act();
  yard.update(28, {kSign}, {}, 0, 0);
  yard.update(27, {kExit}, {}, 0, 0);
  CHECK(yard.next(1) == "Saída à direita: Pátio dos carros");
}

TEST_CASE_FIXTURE(Room, "a refused exit teaches nothing") {
  now({kExit, kSign});
  e.next(-1);
  e.act();
  e.next(1);
  e.act();  // Ben does something else instead
  now({kSign}, {}, 20);
  now({kExit}, {}, 27);
  CHECK(e.next(1) == "Saída à direita");
}

TEST_CASE_FIXTURE(Room, "arriving says the place and how much there is") {
  now({kSign, kChain, kExit});
  CHECK(e.arrival() == "Portão do ferro-velho. 3 coisas");
  now({kSign}, {}, 99);
  CHECK(e.arrival() == "1 coisa");
  now({}, {}, 27);
  CHECK(e.arrival() == "Portão do ferro-velho. Nada aqui");
  now({kSign}, {}, 132);
  CHECK(e.arrival() == "Jogo da faca. 1 coisa. Seis, cinco.");
}

TEST_CASE_FIXTURE(Room, "what Ben carries") {
  now({kSign}, {153, 155});
  CHECK(e.open_or_close() == "Ben carrega 2 coisas. Gazua");
  CHECK(e.next(1) == "Carne");
  CHECK(e.next(1) == "Gazua");
  CHECK(e.act().order == Order{Action::Look, 153});
  CHECK(e.next_action(1).text == "Usar");
  CHECK(e.next_action(1).text == "Olhar");
  CHECK(e.open_or_close() == "Lista fechada");
  now({kSign}, {153});
  CHECK(e.open_or_close() == "Ben carrega 1 coisa. Gazua");
  e.cancel();
  now({kSign}, {});
  CHECK(e.open_or_close() == "Ben não carrega nada");
  CHECK(e.next(1).starts_with("Placa"));  // no empty list stays open
}

TEST_CASE_FIXTURE(Room, "a carried thing is used on a thing of the room") {
  now({kSign, kChain}, {153, 155});
  e.open_or_close();
  e.next_action(1);
  auto a = e.act();
  CHECK_FALSE(a.order);
  CHECK(a.text == "Usar Gazua com");
  e.next(1);
  e.next(1);
  a = e.act();
  CHECK(a.text == "Usar");
  CHECK(a.order == Order{Action::Use, 153, 187});
  CHECK(e.act().order == Order{Action::Look, 187});  // once only
}

TEST_CASE_FIXTURE(Room, "a carried thing is used on another one") {
  now({kSign}, {153, 155});
  e.open_or_close();
  e.act(Action::Use);
  e.open_or_close();
  e.next(1);
  CHECK(e.act().order == Order{Action::Use, 153, 155});
}

TEST_CASE_FIXTURE(Room, "escape stops using, then closes the list, then is the game's") {
  now({kSign}, {153});
  e.open_or_close();
  e.act(Action::Use);
  CHECK(e.cancel() == "Usar, cancelado");
  e.next(1);
  CHECK(e.act().order == Order{Action::Look, 183});
  e.open_or_close();
  CHECK(e.cancel() == "Lista fechada. Placa, à esquerda, mais ao fundo");
  CHECK(e.cancel().empty());
}

TEST_CASE_FIXTURE(Room, "a carried thing that is gone is not used") {
  now({kSign}, {153, 155});
  e.open_or_close();
  e.act(Action::Use);
  now({kSign}, {155});
  e.next(1);
  auto a = e.act();
  CHECK_FALSE(a.order.value_or(Order{Action::Look, 0}).action == Action::Use);
}

namespace {
struct Levers : Room {
  ModText mine = words("levers", "364 = Alavanca\n364.0 = Alavanca, embaixo\n364.2 = Alavanca, em cima\n");
  Explorer e{Names{game, mine, own}, own, rooms};
  void now(int look, int room = 66) {
    Thing lever{364, 150, 96, 24, 64, "Lamp lever"}, reel{365, 0, 0, 24, 64, "Reel"};
    lever.look = look;
    reel.look = look;
    e.update(room, {reel, lever}, {}, 160, 180);
  }
};
}  // namespace

TEST_CASE_FIXTURE(Levers, "the chosen thing says its new position") {
  now(0);
  e.next(1);
  CHECK(e.next(1).starts_with("Alavanca, embaixo"));
  CHECK(e.news().empty());
  now(2);
  CHECK(e.news() == "Alavanca, em cima");
  now(2);
  CHECK(e.news().empty());
  now(0, 67);  // elsewhere, and back
  now(2);
  CHECK(e.news().empty());
}

TEST_CASE_FIXTURE(Levers, "a thing that only moves in the picture says nothing") {
  now(0);
  CHECK(e.next(1).starts_with("Reel"));
  now(1);
  CHECK(e.news().empty());
}

namespace {
struct Safe : Room {
  ModText mine = words("safe", "63001 = Primeiro número\n63002 = Segundo número\n63013 = Botão\n");
  Explorer e{Names{game, mine, own}, own, rooms};
  Thing dial(int n, int value) {
    Thing t{63000 + n, 100 + 30 * n, 20, 0, 0, ""};
    t.click = Thing::Click::Place;
    t.value = value;
    t.turn_down = {80 + 30 * n, 50};
    return t;
  }
  std::vector<Thing> all(int a, int b) {
    Thing button{63013, 50, 120, 0, 0, ""};
    button.click = Thing::Click::Place;
    return {dial(1, a), dial(2, b), button};
  }
  void now(std::vector<Thing> things) { e.update(63, std::move(things), {153}, 160, 200); }
};
Thing line(int n, const std::string& text) {
  Thing t{169000 + n, 0, 0, 0, 0, text};
  t.click = Thing::Click::Line;
  return t;
}
}  // namespace

TEST_CASE_FIXTURE(Safe, "in a close-up, things keep their order, have no place, and are clicked") {
  now(all(4, 0));
  CHECK(e.next(1) == "Primeiro número, 4");
  CHECK(e.next(1) == "Segundo número, 0");
  CHECK(e.next(1) == "Botão");
  CHECK(e.next_action(1).text == "Clicar");
  const auto a = e.act();
  CHECK(a.text == "Clicar");
  CHECK(a.order == Order{Action::Click, 50, 120});
  CHECK_FALSE(e.act(Action::Kick).order);
  CHECK(e.open_or_close().empty());
}

TEST_CASE_FIXTURE(Safe, "a number is turned with up and down, and says its new value") {
  now(all(4, 0));
  e.next(1);
  CHECK(e.next_action(-1).order == Order{Action::Click, 130, 20});  // the up arrow
  CHECK(e.next_action(-1).text.empty());
  CHECK(e.next_action(1).order == Order{Action::Click, 110, 50});
  CHECK(e.news().empty());
  now(all(5, 0));
  CHECK(e.news() == "5");
  CHECK(e.news().empty());
  CHECK_FALSE(e.act().order);
  CHECK(e.act().text == "Primeiro número, 5");
  now(all(5, 1));  // not the chosen one
  CHECK(e.news().empty());
}

TEST_CASE_FIXTURE(Safe, "a number key acts at once") {
  now(all(4, 0));
  CHECK(e.nth(3).order == Order{Action::Click, 50, 120});
  CHECK(e.nth(3).text.empty());
  CHECK_FALSE(e.nth(4).order);
  CHECK_FALSE(e.nth(0).order);
  e.update(27, {kSign}, {}, 160, 180);
  CHECK_FALSE(e.nth(1).order);
}

TEST_CASE_FIXTURE(Safe, "words on a monitor are clicked by their number, and a new page is read") {
  now({line(49, "TAKEOFF"), line(50, "cargo"), line(51, "engine")});
  e.next(1);
  e.next(1);
  CHECK(e.act().order == Order{Action::ClickLine, 50});
  now({line(49, "TAKEOFF"), line(50, "cargo"), line(51, "engine")});
  CHECK(e.news().empty());
  now({line(49, "CARGO"), line(50, "hold")});
  CHECK(e.news() == "CARGO. 2 coisas");
  CHECK(e.next(1) == "CARGO");
}

TEST_CASE_FIXTURE(Safe, "arriving brings no news of its own") {
  now(all(4, 0));
  CHECK(e.news().empty());
  e.update(27, {kSign}, {}, 160, 180);
  CHECK(e.news().empty());
}

TEST_CASE_FIXTURE(Safe, "a room that stops being a close-up starts anew, with its other name") {
  ModText rooms = words("lid", "10.name = Beco\n10.close = Dentro da caçamba\n10.text = Um beco.\n");
  Explorer in{Names{game, mine, own}, own, rooms};
  in.update(10, all(1, 2), {}, 160, 200);
  CHECK(in.arrival() == "Dentro da caçamba. 3 coisas");
  CHECK(in.description() == "Dentro da caçamba");  // not what is outside
  in.next(1);
  in.next(1);
  in.update(10, {kSign, kChain}, {}, 160, 200);
  CHECK(in.arrival() == "Beco. 2 coisas");
  CHECK(in.next(1).starts_with("Placa"));
}

TEST_CASE_FIXTURE(Safe, "a close-up may have a description of its own") {
  ModText rooms = words("cab", "28.name = Pátio\n28.text = Carros.\n28.close = Cabine\n28.close.text = Alavancas.\n");
  Explorer in{Names{game, mine, own}, own, rooms};
  in.update(28, all(1, 2), {}, 160, 200);
  CHECK(in.arrival() == "Cabine. 3 coisas");
  CHECK(in.description() == "Cabine. Alavancas.");
}

TEST_CASE_FIXTURE(Room, "a thing that is there to be used is used with Enter alone") {
  Thing ramp = kSign;
  ramp.hands_first = true;
  now({ramp});
  e.next(1);
  CHECK(e.act().order == Order{Action::Hands, ramp.id});
  CHECK(e.next_action(1).text == "Olhar");
}

TEST_CASE_FIXTURE(Room, "the place is described, or the player hears that it is not") {
  now({kSign});
  CHECK(e.description() == "Portão do ferro-velho. Um portão alto.");
  now({kSign}, {}, 20);
  CHECK(e.description() == "Este lugar ainda não tem descrição");
}

TEST_CASE_FIXTURE(Room, "a letter that does not apply says so, and what Enter does") {
  now({kExit});
  e.next(1);
  CHECK(e.act(Action::Kick).text == "Chutar: aqui não. Enter: Andar.");
  CHECK_FALSE(e.act(Action::Kick).order);
}

TEST_CASE_FIXTURE(Room, "closing the list goes back to what was chosen in the room") {
  now({kSign, kChain}, {153});
  e.next(1), e.next(1), e.next_action(1);
  const auto before = e.act().order;
  e.open_or_close();
  CHECK(e.open_or_close() == "Lista fechada. Corrente, à direita, mais ao fundo");
  CHECK(e.act().order == before);
  e.open_or_close(), now({kSign}, {153});
  e.cancel();
  CHECK(e.next(1) == "Placa, à esquerda, mais ao fundo");
}
