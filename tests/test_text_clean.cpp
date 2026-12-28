#include "core/text_clean.h"
#include "doctest.h"

template <size_t N>
static RawLine line(const char (&s)[N]) {
  return parse_line({reinterpret_cast<const uint8_t*>(s), N - 1});
}

TEST_CASE("the voice id is read and its codes are not spoken") {
  auto r = line("\xFF\x0A\x06\x3F\xFF\x0A\x01\x01\xFF\x0A\x0A\0\xFF\x0A\0\0I don't have anything.");
  CHECK(r.voice_id == 0x01013F06);
  CHECK(r.text == "I don't have anything.");
}

TEST_CASE("a line without a voice has no id") {
  auto r = line("< Boos. >");
  CHECK_FALSE(r.voice_id);
  CHECK(r.text == "< Boos. >");
}

TEST_CASE("line breaks become spaces and a caret becomes an ellipsis") {
  CHECK(line("one\xFF\x03two^").text == "one two...");
}

TEST_CASE("other codes take four bytes and are dropped") { CHECK(line("a\xFF\x0C\x41\x42" "b").text == "ab"); }

TEST_CASE("a code cut off at the end does not read past the line") {
  CHECK(line("cut\xFF").text == "cut");
  CHECK(line("cut\xFF\x0A\x01").text == "cut");
}

TEST_CASE("text stops at a zero byte") { CHECK(line("stop\0here").text == "stop"); }

TEST_CASE("accented letters come out as UTF-8") { CHECK(line("p\xE3o").text == "pão"); }

TEST_CASE("spaces are tidied") { CHECK(line(" one \xFF\x01 two ").text == "one two"); }

TEST_CASE("Russian letters, with the two that the speech file writes in another way") {
  CHECK(utf8_from_game("\xCF\xF0\xE8\xE2\xE5\xF2", Letters::Russian) == "Привет");
  CHECK(utf8_from_game("\xBF \xBE", Letters::Russian) == "я ю");
  CHECK(utf8_from_game("\xFF \xFE \xB8", Letters::Russian) == "я ю ё");
  CHECK(utf8_from_game("\xE9", Letters::Western) == "é");
  const uint8_t line[] = {0xCC, 0xEE, 0xBF};
  CHECK(parse_line(line, Letters::Russian).text == "Моя");
}

TEST_CASE("letters are counted, not bytes") {
  CHECK(letters_in("Моя цепь") == 8);
  CHECK(letters_in("Über") == 4);
  CHECK(letters_in("") == 0);
}
