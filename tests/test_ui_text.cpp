#include <cstring>
#include <iostream>
#include <vector>

#include "core/pak.h"
#include "core/ui_text.h"
#include "doctest.h"

namespace {
using Bytes = std::vector<uint8_t>;

// Like the game's files: a count, pairs of offsets that count from their own place, then the texts.
Bytes table(const std::vector<std::pair<std::string, std::string>>& entries) {
  Bytes file(4 + 8 * entries.size());
  auto put = [&](size_t at, uint32_t v) { std::memcpy(&file[at], &v, 4); };
  put(0, (uint32_t)entries.size());
  for (size_t i = 0; i < entries.size(); i++) {
    size_t at = 4 + 8 * i;
    for (const std::string& s : {entries[i].first, entries[i].second}) {
      put(at, uint32_t(file.size() - at));
      file.insert(file.end(), s.begin(), s.end());
      file.push_back(0);
      at += 4;
    }
  }
  return file;
}
}  // namespace

TEST_CASE("a menu word is found by its key, in UTF-8") {
  const auto t = UiText::parse(table({{"Door", "Porta"}, {"MENU_NO", "N\xe3o"}}));
  REQUIRE(t);
  CHECK(t->size() == 2);
  CHECK(t->find("Door") == "Porta");
  CHECK(t->find("MENU_NO") == "Não");
  CHECK_FALSE(t->find("Window"));
}

TEST_CASE("a damaged word table is refused") {
  const Bytes good = table({{"Door", "Porta"}});
  Bytes far_away = good, endless = good, too_many = good;
  far_away[4 + 4 + 1] = 0x40;
  endless.pop_back();
  too_many[3] = 0x7f;
  CHECK_FALSE(UiText::parse(far_away));
  CHECK_FALSE(UiText::parse(endless));
  CHECK_FALSE(UiText::parse(too_many));
  CHECK_FALSE(UiText::parse(Bytes{1, 0}));
}

TEST_CASE("the installed game's word table is read") {
  const std::filesystem::path pak = R"(C:\Program Files (x86)\Steam\steamapps\common\Full Throttle Remastered\full.data)";
  if (!std::filesystem::exists(pak)) {
    std::cout << "skipped: the game is not installed here\n";
    return;
  }
  const auto file = read_from_pak(pak, "localization/pt.uitext.info");
  REQUIRE(file);
  const auto t = UiText::parse(*file);
  REQUIRE(t);
  CHECK(t->size() == 1256);
  CHECK(t->find("MENU_RESUME") == "Retomar");
  CHECK(t->find("Bartender") == "Barman");
}

TEST_CASE("words printed on a monitor are found whatever their spaces, line breaks and capitals") {
  const auto t = UiText::parse(table({{"THAT SYSTEMHAS BEEN", "O SISTEMA\\nFOI"}, {"    in flight", " em voo"}, {"...", "x"}}));
  REQUIRE(t);
  CHECK(t->find_printed("THAT SYSTEM HAS BEEN") == "O SISTEMA FOI");
  CHECK(t->find_printed("IN  FLIGHT") == "em voo");
  CHECK_FALSE(t->find_printed("Hmmm..."));
  CHECK_FALSE(t->find_printed("... "));
}
