#pragma once
#include <optional>
#include <string>
#include <utility>

enum class ExitWay { Left, Right, Away, Near };

// Something in the room that the game lets the player touch, in units of a 320 by 200 screen.
struct Thing {
  int id;
  int x, y, width, height;
  std::string english;          // the game's name, may be empty or internal
  bool is_exit = false;
  std::optional<ExitWay> way{};  // of an exit

  // In a close-up, such as the lock of a safe, things are only clicked.
  enum class Click { No, Place, Line } click = Click::No;  // Line: words on a monitor
  std::optional<int> value{};                              // a number that can be turned up here
  std::pair<int, int> turn_down{};                         // and down there

  bool hands_first = false;  // there to be used: the first action offered is not looking

  bool step_on = false;  // part of the floor: there is nothing to do but walk onto it

  bool in_squares = false;  // told in squares of the minefield

  std::optional<int> look{};  // which of its pictures is shown; it may have a name of its own

  int middle() const { return x + width / 2; }
  bool operator==(const Thing&) const = default;
};
