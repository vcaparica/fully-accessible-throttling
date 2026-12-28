#include <process.h>

#include <filesystem>
#include <fstream>

#include "core/names.h"
#include "doctest.h"

namespace {
ModText words(const std::string& lines) {
  const auto folder = std::filesystem::temp_directory_path() / ("fta_names" + std::to_string(_getpid()));
  std::filesystem::create_directories(folder);
  std::ofstream(folder / "x.pt.txt", std::ios::binary) << lines;
  return ModText::load(folder, Lang::Pt, "x.");
}

// "Mailbox" to "Caixa de correio", "porch-thingy" to itself, as in the game's file.
UiText game_words() {
  const std::string texts[] = {"Mailbox", "Caixa de correio", "porch-thingy", "porch-thingy", "keys", "Chaves", "    take off", " em   decolagem", "warning-fuel leak", "vazamento"};
  std::vector<uint8_t> file(4 + 4 * std::size(texts));
  file[0] = uint8_t(std::size(texts) / 2);
  for (size_t i = 0; i < std::size(texts); i++) {
    const uint32_t offset = uint32_t(file.size() - (4 + 4 * i));
    std::memcpy(&file[4 + 4 * i], &offset, 4);
    file.insert(file.end(), texts[i].begin(), texts[i].end());
    file.push_back(0);
  }
  return *UiText::parse(file);
}

struct Fixture {
  UiText game = game_words();
  ModText mine = words("460 = Eletroímã\n61 = Porta do bar\n571.carried = Chave de rodas\n153 = Gazua\n364 = Alavanca\n364.0 = Alavanca, embaixo\n");
  ModText own = ModText::load(std::filesystem::path(FTA_ROOT) / "text", Lang::Pt);
  Names names{game, mine, own};
};
}  // namespace

TEST_CASE_FIXTURE(Fixture, "a thing is called what the game calls it, in the player's language") {
  CHECK(names.of(114, "Mailbox") == "Caixa de correio");
  CHECK(names.of(83, "keys") == "Chaves");
}

TEST_CASE_FIXTURE(Fixture, "our own name goes first") {
  CHECK(names.of(460, "") == "Eletroímã");
  CHECK(names.of(460, "Mailbox") == "Eletroímã");
}

TEST_CASE_FIXTURE(Fixture, "what turns out to be another thing when Ben takes it has its own name in his hands") {
  CHECK(names.carried(571) == "Chave de rodas");
  CHECK(names.of(571, "Mailbox") == "Caixa de correio");
  CHECK(names.carried(153) == "Gazua");
  CHECK_FALSE(names.carried(1));
}

TEST_CASE_FIXTURE(Fixture, "a thing that is seen in several positions is named after the one it is in") {
  Thing lever{364, 0, 0, 8, 8, "Lamp lever"};
  CHECK(names.of(lever) == "Alavanca");
  lever.look = 0;
  CHECK(names.of(lever) == "Alavanca, embaixo");
  lever.look = 1;
  CHECK(names.of(lever) == "Alavanca");
}

TEST_CASE_FIXTURE(Fixture, "an internal name is never spoken") {
  CHECK_FALSE(names.of(87, "porch-thingy"));
  CHECK_FALSE(names.of(1, ""));
  CHECK(names.of(Thing{87, 0, 0, 8, 8, "porch-thingy"}) == "Objeto sem nome");
}

TEST_CASE_FIXTURE(Fixture, "a name the game did not translate is spoken as it is") {
  CHECK(names.of(120, "Miranda") == "Miranda");
}

TEST_CASE_FIXTURE(Fixture, "an exit says which way it leads, and where to once that is known") {
  Thing exit{185, 296, 0, 24, 200, "", true, ExitWay::Right};
  CHECK(names.of(exit) == "Saída à direita");
  CHECK(names.of(exit, "Torre de gasolina") == "Saída à direita: Torre de gasolina");
  exit.way = ExitWay::Left;
  CHECK(names.of(exit) == "Saída à esquerda");
  exit.way = ExitWay::Away;
  CHECK(names.of(exit) == "Saída ao fundo");
  exit.way = ExitWay::Near;
  CHECK(names.of(exit) == "Saída para a frente");
  exit.way.reset();
  CHECK(names.of(exit) == "Saída");
}

TEST_CASE_FIXTURE(Fixture, "a door with a name keeps it") {
  CHECK(names.of(Thing{61, 0, 0, 8, 8, "", true, ExitWay::Away}, "Bar") == "Porta do bar: Bar");
  CHECK(names.of(Thing{114, 0, 0, 8, 8, "Mailbox", true, ExitWay::Away}) == "Caixa de correio, saída");
}

TEST_CASE_FIXTURE(Fixture, "a name that already says where an exit leads is not followed by it") {
  CHECK(names.of(Thing{61, 0, 0, 8, 8, "", true, ExitWay::Away}, "Porta do bar") == "Porta do bar");
  CHECK(names.of(Thing{61, 0, 0, 8, 8, "", true, ExitWay::Away}, "Frente da Porta do bar") == "Porta do bar");
}

TEST_CASE_FIXTURE(Fixture, "words on a monitor are looked up as they are and spoken without their spaces") {
  Thing line{169050, 0, 0, 0, 0, "    take off"};
  line.click = Thing::Click::Line;
  CHECK(names.of(line) == "em decolagem");
  line.english = "warning-fuel leak";
  CHECK(names.of(line) == "vazamento");
  line.english = "\x13  main menu";
  CHECK(names.of(line) == "main menu");
}
