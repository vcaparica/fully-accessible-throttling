#include <cstring>
#include <filesystem>
#include <fstream>

#include "core/menu_speech.h"
#include "doctest.h"

namespace {
using enum Word::From;

UiText game_words() {
  const std::vector<std::pair<std::string, std::string>> entries = {
      {"MENU_RESUME", "Retomar"}, {"MENU_SETTINGS", "Configura\xe7\xf5""es"}, {"MENU_BACK", "Voltar"},
      {"MENU_HOW_TO_PLAY", "Como jogar"}, {"MENU_CONTROLS_WALK", "Andar"}, {"MENU_CONTROLS_CONFIRM", "Confirmar"}};
  std::vector<uint8_t> file(4 + 8 * entries.size());
  auto put = [&](size_t at, uint32_t v) { std::memcpy(&file[at], &v, 4); };
  put(0, (uint32_t)entries.size());
  for (size_t i = 0; i < entries.size(); i++)
    for (int part = 0; part < 2; part++) {
      const size_t at = 4 + 8 * i + 4 * part;
      const auto& s = part ? entries[i].second : entries[i].first;
      put(at, uint32_t(file.size() - at));
      file.insert(file.end(), s.begin(), s.end());
      file.push_back(0);
    }
  return *UiText::parse(file);
}

struct Listener {
  UiText game = game_words();
  ModText own = ModText::load(std::filesystem::path(FTA_ROOT) / "text", Lang::Pt);
  MenuSpeech speech;
  int64_t now = 10'000;
  // What is heard once the highlight has rested on the item.
  std::string hear(const std::optional<MenuItem>& item) {
    std::string all;
    for (int i = 0; i < 20; i++, now += 10)
      if (auto t = speech.update(item, game, own, now)) all += (all.empty() ? "" : " | ") + *t;
    return all;
  }
};

MenuItem plain(MenuKind menu, int id, std::string label, std::string value = "") {
  MenuItem i{menu, id, {{Plain, std::move(label)}}, {}, {}, {}};
  if (!value.empty()) i.value = {{Plain, std::move(value)}};
  return i;
}
const MenuItem kResume{MenuKind::Pause, 0xc8, {{Game, "MENU_RESUME"}}, {}, {}, {}};
}  // namespace

TEST_CASE("a menu says its name once, then only the items") {
  Listener l;
  CHECK(l.hear(kResume) == "Menu de pausa. Retomar");
  CHECK(l.hear(kResume) == "");
  CHECK(l.hear(plain(MenuKind::Pause, 0xb4, "Sair")) == "Sair");
  CHECK(l.hear(plain(MenuKind::Settings, 1, "Volume")) == "Configurações. Volume");
  CHECK(l.hear(kResume) == "Menu de pausa. Retomar");
}

TEST_CASE("with an arrow key held, only the last item is said") {
  Listener l;
  l.hear(kResume);
  const auto a = plain(MenuKind::Pause, 1, "Um"), b = plain(MenuKind::Pause, 2, "Dois"), c = plain(MenuKind::Pause, 3, "Três");
  int64_t t = l.now;
  CHECK_FALSE(l.speech.update(a, l.game, l.own, t));
  CHECK_FALSE(l.speech.update(b, l.game, l.own, t += 40));
  CHECK_FALSE(l.speech.update(c, l.game, l.own, t += 40));
  CHECK_FALSE(l.speech.update(c, l.game, l.own, t + 79));
  CHECK(l.speech.update(c, l.game, l.own, t + 80) == "Três");
}

TEST_CASE("a question is read before its button, and the menu's item again after it") {
  Listener l;
  const auto exit = plain(MenuKind::Pause, 0xb4, "Sair");
  l.hear(exit);
  auto no = plain(MenuKind::Box, 2, "Não"), yes = plain(MenuKind::Box, 1, "Sim");
  no.body = yes.body = {{{{Plain, "Tem certeza de que gostaria de sair do jogo?"}}, {}}};
  CHECK(l.hear(no) == "Tem certeza de que gostaria de sair do jogo? Não");
  CHECK(l.hear(yes) == "Sim");
  CHECK(l.hear(exit) == "Sair");
  CHECK(l.hear(no) == "Tem certeza de que gostaria de sair do jogo? Não");
}

TEST_CASE("a second question right after the first is read too") {
  Listener l;
  auto first = plain(MenuKind::Box, 2, "Não"), second = first;
  first.body = {{{{Plain, "Novo jogo?"}}, {}}};
  second.body = {{{{Plain, "Ativar o comentário?"}}, {}}};
  l.hear(first);
  CHECK(l.hear(second) == "Ativar o comentário? Não");
}

