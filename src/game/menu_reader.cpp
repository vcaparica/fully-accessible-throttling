#include "game/menu_reader.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/text_clean.h"
#include "game/addresses.h"

namespace {
using enum Word::From;

Word game(const char* key) { return {Game, key}; }
Word own(const char* key) { return {Own, key}; }
Word plain(std::string text) { return {Plain, std::move(text)}; }

// The buttons that are pictures, by the place where the menu keeps them.
struct Picture {
  uint32_t menu, field;
  Word name;
};
const Picture kPictures[] = {
    {addr::kMainMenu, 0xac, game("MENU_PLAY_NEW_GAME")},
    {addr::kMainMenu, 0xb4, game("MENU_EXIT")},
    {addr::kMainMenu, 0xb8, game("MENU_LOAD_GAME")},
    {addr::kMainMenu, 0xc0, game("MENU_SAVE_GAME")},
    {addr::kMainMenu, 0xc8, game("MENU_RESUME")},
    {addr::kMainMenu, 0xcc, game("MENU_BONUS_TITLE")},
    {addr::kMainMenu, 0xd0, game("MENU_HELP_AND_OPTIONS")},
    {addr::kOptionsMenu, 0xb0, game("MENU_HOW_TO_PLAY")},
    {addr::kOptionsMenu, 0xb4, game("MENU_CONTROLS")},
    {addr::kOptionsMenu, 0xb8, game("MENU_SETTINGS")},
    {addr::kOptionsMenu, 0xbc, game("MENU_CREDITS")},
    {addr::kOptionsMenu, 0xc0, game("MENU_BACK")},
    {addr::kControlsMenu, 0xb8, game("MENU_BACK")},
    {addr::kControlsMenu, 0xbc, own("menu.page_previous")},
    {addr::kControlsMenu, 0xc0, own("menu.page_next")},
    {addr::kHowToMenu, 0xc4, game("MENU_BACK")},
    {addr::kBonusMenu, 0xc0, game("MENU_GALLERY_TITLE")},
    {addr::kBonusMenu, 0xc4, game("MENU_COMMENTARY_TITLE")},
    {addr::kBonusMenu, 0xd8, game("MENU_JUKE_BOX")},
    {addr::kBonusMenu, 0xdc, game("MENU_BACK")},
    {addr::kConceptArtMenu, 0xb4, game("MENU_BACK")},
    {addr::kJukeboxMenu, 0xbc, game("MENU_BACK")},
    {addr::kJukeboxMenu, 0xc0, own("menu.page_previous")},
    {addr::kJukeboxMenu, 0xc4, own("menu.page_next")},
    {addr::kJukeboxMenu, 0xd8, own("menu.songs")},
    {addr::kJukeboxMenu, 0xdc, game("MENU_JUKE_BOX_COMMENTARY")},
    {addr::kJukeboxMenu, 0xf0, own("menu.sound")},
    {addr::kSaveLoadMenu, 0xbc, game("MENU_BACK")},
    {addr::kSaveLoadMenu, 0xc0, own("menu.scroll_up")},
    {addr::kSaveLoadMenu, 0xc4, own("menu.scroll_down")},
};

// The menus that are spoken and walked as one list, with their buttons from first to last.
struct Order {
  uint32_t menu;
  std::vector<uint32_t> fields;
};
const Order kOrders[] = {
    {addr::kMainMenu, {0xc8, 0xac, 0xc0, 0xb8, 0xcc, 0xd0, 0xb4}},  // resume, new game, save, load, bonus, help and options, exit
    {addr::kOptionsMenu, {0xb0, 0xb4, 0xb8, 0xbc, 0xc0}},          // how to play, controls, settings, credits, back
    {addr::kBonusMenu, {0xc0, 0xc4, 0xd8, 0xdc}},                  // concept art, audio commentary, juke box, back
};

constexpr uint32_t kTabs[] = {0xcc, 0x120, 0x174};  // of the settings

// The controls page is a picture; these are its words.
std::vector<MenuLine> keyboard() {
  return {{{own("key.escape")}, {game("MENU_CONTROLS_MENU")}},
          {{own("key.period")}, {game("MENU_CONTROLS_SKIP_DIALOGUE")}},
          {{plain("A")}, {game("MENU_CONTROLS_COMMENTARY")}},
          {{plain("F1")}, {game("MENU_CONTROLS_SWITCH_MODE")}},
          {{own("key.shift")}, {game("MENU_CONTROLS_OBJECT_HIGHLIGHT")}},
          {{own("key.backspace")}, {game("MENU_CONTROLS_SKIP_CUTSCENE"), game("MENU_CONTROLS_SKIP_BIKE_FIGHT")}},
          {{own("key.arrows")}, {game("MENU_CONTROLS_STEER_BIKE"), game("MENU_CONTROLS_STEER_CAR")}},
          {{own("key.enter")},
           {game("MENU_CONTROLS_WALK"), game("MENU_CONTROLS_OPEN_VERBS"), game("MENU_CONTROLS_CONFIRM"), game("MENU_CONTROLS_ATTACK_BIKE")}},
          {{own("key.tab")},
           {game("MENU_CONTROLS_GP_INVENTORY"), game("MENU_CONTROLS_EXAMINE_INVENTORY"), game("MENU_CONTROLS_CHANGE_EQUIPMENT_BIKE"), own("controls.goggles")}},
          {{own("key.things")}, {own("controls.things")}},
          {{own("key.actions")}, {own("controls.actions")}},
          {{own("key.enter_alone")}, {own("controls.do")}},
          {{own("key.letters")}, {own("controls.letters")}},
          {{plain("I")}, {own("controls.carried")}},
          {{plain("D")}, {own("controls.describe"), own("controls.ride"), own("controls.crane"), own("controls.arena")}},
          {{own("key.derby")}, {own("controls.derby")}},
          {{plain("F2")}, {own("controls.reading")}},
          {{plain("F3")}, {own("controls.loudness")}},
          {{plain("F4")}, {own("controls.scene")}}};
}
std::vector<MenuLine> gamepad() {
  return {{{own("pad.cross")},
           {game("MENU_CONTROLS_WALK"), game("MENU_CONTROLS_OPEN_VERBS"), game("MENU_CONTROLS_CONFIRM"), game("MENU_CONTROLS_SKIP_DIALOGUE"),
            game("MENU_CONTROLS_ATTACK_BIKE"), game("MENU_CONTROLS_ACCELERATE")}},
          {{own("pad.circle")}, {game("MENU_CONTROLS_GP_CANCEL")}},
          {{own("pad.square")},
           {game("MENU_CONTROLS_EXAMINE_INVENTORY"), game("MENU_CONTROLS_CHANGE_EQUIPMENT_BIKE"), game("MENU_CONTROLS_REVERSE")}},
          {{own("pad.triangle")}, {game("MENU_CONTROLS_GP_INVENTORY")}},
          {{plain("L1, R1")}, {game("MENU_CONTROLS_GP_CYCLE_INVENTORY")}},
          {{own("pad.left_stick")}, {game("MENU_CONTROLS_MOVE_CURSOR"), game("MENU_CONTROLS_STEER_BIKE"), game("MENU_CONTROLS_STEER_CAR")}},
          {{own("pad.right_stick")}, {game("MENU_CONTROLS_GP_RSTICK")}},
          {{own("pad.up")}, {game("MENU_CONTROLS_OBJECT_HIGHLIGHT")}},
          {{own("pad.down")}, {game("MENU_CONTROLS_COMMENTARY")}},
          {{own("pad.touchpad")}, {game("MENU_CONTROLS_SWITCH_MODE")}},
          {{own("pad.options")}, {game("MENU_CONTROLS_MENU")}}};
}

class Reader {
 public:
  Reader(const Memory& memory, uint32_t menu, Letters letters) : mem_(memory), menu_(menu), letters_(letters) {}

