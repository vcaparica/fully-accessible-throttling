#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "core/choice_speech.h"
#include "core/menu_speech.h"
#include "core/text_clean.h"
#include "game/game_state.h"

// The item highlighted in a menu; nothing if the menu is closed, still opening, or not a menu any more.
std::optional<MenuItem> read_menu(const Memory& memory, uint32_t menu, Letters letters = Letters::Western);

// The same for the menu in front. opened: the menus, in the order in which they opened.
std::optional<MenuItem> read_front_menu(const Memory& memory, std::span<const uint32_t> opened, Letters letters = Letters::Western);

// The main menu, the pause menu, Help and Options and Bonus are spoken and walked as one list, whatever their picture looks like.
// The buttons of such a menu that are shown, in the list's order; none for another menu, or one that takes no keys.
std::vector<uint32_t> menu_buttons(const Memory& memory, uint32_t menu);

// The same for the menu in front: the one opened last that takes keys. None while another kind of menu or a question is in front.
std::vector<uint32_t> front_menu_buttons(const Memory& memory, std::span<const uint32_t> opened);

// What Ben can say, read from the panel that shows it.
std::optional<Choices> read_choices(const Memory& memory, uint32_t panel, Letters letters = Letters::Western);
