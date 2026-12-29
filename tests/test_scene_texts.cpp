#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "doctest.h"

namespace {
std::set<std::string> events(const char* file, bool with_time) {
  std::set<std::string> all;
  std::ifstream in(std::filesystem::path(FTA_ROOT) / "text" / file);
  for (std::string line; std::getline(in, line);)
    if (line[0] != '#')
      if (const auto end = line.find(" ="); end != std::string::npos) all.insert(line.substr(0, with_time ? end : line.rfind('.', end)));
  return all;
}
constexpr const char* kFiles[] = {"scenes.en.txt", "scenes.fr.txt", "scenes.it.txt", "scenes.de.txt", "scenes.sp.txt", "scenes.pt.txt", "scenes.ru.txt"};
}  // namespace

TEST_CASE("every film is described in every language") {
  // Without a text, because the lines tell it and the picture shows only who speaks: ks_iv, names_mo, accident,
  // seen_rip, wereinit, gotcha, ripbrow, tokcrgo. Never shown in a normal game: see docs/findings/2026-12-cutscenes.md.
  for (const char* file : kFiles) {
    const auto told = events(file, false);
    for (const char* film : {"snsetrde", "showup1", "tinytruk", "ripshift", "fi_14_15", "shefalls", "benhang", "tinyplne", "shortopn", "trkcrsh", "into_fan", "fanstop", "moreach",
                             "tc", "whip_pan", "fulplane", "scrapbot", "cabstrug", "burst", "killgull", "kr", "teetburn", "escpplne", "benburn", "benescpe",
                             "introd_8", "credits", "ks_x", "ks_1", "squint", "ks_11", "ks_111", "intro4", "ks_v", "realride", "dazed", "vision", "mwc", "boluskil", "ntreact", "barkdog", "burstdog", "showsmrk", "2009_10", "snapfoto", "rip_kill", "flinch", "ces_nite", "niteride", "om", "bc", "offgogg", "jg", "nitefade", "gr_win", "gr_los", "mo_fume"})
      CHECK_MESSAGE(told.contains(std::string("film.") + film), file, " ", film);
  }
}

TEST_CASE("all languages describe the same moments") {
  for (const char* file : kFiles) CHECK_MESSAGE(events(file, true) == events("scenes.en.txt", true), file);
}

TEST_CASE("the alarm at the gas tower, which is only a sound, is told in every language") {
  for (const char* file : kFiles) CHECK_MESSAGE(events(file, false).contains("flag.33"), file);
}
