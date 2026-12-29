#include "game/menu_walk.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <format>
#include <optional>
#include <vector>

#include "core/log.h"
#include "core/menu_walk.h"
#include "game/addresses.h"
#include "game/game_state.h"
#include "game/hooks.h"
#include "game/live_memory.h"
#include "game/menu_reader.h"

namespace {
std::atomic<bool> repeat = false;
// The rest belongs to the game's thread.
std::vector<int> held;  // kept while going down, so their going up is kept as well
MenuTrust trust;

std::optional<Arrow> arrow(int code) {
  switch (code) {
    case VK_UP: return Arrow::Up;
    case VK_DOWN: return Arrow::Down;
    case VK_LEFT: return Arrow::Left;
    case VK_RIGHT: return Arrow::Right;
  }
  return std::nullopt;
}

bool highlighted(uint32_t control) {
  uint8_t on = 0;
  return control && LiveMemory().read_pointer(control + addr::kControlHighlighted, &on, 1) && on == 1;
}

// False: the game did not take it.
bool highlight(uint32_t control, bool on) {
  using Routine = char(__fastcall*)(void* control, void* unused, int on);  // the game's own way: the object in ecx, the rest on the stack
  return reinterpret_cast<Routine>(LiveMemory::at(addr::kHighlightControl))(reinterpret_cast<void*>(static_cast<uintptr_t>(control)), nullptr, on) != 0;
}
}  // namespace

bool menu_arrow_down(int code, bool repeated) {
  const auto key = arrow(code);
  if (!key) return false;
  const auto buttons = can_highlight() ? front_menu_buttons(LiveMemory(), opened_menus()) : std::vector<uint32_t>();
  if (buttons.empty() || !trust.ours(buttons.front())) {
    if (!repeated) std::erase(held, code);  // the game sees it go down, so it must see it go up
    return false;
  }
  const auto lit = std::ranges::find_if(buttons, highlighted);
  const std::optional<size_t> at = lit == buttons.end() ? std::nullopt : std::optional<size_t>(lit - buttons.begin());
  if (const auto to = menu_step(buttons.size(), at, *key)) {
    if (at && *to == *at) {
      if (!repeated) repeat = true;  // a held key would say it over and over
    } else {
      // The game's routine answers at once whether the button took the highlight.
      if (at) highlight(buttons[*at], false);
      const bool taken = highlight(buttons[*to], true);
      trust.moved(buttons.front(), taken);
      if (!taken) {
        log_line(std::format("menu: button {} of {} took no highlight", *to + 1, buttons.size()));
        if (at) highlight(buttons[*at], true);  // back where it was
        if (!trust.ours(buttons.front())) log_line("menu: the arrow keys of this menu are the game's again");
      }
    }
  }
  if (std::ranges::find(held, code) == held.end()) held.push_back(code);
  return true;
}

bool menu_arrow_up(int code) { return std::erase(held, code) > 0; }

bool take_menu_repeat() { return repeat.exchange(false); }
