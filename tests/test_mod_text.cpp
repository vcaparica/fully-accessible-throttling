#include <process.h>

#include "core/mod_text.h"

#include <fstream>
#include <regex>
#include <set>

#include "doctest.h"

static const std::filesystem::path kText = std::filesystem::path(FTA_ROOT) / "text";

TEST_CASE("every language of the game has its own words") {
  CHECK(ModText::load(kText, Lang::Pt).get("rider.torque") == "Padre Torque.");
  CHECK(ModText::load(kText, Lang::En).get("rider.torque") == "Father Torque.");
  CHECK(ModText::load(kText, Lang::De).get("menu.main") == "Hauptmenü");
  CHECK(ModText::load(kText, Lang::Ru).get("menu.main") == "Главное меню");
  std::set<std::string> loaded;
  for (Lang lang : kTextLanguages) loaded.insert(ModText::load(kText, lang).get("mod.loaded"));
  CHECK(loaded.size() == std::size(kTextLanguages));
}

TEST_CASE("a language without a file gets English") {
  auto dir = std::filesystem::temp_directory_path() / ("fta_no_file" + std::to_string(_getpid()));
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "x.en.txt", std::ios::binary) << "hello = Hello.\n";
  CHECK(ModText::load(dir, Lang::It, "x.").get("hello") == "Hello.");
}

TEST_CASE("all languages have the same keys and the same places to fill") {
  auto places = [](const std::string& s) {
    std::regex r("\\{\\d\\}");
    std::set<std::string> found;
    for (std::sregex_iterator i(s.begin(), s.end(), r), e; i != e; ++i) found.insert(i->str());
    return found;
  };
  for (const char* kind : {"", "names.", "rooms.", "scenes."}) {
    const auto en = ModText::load(kText, Lang::En, kind).all();
    CHECK_FALSE(en.empty());
    for (Lang lang : kTextLanguages) {
      const std::string file = std::string(kind) + language_code(lang) + ".txt";
      CAPTURE(file);
      REQUIRE(std::filesystem::exists(kText / file));
      auto own = ModText::load(kText, lang, kind).all();
      CHECK(en.size() == own.size());
      for (auto& [k, v] : en) {
        CAPTURE(k);
        CHECK_FALSE(own[k].empty());
        CHECK(places(v) == places(own[k]));
      }
    }
  }
}

TEST_CASE("no text covers another of the same name") {
  for (const auto& file : std::filesystem::directory_iterator(kText)) {
    std::set<std::string> seen;
    std::ifstream in(file.path());
    for (std::string line; std::getline(in, line);) {
      const auto end = line.find(" = ");
      if (line.starts_with('#') || end == std::string::npos) continue;
      CAPTURE(file.path().filename().string());
      CAPTURE(line);
      CHECK(seen.insert(line.substr(0, end)).second);
    }
  }
}

TEST_CASE("arguments are filled in and a missing key says nothing") {
  auto dir = std::filesystem::temp_directory_path() / ("fta_text_test" + std::to_string(_getpid()));
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "en.txt", std::ios::binary) << "\xEF\xBB\xBF# note\r\nhit = {1} hits {0}.\r\n\r\nbad line\r\n";
  auto t = ModText::load(dir, Lang::En);
  CHECK(t.get("hit", {"Ben", "Torque"}) == "Torque hits Ben.");
  CHECK(t.get("nothing").empty());
  CHECK(t.all().size() == 1);
}
