#include <process.h>

#include "core/loc_table.h"
#include "core/ui_text.h"

#include <cstring>
#include <fstream>
#include <iostream>

#include "core/pak.h"
#include "doctest.h"

namespace {
// Builds a table the way the game stores it.
std::vector<uint8_t> file_with(std::vector<std::pair<uint32_t, std::string>> lines) {
  std::vector<uint8_t> f(4 + 32 * lines.size());
  auto put = [&](size_t at, uint32_t v) { std::memcpy(&f[at], &v, 4); };
  put(0, (uint32_t)lines.size());
  for (size_t i = 0; i < lines.size(); i++) {
    const size_t r = 4 + 32 * i;
    put(r + 4, lines[i].first);
    put(r + 24, uint32_t(f.size() - (r + 24)));
    for (char c : std::string("name")) f.push_back(c);
    f.push_back(0);
    put(r + 28, uint32_t(f.size() - (r + 28)));
    for (char c : lines[i].second) f.push_back(c);
    f.push_back(0);
  }
  return f;
}
const std::filesystem::path kGame =
    L"C:/Program Files (x86)/Steam/steamapps/common/Full Throttle Remastered/full.data";
}  // namespace

TEST_CASE("a line is found by its voice id") {
  auto t = LocTable::parse(file_with({{5, "Um."}, {0x01013F06, "N\xE3o tenho nada."}}),
                           file_with({{5, "One."}, {0x01013F06, "I don't have anything."}}));
  REQUIRE(t);
  CHECK(t->find(0x01013F06) == "Não tenho nada.");
  CHECK_FALSE(t->find(6));
}

TEST_CASE("a recording with pauses has all its captions read in order") {
  auto t = LocTable::parse(file_with({{9, "Bonitinho."}, {4, "Um."}, {9, "Para um carro."}, {4, "Um!"}}),
                           file_with({{9, "Kinda cute."}, {4, "One."}, {9, "For a car."}, {4, "One."}}));
  REQUIRE(t);
  CHECK(t->find(9) == "Bonitinho. Para um carro.");
  CHECK(t->find(4) == "Um.");  // the same line listed twice is read once
}

TEST_CASE("tables that do not belong together are refused") {
  CHECK_FALSE(LocTable::parse(file_with({{5, "Um."}}), file_with({{5, "One."}, {6, "Two."}})));
  CHECK_FALSE(LocTable::parse(file_with({{5, "Um."}}), file_with({{6, "One."}})));
}

TEST_CASE("voice id 0 means no voice and finds nothing") {
  auto f = file_with({{0, "Tim: Aham."}});
  auto t = LocTable::parse(f, f);
  REQUIRE(t);
  CHECK_FALSE(t->find(0));
}

TEST_CASE("a damaged table is refused") {
  auto good = file_with({{5, "Um."}, {6, "Dois."}});
  CHECK_FALSE(LocTable::parse(std::span(good).first(40), good));
  CHECK_FALSE(LocTable::parse(std::span(good).first(2), good));
  CHECK_FALSE(LocTable::parse(std::span(good).first(good.size() - 1), good));  // last text has no end
  CHECK_FALSE(LocTable::parse(good, std::span(good).first(40)));
  auto far_away = good;
  uint32_t v = 0xFFFFFFF0;
  std::memcpy(&far_away[4 + 28], &v, 4);
  CHECK_FALSE(LocTable::parse(far_away, good));
  auto huge = good;
  v = 0x7FFFFFFF;
  std::memcpy(&huge[0], &v, 4);
  CHECK_FALSE(LocTable::parse(huge, good));
}

