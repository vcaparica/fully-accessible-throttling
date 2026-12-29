#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>

enum class Arrow { Up, Down, Left, Right };

// In a menu that is walked as one list of `count` buttons: the place that the key leads to, counted from 0.
// at: the highlighted button, if one of the list is. Nothing: the highlight stays where it is.
// At an end the answer is the end itself, so that the button there is said again.
inline std::optional<size_t> menu_step(size_t count, std::optional<size_t> at, Arrow key) {
  if (count == 0 || (key != Arrow::Up && key != Arrow::Down)) return std::nullopt;
  const bool down = key == Arrow::Down;
  if (!at || *at >= count) return down ? 0 : count - 1;
  if (down) return *at + 1 < count ? *at + 1 : *at;
  return *at > 0 ? *at - 1 : 0;
}

// Never a menu that takes no keys: when the game has refused two moves running, the arrow keys of that menu are the game's again.
// A menu is told by any number that stays the same while it is in front.
class MenuTrust {
 public:
  bool ours(uint32_t menu) {
    look_at(menu);
    return refused_ < 2;
  }
  void moved(uint32_t menu, bool taken) {
    look_at(menu);
    refused_ = taken ? 0 : refused_ + 1;
  }

 private:
  void look_at(uint32_t menu) {
    if (menu != menu_) menu_ = menu, refused_ = 0;
  }
  uint32_t menu_ = 0;
  int refused_ = 0;
};