  std::optional<MenuItem> read() const {
    const auto kind = kind_of(menu_);
    const uint32_t hot = pointer(menu_ + addr::kMenuHighlighted);
    if (!kind || byte(menu_ + addr::kMenuInUse) != 1) return std::nullopt;
    if (*kind == addr::kCreditsMenu) {  // nothing in it can be chosen
      if (pointer(menu_ + addr::kCreditsFinished)) return std::nullopt;
      MenuItem names{};
      names.menu = MenuKind::Credits;
      return names;
    }
    if (!hot || byte(hot + addr::kControlHighlighted) != 1) return std::nullopt;
    MenuItem item{};
    switch (*kind) {
      case addr::kMainMenu: {
        const bool pause = pointer(menu_ + addr::kMainIsPause) == 1;
        item.menu = pause ? MenuKind::Pause : MenuKind::Main;
        if (pause && field_shown(addr::kMainNoSavingSign)) item.body = {{{own("menu.no_saving")}, {}}};
        break;
      }
      case addr::kOptionsMenu: item.menu = MenuKind::Options; break;
      case addr::kControlsMenu:
        item.menu = MenuKind::Controls;
        item.body = field_shown(0xac) ? gamepad() : keyboard();
        break;
      case addr::kHowToMenu: {
        item.menu = MenuKind::HowToPlay;
        const std::string page = "MENU_HOW_TO_PLAY_PAGE_" + std::to_string(pointer(menu_ + addr::kHowToPage) + 1);
        item.body = {{{{Game, page + "_TITLE"}}, {}}, {{{Game, page + "_BODY_PC"}}, {}}};
        break;
      }
      case addr::kSettingsMenu: item.menu = MenuKind::Settings; break;
      case addr::kSaveLoadMenu: item.menu = pointer(menu_ + addr::kSaveLoadMode) == 1 ? MenuKind::Load : MenuKind::Save; break;
      case addr::kBonusMenu: item.menu = MenuKind::Bonus; break;
      case addr::kConceptArtMenu: item.menu = MenuKind::ConceptArt; item.body = {picture_number()}; break;
      case addr::kJukeboxMenu: item.menu = MenuKind::Jukebox; break;
      case addr::kMessageBox:
        item.menu = MenuKind::Box;
        for (auto& t : texts_under(pointer(menu_ + addr::kMenuRoot), addr::kBoxButton)) item.body.push_back({{plain(t)}, {}});
        break;
      default: return std::nullopt;
    }
    for (const Picture& p : kPictures)
      if (p.menu == *kind && pointer(menu_ + p.field) == hot) {
        item.id = (int)p.field;
        item.label = {p.name};
        const auto list = buttons();
        if (const auto at = std::ranges::find(list, hot); at != list.end()) {
          item.place = int(at - list.begin()) + 1;
          item.of = (int)list.size();
        }
        if (*kind == addr::kBonusMenu && p.field == 0xc4) item.value = {commentary()};
        if (*kind == addr::kJukeboxMenu) item.value = jukebox_switch(p.field);
        return item;
      }
    item.id = (int)hot;
    if (*kind == addr::kSettingsMenu && setting(hot, item)) return item;
    // The juke box shows nine places at a time, often all with the same word.
    for (uint32_t i = 0; *kind == addr::kJukeboxMenu && i < 9; i++)
      if (pointer(menu_ + 0xfc + 0x90 * i) == hot) item.label.push_back(plain(std::to_string(i + 1)));
    for (auto& t : texts_under(hot, 0)) item.label.push_back(plain(t));
    if (*kind == addr::kSettingsMenu && std::ranges::any_of(kTabs, [&](uint32_t t) { return pointer(menu_ + t) == hot; }))
      item.label.push_back(own("menu.tab"));
    if (item.label.empty()) item.label = {own("menu.unnamed")};
    return item;
  }

