#include "core/text_clean.h"

#include <windows.h>

#include <algorithm>

std::string utf8_from_game(std::string_view given, Letters letters) {
  std::string text(given);
  const bool russian = letters == Letters::Russian;
  if (russian)
    for (char& c : text)  // FF and FE begin orders in a spoken line, so the translators moved these two letters
      if (c == '\xBF') c = '\xFF';
      else if (c == '\xBE') c = '\xFE';
  const UINT page = russian ? 1251 : 1252;
  std::wstring wide(text.size(), L'\0');
  wide.resize(MultiByteToWideChar(page, 0, text.data(), (int)text.size(), wide.data(), (int)wide.size()));
  std::string out(wide.size() * 3, '\0');
  out.resize(WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), out.data(), (int)out.size(), nullptr, nullptr));
  return out;
}

RawLine parse_line(std::span<const uint8_t> s, Letters letters) {
  RawLine line;
  std::string text;
  uint32_t id = 0;
  int id_parts = 0;
  for (size_t i = 0; i < s.size() && s[i];) {
    if (s[i] != 0xFF && s[i] != 0xFE) {
      if (s[i] == '^') text += "...";
      else if (s[i] >= 0x20) text += static_cast<char>(s[i]);
      i++;
      continue;
    }
    const uint8_t code = i + 1 < s.size() ? s[i + 1] : 0;
    if (code == 1 || code == 2 || code == 3 || code == 8) {
      text += ' ';
      i += 2;
      continue;
    }
    if (i + 4 > s.size()) break;
    if (code == 0x0A && id_parts < 2) id |= uint32_t(s[i + 2] | s[i + 3] << 8) << (16 * id_parts++);
    i += 4;
  }
  if (id_parts == 2) line.voice_id = id;
  std::string tidy;
  for (char c : text)
    if (c != ' ' || (!tidy.empty() && tidy.back() != ' ')) tidy += c;
  if (tidy.ends_with(' ')) tidy.pop_back();
  line.text = utf8_from_game(tidy, letters);
  return line;
}

size_t letters_in(std::string_view text) {
  return std::ranges::count_if(text, [](char c) { return (c & 0xC0) != 0x80; });
}

bool is_russian(std::span<const uint8_t> file) {
  int words = 0, run = 0;
  int64_t all = 0, common = 0, yery = 0;
  for (const uint8_t c : file) {
    run = c >= 0xC0 && c < 0xFE ? run + 1 : 0;
    words += run == 4;
    if (!run) continue;
    all++;
    common += c == 0xE0 || c == 0xE5 || c == 0xE8 || c == 0xEE;  // the letters used most
    yery += c == 0xFB;                                           // one that Ukrainian does not have
  }
  return words >= 100 && common * 5 >= all && yery * 200 >= all;
}
