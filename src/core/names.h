#pragma once
#include <optional>
#include <string>

#include "core/mod_text.h"
#include "core/things.h"
#include "core/ui_text.h"

// What the player is told a thing is called.
class Names {
 public:
  Names(const UiText& game, const ModText& own_names, const ModText& own) : game_(game), names_(own_names), own_(own) {}
  // Nothing if neither the game nor we have a name fit to be spoken.
  std::optional<std::string> of(int id, const std::string& english) const;
  std::optional<std::string> carried(int id) const;
  // Never empty. leads_to: a place the player has already been to by this exit.
  std::string of(const Thing& thing, const std::string& leads_to = "") const;

 private:
  const UiText& game_;
  const ModText& names_;
  const ModText& own_;
};