  // A menu that takes keys. What was a menu once may hold anything by now.
  bool in_use() const {
    static constexpr uint32_t kKnown[] = {addr::kMainMenu, addr::kOptionsMenu, addr::kControlsMenu, addr::kHowToMenu, addr::kSettingsMenu, addr::kSaveLoadMenu,
                                          addr::kBonusMenu, addr::kConceptArtMenu, addr::kJukeboxMenu, addr::kCreditsMenu, addr::kMessageBox};
    const auto kind = kind_of(menu_);
    return kind && std::ranges::find(kKnown, *kind) != std::end(kKnown) && byte(menu_ + addr::kMenuInUse) == 1;
  }

  std::vector<uint32_t> buttons() const {
    std::vector<uint32_t> all;
    const auto kind = kind_of(menu_);
    if (!in_use()) return all;
    for (const Order& order : kOrders)
      if (order.menu == *kind)
        for (uint32_t field : order.fields) {
          // Where the game does not let you save, its Save button is still shown, but takes no highlight.
          if (*kind == addr::kMainMenu && field == 0xc0 && field_shown(addr::kMainNoSavingSign)) continue;
          if (const uint32_t control = pointer(menu_ + field); control && shown(control)) all.push_back(control);
        }
    return all;
  }

  std::optional<Choices> choices() const {
    if (kind_of(menu_) != addr::kChoicePanel) return {};
    Choices all;
    const uint32_t list = pointer(menu_ + addr::kPanelLines), count = pointer(menu_ + addr::kPanelLineCount);
    for (uint32_t i = 0; i < count && i < 20; i++) {
      const uint32_t line = pointer(list + 4 * i);
      auto words = shown(line) ? text(line) : "";
      if (words.empty()) continue;
      if (byte(line + addr::kControlHighlighted) == 1) all.highlighted = all.lines.size();
      all.lines.push_back(std::move(words));
    }
    return all;
  }

