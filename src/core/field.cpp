#include "core/field.h"

namespace {
constexpr int kLeft = 35, kTop = 95, kWide = 10, kDeep = 5;
int floor_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
}  // namespace

Square nearest_square(int x, int y) { return {floor_div(x - kLeft, kWide), floor_div(y - kTop, kDeep)}; }

std::optional<Square> square_at(int x, int y) {
  const Square s = nearest_square(x, y);
  return s.column < 0 || s.column >= kFieldColumns || s.row < 0 || s.row >= kFieldRows ? std::nullopt : std::optional(s);
}

std::pair<int, int> middle_of(Square s) { return {kLeft + s.column * kWide + kWide / 2, kTop + s.row * kDeep + kDeep / 2}; }

std::string squares_words(std::pair<int, int> from, std::pair<int, int> to, const ModText& words) {
  const Square a = nearest_square(from.first, from.second), b = nearest_square(to.first, to.second);
  const int ahead = a.row - b.row, right = b.column - a.column;
  std::string text;
  const auto add = [&](const char* key, int n) { text += (text.empty() ? "" : ", ") + words.get(key, {std::to_string(n)}); };
  if (ahead) add(ahead > 0 ? "squares.ahead" : "squares.behind", std::abs(ahead));
  if (right) add(right > 0 ? "squares.right" : "squares.left", std::abs(right));
  return text.empty() ? words.get("place.here") : text;
}
