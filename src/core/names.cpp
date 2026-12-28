#include "core/names.h"

std::optional<std::string> Names::of(int id, const std::string& english) const {
  if (auto mine = names_.get(std::to_string(id)); !mine.empty()) return mine;
  // Internal names, never meant for the player, look like "porch-thingy".
  const bool internal = english.empty() || (english[0] >= 'a' && english[0] <= 'z' && english.find('-') != std::string::npos);
  return internal ? std::nullopt : std::optional(game_.find(english).value_or(english));
}

std::optional<std::string> Names::carried(int id) const {
  // The game gives some things another name once Ben has them: under the pillow lies a tool.
  if (auto mine = names_.get(std::to_string(id) + ".carried"); !mine.empty()) return mine;
  return of(id, "");
}

std::string Names::of(const Thing& thing, const std::string& leads_to) const {
  if (thing.click == Thing::Click::Line) {
    // Spaces and arrows place the words on the monitor.
    const std::string words = game_.find_printed(thing.english).value_or(thing.english);
    std::string tidy;
    for (unsigned char c : words)
      if (c > ' ' || (!tidy.empty() && tidy.back() != ' ')) tidy += static_cast<char>(c > ' ' ? c : ' ');
    if (tidy.ends_with(' ')) tidy.pop_back();
    return tidy;
  }
  if (thing.look)
    if (auto mine = names_.get(std::to_string(thing.id) + "." + std::to_string(*thing.look)); !mine.empty()) return mine;
  const auto name = of(thing.id, thing.english);
  if (!thing.is_exit) return name.value_or(own_.get("thing.unnamed"));
  std::string text;
  if (!name)
    text = own_.get(!thing.way                       ? "exit"
                    : *thing.way == ExitWay::Left    ? "exit.left"
                    : *thing.way == ExitWay::Right   ? "exit.right"
                    : *thing.way == ExitWay::Away    ? "exit.away"
                                                     : "exit.near");
  else  // our own names already sound like a way out
    text = names_.get(std::to_string(thing.id)).empty() ? own_.get("exit.named", {*name}) : *name;
  const bool told = text.find(leads_to) != std::string::npos || (name && leads_to.find(*name) != std::string::npos);
  return told ? text : text + ": " + leads_to;
}
