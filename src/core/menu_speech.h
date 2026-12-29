#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/mod_text.h"
#include "core/ui_text.h"

enum class MenuKind { Main, Pause, Options, Controls, HowToPlay, Settings, Save, Load, Bonus, ConceptArt, Jukebox, Credits, Box };

struct Word {
  enum class From { Game, Own, Plain } from;  // a key of the game's table, a key of ours, or the text itself
  std::string text;
  bool operator==(const Word&) const = default;
};
using Phrase = std::vector<Word>;

struct MenuLine {
  Phrase head, tail;  // spoken as "head: tail"
  bool operator==(const MenuLine&) const = default;
};

// What is highlighted, and what the page itself says.
struct MenuItem {
  MenuKind menu;
  int id;
  Phrase label, value, extra;
  std::vector<MenuLine> body;
  int place = 0, of = 0;  // where it stands in a menu that is one list, counted from 1; 0 where the menu is none
  bool operator==(const MenuItem&) const = default;
};

// Decides what to say when the highlight moves, a value changes, or a menu or question appears.
class MenuSpeech {
 public:
  std::optional<std::string> update(const std::optional<MenuItem>& item, const UiText& game, const ModText& own, int64_t now_ms);
  void again() { said_.reset(); }  // the highlighted item is said once more, without the menu's name

 private:
  std::optional<MenuItem> seen_, said_;
  std::optional<MenuKind> title_;
  int64_t seen_at_ = 0, gone_at_ = 0;
};