TEST_CASE("the player always gets a line") {
  auto t = LocTable::parse(file_with({{0x01013F06, "N\xE3o tenho nada."}, {7, ""}}),
                           file_with({{0x01013F06, "I don't have anything."}, {7, "Hey."}}));
  REQUIRE(t);
  CHECK(line_for_player({0x01013F06, "I don't have anything."}, &*t) == "Não tenho nada.");
  CHECK(line_for_player({0x99999999, "Nope."}, &*t) == "Nope.");
  CHECK(line_for_player({std::nullopt, "< Boos. >"}, &*t) == "Boos.");
  CHECK(line_for_player({7, "Hey."}, &*t) == "Hey.");
  CHECK(line_for_player({0x01013F06, "I don't have anything."}, nullptr) == "I don't have anything.");
}

TEST_CASE("the installed game's tables are read") {
  if (!std::filesystem::exists(kGame)) {
    std::cout << "skipped: the game is not installed here\n";
    return;
  }
  auto en = read_from_pak(kGame, "localization/en.speech.info");
  auto pt = read_from_pak(kGame, "localization/pt.speech.info");
  REQUIRE(en);
  REQUIRE(pt);
  auto t = LocTable::parse(*pt, *en);
  REQUIRE(t);
  CHECK(t->records() == 3550);
  CHECK(t->find(8) == "Vou esperar até que ela apague o incêndio.");
  CHECK(t->find(0x49cf391) == "Até que é bonitinho. Para um carro, quero dizer.");
}

TEST_CASE("the installed game has dialogue and menus in each of its languages") {
  if (!std::filesystem::exists(kGame)) {
    std::cout << "skipped: the game is not installed here\n";
    return;
  }
  const auto en = read_from_pak(kGame, "localization/en.speech.info");
  REQUIRE(en);
  for (Lang lang : kLanguages) {
    const std::string code = language_code(lang);
    CAPTURE(code);
    const auto lines = read_from_pak(kGame, "localization/" + code + ".speech.info");
    REQUIRE(lines);
    const auto table = LocTable::parse(*lines, *en);
    REQUIRE(table);
    CHECK(table->records() == 3550);
    CHECK(read_from_pak(kGame, "localization/" + code + ".uitext.info"));
  }
}

TEST_CASE("the language of Windows is taken when the game's is not known") {
  CHECK(language_of_windows(0x0407) == Lang::De);
  CHECK(language_of_windows(0x0C07) == Lang::De);  // Austria
  CHECK(language_of_windows(0x040C) == Lang::Fr);
  CHECK(language_of_windows(0x0410) == Lang::It);
  CHECK(language_of_windows(0x080A) == Lang::Es);  // Mexico
  CHECK(language_of_windows(0x0416) == Lang::Pt);
  CHECK(language_of_windows(0x0409) == Lang::En);
  CHECK(language_of_windows(0x0415) == Lang::En);  // Polish, which the game does not have
}

TEST_CASE("an archive that claims an impossible size gives nothing") {
  const auto path = std::filesystem::temp_directory_path() / ("fta_bad_size" + std::to_string(_getpid()) + ".data");
  std::vector<char> f(508686 + 100);
  std::memcpy(&f[0], "KAPL", 4);
  const uint32_t size = 0xFFFFFFF0;
  std::memcpy(&f[48 + 12], &size, 4);
  std::memcpy(&f[173872], "x", 2);
  std::ofstream(path, std::ios::binary).write(f.data(), f.size());
  std::optional<std::vector<uint8_t>> got;
  CHECK_NOTHROW(got = read_from_pak(path, "x"));
  CHECK_FALSE(got);
  std::filesystem::remove(path);
}

TEST_CASE("a missing archive or name gives nothing") {
  CHECK_FALSE(read_from_pak("no_such_file.data", "x"));
  if (std::filesystem::exists(kGame)) CHECK_FALSE(read_from_pak(kGame, "no/such/name"));
}

TEST_CASE("the signs around a sound someone makes are not spoken") {
  CHECK(line_for_player(RawLine{std::nullopt, "<ernt!>"}, nullptr) == "ernt!");
}

