#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>

#include "core/text_clean.h"

// The game's own numbers for its text languages.
enum class Lang { En, Fr, It, De, Es, Pt, Ru };  // Russian is not the game's: a translation by fans, in the place of German
constexpr Lang kLanguages[] = {Lang::En, Lang::Fr, Lang::It, Lang::De, Lang::Es, Lang::Pt};
constexpr Lang kTextLanguages[] = {Lang::En, Lang::Fr, Lang::It, Lang::De, Lang::Es, Lang::Pt, Lang::Ru};  // those the mod speaks

// As in the names of the game's files, and of the mod's own texts. Spanish is "sp" there.
const char* language_code(Lang lang);
// From a Windows language number; English for one the game does not have.
Lang language_of_windows(uint16_t id);

// One of the game's localization\<language>.speech.info files.
class LocTable {
 public:
  // english is en.speech.info, whose records are in the same order in every language.
  static std::optional<LocTable> parse(std::span<const uint8_t> file, std::span<const uint8_t> english, Letters letters = Letters::Western);
  std::optional<std::string> find(uint32_t voice_id) const;
  size_t records() const { return records_; }

 private:
  size_t records_ = 0;
  std::unordered_map<uint32_t, std::string> lines_;
};

// The translated line if there is one, otherwise the original. Never nothing.
std::string line_for_player(const RawLine& line, const LocTable* table);
