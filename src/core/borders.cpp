#include "core/borders.h"

#include <cstdlib>

namespace {
// Where the middle of a car can be.
constexpr int kLeft = 32, kRight = 928, kTop = 32, kBottom = 376;
constexpr int kMargin = 20, kSlack = 30;  // the second, so that trembling is not news

int third(int v, int low, int high) { return v < low + (high - low) / 3 ? 0 : v < low + (high - low) * 2 / 3 ? 1 : 2; }

// Which third, but staying in the one before until well inside another.
int third(int v, int low, int high, int before) {
  const int now = third(v, low, high);
  if (before < 0 || now == before) return now;
  const int back = third(v + (now > before ? -kSlack : kSlack), low, high);
  return back == before ? before : now;
}

bool near(int away, bool was) { return away <= kMargin + (was ? kSlack : 0); }

std::string words(const char* what, int row, int column) {
  constexpr const char *rows[] = {"top", "middle", "bottom"}, *columns[] = {"left", "center", "right"};
  return std::string(what) + "." + rows[row] + "." + columns[column];
}
}  // namespace

std::string Borders::update(int x, int y) {
  at_left_ = near(x - kLeft, at_left_), at_right_ = near(kRight - x, at_right_);
  at_top_ = near(y - kTop, at_top_), at_bottom_ = near(kBottom - y, at_bottom_);
  if (!at_left_ && !at_right_ && !at_top_ && !at_bottom_) {
    said_.clear(), row_ = column_ = -1;
    return {};
  }
  row_ = at_top_ ? 0 : at_bottom_ ? 2 : third(y, kTop, kBottom, row_);
  column_ = at_left_ ? 0 : at_right_ ? 2 : third(x, kLeft, kRight, column_);
  const bool corner = (at_left_ || at_right_) && (at_top_ || at_bottom_);
  const std::string now = words(corner ? "corner" : "border", row_, column_);
  if (now == said_) return {};
  if (!corner && said_ == words("corner", row_, column_)) {  // the player knows the area
    said_ = now;
    return {};
  }
  return said_ = now;
}

std::string Borders::area(int x, int y) { return words("area", third(y, kTop, kBottom), third(x, kLeft, kRight)); }
