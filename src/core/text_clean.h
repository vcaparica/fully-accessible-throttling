#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>

// A line as the script engine hands it over, cleaned for speech.
struct RawLine {
  std::optional<uint32_t> voice_id;  // the key to the game's translation tables
  std::string text;                  // UTF-8
};

// How the game's bytes stand for letters: as in its own six languages, or as in the Russian translation by fans.
enum class Letters { Western, Russian };

RawLine parse_line(std::span<const uint8_t> bytes, Letters letters = Letters::Western);
std::string utf8_from_game(std::string_view text, Letters letters);
size_t letters_in(std::string_view utf8);  // a Russian letter is two bytes long, and is spoken as fast as any other

// Whether a language file of the game holds Russian: whole words of bytes that are only accents in the six languages, with the letters Russian uses most.
bool is_russian(std::span<const uint8_t> file);
