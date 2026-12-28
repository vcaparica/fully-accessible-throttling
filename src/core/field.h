#pragma once
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/mod_text.h"

// What the ground of the minefield shows. Whether there is a mine is not among it, on purpose.
enum class Ground { Untouched, Tracks, Crater };

struct Square {
  int column = 0, row = 0;  // from the left, from the far side
  bool operator==(const Square&) const = default;
};
constexpr int kFieldColumns = 25, kFieldRows = 12;

Square nearest_square(int x, int y);                  // the grid goes on outside the field
std::optional<Square> square_at(int x, int y);        // nothing outside it
std::pair<int, int> middle_of(Square square);

struct Field {
  std::array<std::array<Ground, kFieldRows>, kFieldColumns> ground{};
  std::vector<std::pair<int, int>> bunnies;  // walking
  std::pair<int, int> ben{0, 0};
  int carried = 0;       // bunnies
  bool box_open = false, battery = false;    // on the ground
  bool operator==(const Field&) const = default;
};

// "3 à frente, 2 à esquerda", in squares, for somebody who looks towards the far side.
std::string squares_words(std::pair<int, int> from, std::pair<int, int> to, const ModText& words);