 private:
  uint32_t pointer(uint32_t at) const {
    uint32_t v = 0;
    return mem_.read_pointer(at, &v, 4) ? v : 0;
  }
  uint8_t byte(uint32_t at) const {
    uint8_t v = 0;
    return mem_.read_pointer(at, &v, 1) ? v : 0;
  }
  float number(uint32_t at) const {
    float v = 0;
    return mem_.read_pointer(at, &v, 4) ? v : 0;
  }
  std::optional<uint32_t> kind_of(uint32_t object) const {
    uint32_t v = 0;
    return mem_.read_pointer(object, &v, 4) ? std::optional(v - mem_.moved_by()) : std::nullopt;
  }
  bool shown(uint32_t control) const { return byte(control + addr::kControlShown) == 1; }
  bool field_shown(uint32_t field) const {
    const uint32_t control = pointer(menu_ + field);
    return control && shown(control);
  }

  std::string text(uint32_t control) const {
    const uint32_t from = pointer(control + addr::kControlText);
    std::string raw;
    for (char c; from && raw.size() < 600 && mem_.read_pointer(from + (uint32_t)raw.size(), &c, 1) && c;) raw += (uint8_t)c < 32 ? ' ' : c;
    // Not every kind of control has words. One that has none keeps other things in this place, and the length does not fit.
    uint16_t length = 0;
    if (!mem_.read_pointer(control + addr::kControlTextLength, &length, 2) || length != raw.size()) return "";
    std::erase_if(raw, [](char c) { return c == '[' || c == ']'; });  // around the time in a save slot
    return utf8_from_game(raw, letters_);
  }

  std::vector<uint32_t> children(uint32_t control) const {
    std::vector<uint32_t> all;
    const uint32_t first = pointer(control + addr::kControlFirstChild);
    for (uint32_t c = first; c && all.size() < 200; c = pointer(c + addr::kControlNext)) {
      if (c == first && !all.empty()) break;
      all.push_back(c);
    }
    return all;
  }

