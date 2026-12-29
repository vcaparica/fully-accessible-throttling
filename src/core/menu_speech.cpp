#include "core/menu_speech.h"

namespace {
constexpr int64_t kRestMs = 80, kForgetMs = 1500;

struct Words {
  const UiText& game;
  const ModText& own;

  std::string of(const Word& w) const {
    if (w.from == Word::From::Plain) return w.text;
    return w.from == Word::From::Own ? own.get(w.text) : game.find(w.text).value_or("");
  }
  std::string of(const Phrase& phrase) const {
    std::string all;
    for (const Word& w : phrase)
      if (const std::string t = of(w); !t.empty()) all += (all.empty() ? "" : ", ") + t;
    return all;
  }
  std::string of(const std::vector<MenuLine>& body) const {
    std::string all;
    for (const MenuLine& line : body) add(all, joined(of(line.head), ": ", of(line.tail)));
    return all;
  }
  std::string of(const MenuItem& i) const {
    const std::string place = i.place > 0 ? own.get("menu.place", {std::to_string(i.place), std::to_string(i.of)}) : "";
    return joined(joined(joined(of(i.label), ", ", place), ": ", of(i.value)), ", ", of(i.extra));
  }

  static std::string joined(const std::string& a, const char* between, const std::string& b) {
    return a.empty() || b.empty() ? a + b : a + between + b;
  }
  // As a sentence of its own, so that the screen reader pauses after it.
  static void add(std::string& all, std::string sentence) {
    if (sentence.empty()) return;
    if (std::string_view(".?!:").find(sentence.back()) == std::string_view::npos) sentence += '.';
    all += (all.empty() ? "" : " ") + sentence;
  }
};

Word title_of(MenuKind menu) {
  using enum Word::From;
  switch (menu) {
    case MenuKind::Main: return {Own, "menu.main"};
    case MenuKind::Pause: return {Own, "menu.pause"};
    case MenuKind::Options: return {Game, "MENU_HELP_AND_OPTIONS"};
    case MenuKind::Controls: return {Game, "MENU_CONTROLS"};
    case MenuKind::HowToPlay: return {Game, "MENU_HOW_TO_PLAY"};
    case MenuKind::Settings: return {Game, "MENU_SETTINGS"};
    case MenuKind::Save: return {Game, "MENU_SAVE_GAME"};
    case MenuKind::Load: return {Game, "MENU_LOAD_GAME"};
    case MenuKind::Bonus: return {Game, "MENU_BONUS_TITLE"};
    case MenuKind::ConceptArt: return {Game, "MENU_GALLERY_TITLE"};
    case MenuKind::Jukebox: return {Game, "MENU_JUKE_BOX"};
    case MenuKind::Credits: return {Game, "MENU_CREDITS"};
    case MenuKind::Box: break;
  }
  return {Plain, ""};
}
}  // namespace

std::optional<std::string> MenuSpeech::update(const std::optional<MenuItem>& item, const UiText& game, const ModText& own,
                                              int64_t now) {
  if (!item) {
    if (seen_ || said_) gone_at_ = now;
    seen_.reset();
    said_.reset();
    if (now - gone_at_ >= kForgetMs) title_.reset();
    return std::nullopt;
  }
  if (item != seen_) {
    seen_ = item;
    seen_at_ = now;
  }
  if (item == said_ || now - seen_at_ < kRestMs) return std::nullopt;

  const Words words{game, own};
  const bool box = item->menu == MenuKind::Box, new_menu = !box && title_ != item->menu;
  const bool same_menu = said_ && said_->menu == item->menu;
  const bool new_body = new_menu || (same_menu ? said_->body != item->body : box);
  const bool same_label = same_menu && !new_menu && said_->label == item->label && said_->place == item->place && said_->of == item->of;
  const bool same_value = said_ && said_->value == item->value;
  std::string text;
  if (new_menu) words.add(text, words.of(title_of(item->menu)));
  if (new_body) words.add(text, words.of(item->body));
  std::string rest;
  if (!same_label || (box && new_body))
    rest = words.of(*item);
  else if (!same_value)
    rest = words.of(item->value);
  else if (said_->extra != item->extra)
    rest = words.of(item->extra);
  else if (said_->id != item->id)
    rest = words.of(*item);
  if (!rest.empty()) text += (text.empty() ? "" : " ") + rest;

  if (new_menu) title_ = item->menu;
  said_ = item;
  if (text.empty()) return std::nullopt;
  return text;
}