TEST_CASE("a setting says name and value, and then only what changed") {
  Listener l;
  auto item = plain(MenuKind::Settings, 1, "Legendas", "Lig.");
  item.extra = {{Own, "menu.arrow_previous"}};
  CHECK(l.hear(item) == "Configurações. Legendas: Lig., seta anterior");
  item.value = {{Plain, "Desl."}};
  CHECK(l.hear(item) == "Desl.");
  item.id = 2;
  item.extra = {{Own, "menu.arrow_next"}};
  CHECK(l.hear(item) == "seta seguinte");
  CHECK(l.hear(plain(MenuKind::Settings, 3, "Idioma do texto", "Português")) == "Idioma do texto: Português");
}

TEST_CASE("a slot that has just been saved is read again") {
  Listener l;
  l.hear(plain(MenuKind::Save, 2, "VAZIO"));
  CHECK(l.hear(plain(MenuKind::Save, 2, "PORTÃO DO FERRO-VELHO")) == "PORTÃO DO FERRO-VELHO");
}

TEST_CASE("a page is read when it opens and when it is turned") {
  Listener l;
  MenuItem page{MenuKind::HowToPlay, 0xc4, {{Game, "MENU_BACK"}}, {}, {}, {{{{Plain, "Movimento"}}, {}}, {{{Plain, "Use o mouse."}}, {}}}};
  CHECK(l.hear(page) == "Como jogar. Movimento. Use o mouse. Voltar");
  page.body = {{{{Plain, "Ações"}}, {}}};
  CHECK(l.hear(page) == "Ações.");
  page.body = {{{{Plain, "Enter"}}, {{Game, "MENU_CONTROLS_WALK"}, {Game, "MENU_CONTROLS_CONFIRM"}}}};
  CHECK(l.hear(page) == "Enter: Andar, Confirmar.");
}

TEST_CASE("a menu opened again is announced again") {
  Listener l;
  l.hear(kResume);
  CHECK(l.hear(std::nullopt) == "");
  CHECK(l.hear(kResume) == "Retomar");  // it only blinked
  for (int i = 0; i < 10; i++) l.hear(std::nullopt);
  CHECK(l.hear(kResume) == "Menu de pausa. Retomar");
}

TEST_CASE("an item without any words says nothing") {
  Listener l;
  l.hear(kResume);
  CHECK(l.hear(MenuItem{MenuKind::Pause, 5, {{Game, "NO_SUCH_KEY"}}, {}, {}, {}}) == "");
  CHECK(l.hear(MenuItem{MenuKind::Pause, 6, {}, {}, {}, {}}) == "");
}

namespace {
MenuItem placed(MenuKind menu, int id, std::string label, int place, int of, std::string value = "") {
  MenuItem i = plain(menu, id, std::move(label), std::move(value));
  i.place = place;
  i.of = of;
  return i;
}
}  // namespace

TEST_CASE("a button is spoken with its place") {
  Listener l;
  CHECK(l.hear(placed(MenuKind::Main, 0xac, "Novo jogo", 1, 5)) == "Menu principal. Novo jogo, 1 de 5");
}

TEST_CASE("the value comes after the place, and alone when only it changes") {
  Listener l;
  l.hear(placed(MenuKind::Bonus, 0xc0, "Arte", 1, 4));
  CHECK(l.hear(placed(MenuKind::Bonus, 0xc4, "Comentário", 2, 4, "Ligado")) == "Comentário, 2 de 4: Ligado");
  CHECK(l.hear(placed(MenuKind::Bonus, 0xc4, "Comentário", 2, 4, "Desligado")) == "Desligado");
}

TEST_CASE("without a place there is no number") {
  Listener l;
  CHECK(l.hear(plain(MenuKind::Main, 0xac, "Novo jogo")) == "Menu principal. Novo jogo");
}

TEST_CASE("the same button at a new place is spoken again") {
  Listener l;
  l.hear(placed(MenuKind::Pause, 0xb4, "Sair", 5, 5));
  CHECK(l.hear(placed(MenuKind::Pause, 0xb4, "Sair", 7, 7)) == "Sair, 7 de 7");
}

TEST_CASE("a button is said again on demand, without the menu's name") {
  Listener l;
  const auto exit = placed(MenuKind::Main, 0xb4, "Sair", 5, 5);
  CHECK(l.hear(exit) == "Menu principal. Sair, 5 de 5");
  CHECK(l.hear(exit) == "");
  l.speech.again();
  CHECK(l.hear(exit) == "Sair, 5 de 5");
  CHECK(l.hear(exit) == "");
}