  // The words of a control and of those inside it, as far as they are shown. skip: a kind to leave out.
  std::vector<std::string> texts_under(uint32_t control, uint32_t skip, int depth = 0) const {
    std::vector<std::string> all;
    const auto kind = kind_of(control);
    if (depth > 8 || !kind || !shown(control) || kind == skip) return all;
    if (auto t = text(control); !t.empty()) all.push_back(std::move(t));
    for (uint32_t c : children(control))
      for (auto& t : texts_under(c, skip, depth + 1)) all.push_back(std::move(t));
    return all;
  }

  // A row is: name, left arrow, right arrow, value. A volume is: name, bar, slider.
  bool setting(uint32_t hot, MenuItem& item) const {
    const auto row = children(pointer(menu_ + addr::kSettingsList));
    const auto at = std::ranges::find(row, hot) - row.begin();
    if (at == (ptrdiff_t)row.size() || !texts_under(hot, 0).empty()) return false;
    auto near_text = [&](ptrdiff_t step) {
      const ptrdiff_t i = at + step;
      return i < 0 || i >= (ptrdiff_t)row.size() ? std::string() : text(row[i]);
    };
    const bool slider = kind_of(hot) == addr::kSlider, left = !near_text(-1).empty();
    const std::string name = near_text(left && !slider ? -1 : -2);
    if (name.empty()) return false;
    item.label = {plain(name)};
    if (slider) {
      const float lowest = number(hot + addr::kSliderValue + 4), highest = number(hot + addr::kSliderValue + 8);
      if (highest > lowest)
        item.value = {plain(std::to_string(std::lround((number(hot + addr::kSliderValue) - lowest) / (highest - lowest) * 100)) + "%")};
      return true;
    }
    item.value = {plain(near_text(left ? 2 : 1))};
    item.extra = {own(left ? "menu.arrow_previous" : "menu.arrow_next")};
    return true;
  }

  Word commentary() const {
    uint32_t object = 0;
    mem_.read(addr::kGameObject, &object, 4);
    return game(object && byte(object + addr::kCommentaryOn) == 1 ? "MENU_ON" : "MENU_OFF");
  }

  Phrase jukebox_switch(uint32_t field) const {
    const uint32_t list = pointer(menu_ + addr::kJukeboxList);
    if (field == 0xf0) return {plain(pointer(menu_ + addr::kJukeboxHiFi) ? "Hi-Fi" : "Lo-Fi")};
    if ((field == 0xd8 && list == 0) || (field == 0xdc && list == 1)) return {own("menu.chosen")};
    return {};
  }

  MenuLine picture_number() const {
    auto n = [&](uint32_t field) { return std::to_string(std::atoi(text(pointer(menu_ + field)).c_str())); };
    MenuLine line{{own("menu.picture")}, {plain(n(0xc0) + " / " + n(0xc4))}};
    if (field_shown(0xcc)) line.tail.push_back(game("MENU_LOCKED"));
    return line;
  }

  const Memory& mem_;
  uint32_t menu_;
  Letters letters_;
};
}  // namespace

std::optional<MenuItem> read_menu(const Memory& memory, uint32_t menu, Letters letters) { return Reader(memory, menu, letters).read(); }

std::optional<MenuItem> read_front_menu(const Memory& memory, std::span<const uint32_t> opened, Letters letters) {
  for (size_t i = opened.size(); i-- > 0;)
    if (auto item = read_menu(memory, opened[i], letters)) return item;
  return std::nullopt;
}

std::vector<uint32_t> menu_buttons(const Memory& memory, uint32_t menu) { return Reader(memory, menu, Letters::Western).buttons(); }

std::vector<uint32_t> front_menu_buttons(const Memory& memory, std::span<const uint32_t> opened) {
  for (size_t i = opened.size(); i-- > 0;)
    if (const Reader menu(memory, opened[i], Letters::Western); menu.in_use()) return menu.buttons();
  return {};
}

std::optional<Choices> read_choices(const Memory& memory, uint32_t panel, Letters letters) { return Reader(memory, panel, letters).choices(); }