TEST_CASE("the quotes of the game's lettering are quotes") {
  CHECK(line_for_player(RawLine{std::nullopt, "This place is `Bikers Only.`"}, nullptr) == "This place is \"Bikers Only.\"");
}

TEST_CASE("a loose file beside the game is taken only when it is the Russian translation") {
  const auto game = std::filesystem::temp_directory_path() / ("fta_loose" + std::to_string(_getpid()));
  std::filesystem::create_directories(game / "localization");
  const auto put = [&](const std::string& text) { std::ofstream(game / "localization" / "de.speech.info", std::ios::binary) << text; };
  CHECK_FALSE(read_language_file(game, "localization/de.speech.info"));
  // Other translations, whose letters are not known: the game's own words are better than wrong letters.
  const auto often = [](const char* words) {
    std::string all;
    for (int i = 0; i < 300; i++) all += words;
    return all;
  };
  for (const char* other : {"abc ", "\xCA\xE1\xEB\xE7\xEC\xDD\xF1\xE1 \xF6\xDF\xEB\xE5 \xEC\xEF\xF5 ",                               // Greek
                            "\xD6\xD0\xCE\xC4\xB7\xAD\xD2\xEB\xCD\xEA\xB3\xC9 ",                                                  // Chinese
                            "\xCF\xF0\xE8\xE2\xB3\xF2 \xEC\xEE\xBF\xE9 \xE4\xEE\xF0\xEE\xE3\xE8\xE9 \xE4\xF0\xF3\xE6\xE5 "}) {  // Ukrainian
    put(often(other));
    CHECK_FALSE(read_language_file(game, "localization/de.speech.info"));
    CHECK(language_with(game, Lang::De, Lang::En) == Lang::De);
  }
  const std::string russian = often("\xCF\xF0\xE8\xE2\xE5\xF2, \xF1\xF2\xE0\xF0\xFB\xE9 \xE4\xEE\xF0\xEE\xE3\xEE\xE9 \xE4\xF0\xF3\xE3 ");  // Привет, старый дорогой друг
  put(russian);
  CHECK(language_with(game, Lang::De, Lang::En) == Lang::Ru);
  CHECK(language_with(game, Lang::Fr, Lang::En) == Lang::Fr);
  CHECK(language_with(game, std::nullopt, Lang::En) == Lang::Ru);  // the game's language is not known yet, but nobody installs it for nothing
  const auto file = read_language_file(game, "localization/de.speech.info");
  REQUIRE(file);
  CHECK(file->size() == russian.size());
  std::filesystem::remove_all(game);
}

TEST_CASE("the Russian translation is told from the game's own languages") {
  const auto russian = std::filesystem::path(FTA_ROOT "/extracted/russian/localization");
  if (std::filesystem::exists(kGame))
    for (Lang lang : kLanguages) {
      CAPTURE(language_code(lang));
      CHECK_FALSE(is_russian(*read_from_pak(kGame, std::string("localization/") + language_code(lang) + ".uitext.info")));
      CHECK_FALSE(is_russian(*read_from_pak(kGame, std::string("localization/") + language_code(lang) + ".speech.info")));
    }
  if (!std::filesystem::exists(russian) || !std::filesystem::exists(kGame)) {
    std::cout << "skipped: the Russian translation or the game is not here\n";
    return;
  }
  const auto read = [&](const char* name) {
    std::ifstream in(russian / name, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
  };
  const auto speech = read("de.speech.info"), menus = read("de.uitext.info");
  CHECK(is_russian(speech));
  CHECK(is_russian(menus));
  const auto table = LocTable::parse(speech, *read_from_pak(kGame, "localization/en.speech.info"), Letters::Russian);
  REQUIRE(table);
  CHECK(table->records() == 3550);
  const auto words = UiText::parse(menus, Letters::Russian);
  REQUIRE(words);
  CHECK(words->find("Mailbox") == "Почтовый ящик");
  CHECK(words->find("MENU_BACK") == "Назад");
}
