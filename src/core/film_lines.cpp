#include "core/film_lines.h"

bool FilmLines::is_new(int number, const std::string& text, uint64_t now_ms) {
  constexpr uint64_t kGoneMs = 1000;  // not asked for so long: it has left the screen
  if (text.empty() || text.starts_with("^f")) return false;  // ^f: the credits and road signs have a lettering of their own
  std::erase_if(shown_, [&](const auto& s) { return now_ms - s.second > kGoneMs; });
  return shown_.insert_or_assign({number, text}, now_ms).second;
}
