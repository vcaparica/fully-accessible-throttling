#include <map>
#include <algorithm>

#include "doctest.h"
#include "fake_memory.h"
#include "game/addresses.h"
#include "game/menu_reader.h"

namespace {
using enum Word::From;

// Builds menus as the game keeps them.
struct FakeMenus : FakeMemory {
  uint32_t free = 0x10000;
  uint32_t block() {
    const uint32_t at = free;
    free += 0x1000;
    for (uint32_t i = 0; i < 0x800; i++) bytes[at + i] = 0;
    return at;
  }
  uint32_t control(uint32_t kind, const std::string& text = "", bool shown = true) {
    const uint32_t c = block(), chars = c + 0x800;
    put<uint32_t>(c, kind);
    put<uint8_t>(c + addr::kControlShown, shown);
    put<uint32_t>(c + addr::kControlText, chars);
    put<uint16_t>(c + addr::kControlTextLength, (uint16_t)text.size());
    for (size_t i = 0; i <= text.size(); i++) put<char>(chars + (uint32_t)i, text.c_str()[i]);
    return c;
  }
  void children(uint32_t parent, std::vector<uint32_t> list) {
    put(parent + addr::kControlFirstChild, list[0]);
    for (size_t i = 0; i < list.size(); i++) put(list[i] + addr::kControlNext, list[(i + 1) % list.size()]);
  }
  uint32_t menu(uint32_t kind, uint32_t root) {
    const uint32_t m = block();
    put(m, kind);
    put(m + addr::kMenuRoot, root);
    put<uint8_t>(m + addr::kMenuInUse, 1);
    return m;
  }
  void highlight(uint32_t m, uint32_t c) {
    put(m + addr::kMenuHighlighted, c);
    put<uint8_t>(c + addr::kControlHighlighted, 1);
  }
};
constexpr uint32_t kRoot = 0x9ae034, kText = 0x9ae084, kPicture = 0x91b0a4, kButton = 0x91af8c;

struct Main : FakeMenus {
  uint32_t root = control(kRoot), new_game = control(kPicture), resume = control(kPicture), no_saving = control(kPicture, "", false), m;
  Main() {
    children(root, {new_game, resume, no_saving});
    m = menu(addr::kMainMenu, root);
    put(m + 0xac, new_game);
    put(m + 0xc8, resume);
    put(m + 0xbc, no_saving);
  }
};
}  // namespace

TEST_CASE("the words of a control are read in the letters of the Russian translation") {
  FakeMenus f;
  const uint32_t save = f.control(kText, "\xCF\xF0\xE8\xE2\xE5\xF2"), root = f.control(kRoot);
  f.children(root, {save});
  const uint32_t m = f.menu(addr::kMainMenu, root);
  f.highlight(m, save);
  const auto item = read_menu(f, m, Letters::Russian);
  REQUIRE(item);
  CHECK(item->label == Phrase{{Plain, "Привет"}});
}

TEST_CASE("a button of the main menu is known by its place in the menu") {
  Main f;
  f.highlight(f.m, f.new_game);
  const auto item = read_menu(f, f.m);
  REQUIRE(item);
  CHECK(item->menu == MenuKind::Main);
  CHECK(item->id == 0xac);
  CHECK(item->label == Phrase{{Game, "MENU_PLAY_NEW_GAME"}});
  CHECK(item->body.empty());
}

TEST_CASE("the pause menu is told from the main menu, and says when saving is not possible") {
  Main f;
  f.highlight(f.m, f.resume);
  f.put<uint32_t>(f.m + addr::kMainIsPause, 1);
  auto item = read_menu(f, f.m);
  REQUIRE(item);
  CHECK(item->menu == MenuKind::Pause);
  CHECK(item->label == Phrase{{Game, "MENU_RESUME"}});
  CHECK(item->body.empty());
  f.put<uint8_t>(f.no_saving + addr::kControlShown, 1);
  item = read_menu(f, f.m);
  REQUIRE(item);
  CHECK(item->body == std::vector<MenuLine>{{{{Own, "menu.no_saving"}}, {}}});
}

TEST_CASE("nothing is read from a menu that is closed, opening, gone or damaged") {
  Main f;
  CHECK_FALSE(read_menu(f, f.m));  // nothing highlighted yet
  f.highlight(f.m, f.new_game);
  REQUIRE(read_menu(f, f.m));
  Main closed = f, reused = f, moved_on = f, broken = f;
  closed.put<uint8_t>(f.m + addr::kMenuInUse, 0);
  reused.put<uint32_t>(f.m, 0x12345678);
  moved_on.put<uint8_t>(f.new_game + addr::kControlHighlighted, 0);
  broken.put<uint32_t>(f.m + addr::kMenuHighlighted, 0xdead0000);
  CHECK_FALSE(read_menu(closed, f.m));
  CHECK_FALSE(read_menu(reused, f.m));
  CHECK_FALSE(read_menu(moved_on, f.m));
  CHECK_FALSE(read_menu(broken, f.m));
  CHECK_FALSE(read_menu(f, 0xdead0000));
}

TEST_CASE("a button nobody has named is not silent") {
  Main f;
  const auto strange = f.control(kPicture);
  f.children(f.root, {f.new_game, strange});
  f.highlight(f.m, strange);
  const auto item = read_menu(f, f.m);
  REQUIRE(item);
  CHECK(item->label == Phrase{{Own, "menu.unnamed"}});
}

TEST_CASE("the frame of a question has no words: what lies behind it in memory is not spoken") {
  FakeMenus f;
  const auto root = f.control(kRoot, "\xd0\xe0\xe9\x06 garbage"), words = f.control(kText, "Tem certeza?"), no = f.control(addr::kBoxButton);
  f.put<uint16_t>(root + addr::kControlTextLength, 0x234);
  const auto label = f.control(kText, "N\xe3o");
  f.children(root, {words, no});
  f.children(no, {label});
  const auto box = f.menu(addr::kMessageBox, root);
  f.highlight(box, no);
  const auto item = read_menu(f, box);
  REQUIRE(item);
  REQUIRE(item->body.size() == 1);
  CHECK(item->body[0] == MenuLine{{{Plain, "Tem certeza?"}}, {}});
}

TEST_CASE("a question is read with its button, and the menu under it when it is gone") {
  Main f;
  f.highlight(f.m, f.new_game);
  const auto root = f.control(kRoot), frame = f.control(kText), body = f.control(kText, "Sair do jogo?"), yes = f.control(kButton),
             no = f.control(kButton);
  f.children(root, {frame});
  f.children(frame, {body, yes, no});
  f.children(yes, {f.control(kText, "Sim")});
  f.children(no, {f.control(kText, "N\xe3o")});
  const auto box = f.menu(addr::kMessageBox, root);
  f.highlight(box, no);
  const uint32_t opened[] = {f.m, box};
  auto item = read_front_menu(f, opened);
  REQUIRE(item);
  CHECK(item->menu == MenuKind::Box);
  CHECK(item->label == Phrase{{Plain, "Não"}});
  CHECK(item->body == std::vector<MenuLine>{{{{Plain, "Sair do jogo?"}}, {}}});
  f.put<uint8_t>(box + addr::kMenuInUse, 0);
  item = read_front_menu(f, opened);
  REQUIRE(item);
  CHECK(item->menu == MenuKind::Main);
  CHECK_FALSE(read_front_menu(f, {}));
}

namespace {
struct Settings : FakeMenus {
  uint32_t root = control(kRoot), list = control(kText), version = control(kText, "Throttle-1.1"), back = control(kButton),
           back_text = control(kText, "Voltar"), tab = control(kButton), tab_text = control(kText, "Propriedades"),
           name = control(kText, "Legendas"), left = control(kButton), right = control(kButton), value = control(kText, "Desl."),
           volume = control(kText, "Volume da m\xfasica"), bar = control(kText),
           slider = control(addr::kSlider), m;
  Settings() {
    children(root, {list});
    children(list, {version, back, tab, name, left, right, value, volume, bar, slider});
    children(back, {back_text});
    children(tab, {tab_text});
    m = menu(addr::kSettingsMenu, root);
    put(m + addr::kSettingsList, list);
    put(m + 0xcc, tab);
    put(m + 0x24c, back);
    put<float>(slider + addr::kSliderValue, 95);
    put<float>(slider + addr::kSliderValue + 4, 0);
    put<float>(slider + addr::kSliderValue + 8, 100);
  }
  MenuItem at(uint32_t control) {
    FakeMenus f = *this;
    f.highlight(m, control);
    const auto item = read_menu(f, m);
    REQUIRE(item);
    return *item;
  }
};
}  // namespace

TEST_CASE("a setting has a name, a value and an arrow") {
  Settings s;
  const auto left = s.at(s.left), right = s.at(s.right);
  CHECK(left.menu == MenuKind::Settings);
  CHECK(left.label == Phrase{{Plain, "Legendas"}});
  CHECK(left.value == Phrase{{Plain, "Desl."}});
  CHECK(left.extra == Phrase{{Own, "menu.arrow_previous"}});
  CHECK(right.label == left.label);
  CHECK(right.value == left.value);
  CHECK(right.extra == Phrase{{Own, "menu.arrow_next"}});
  CHECK(left.id != right.id);
}

TEST_CASE("a volume is read in percent") {
  Settings s;
  const auto v = s.at(s.slider);
  CHECK(v.label == Phrase{{Plain, "Volume da música"}});
  CHECK(v.value == Phrase{{Plain, "95%"}});
  CHECK(v.extra.empty());
}

TEST_CASE("a settings tab says that it is one") {
  Settings s;
  CHECK(s.at(s.tab).label == Phrase{{Plain, "Propriedades"}, {Own, "menu.tab"}});
  CHECK(s.at(s.tab).value.empty());
  CHECK(s.at(s.back).label == Phrase{{Plain, "Voltar"}});
}

TEST_CASE("a save slot is read with all it shows") {
  FakeMenus f;
  const auto root = f.control(kRoot), row = f.control(kButton), up = f.control(kButton);
  f.children(root, {row, up});
  f.children(row, {f.control(kText), f.control(kText, "2"), f.control(kText, "PORT\xc3O"), f.control(kText, "DEZ 23"),
                   f.control(kText, "[18:06]"), f.control(kText, "4%"), f.control(kText, "old", false)});
  const auto m = f.menu(addr::kSaveLoadMenu, root);
  f.put(m + 0xc0, up);
  f.highlight(m, row);
  const auto item = read_menu(f, m);
  REQUIRE(item);
  CHECK(item->label == Phrase{{Plain, "2"}, {Plain, "PORTÃO"}, {Plain, "DEZ 23"}, {Plain, "18:06"}, {Plain, "4%"}});
  CHECK(item->menu == MenuKind::Save);
  f.put<uint32_t>(m + addr::kSaveLoadMode, 1);
  CHECK(read_menu(f, m)->menu == MenuKind::Load);
  f.highlight(m, up);
  CHECK(read_menu(f, m)->label == Phrase{{Own, "menu.scroll_up"}});
}

TEST_CASE("the save list's own button, an empty slot and the autosave") {
  FakeMenus f;
  const auto root = f.control(kRoot), back = f.control(kText), autosave = f.control(kButton), empty = f.control(kButton);
  f.children(root, {back, autosave, empty});
  f.children(autosave, {f.control(kText, "0"), f.control(kText, "AUTO-SALVAMENTO"), f.control(kText, "4%")});
  f.children(empty, {f.control(kText, "2"), f.control(kText, "VAZIO"), f.control(kText, "4%", false)});
  const auto m = f.menu(addr::kSaveLoadMenu, root);
  f.put(m + 0xbc, back);
  auto label = [&](uint32_t c) {
    f.highlight(m, c);
    const auto item = read_menu(f, m);
    REQUIRE(item);
    return item->label;
  };
  CHECK(label(back) == Phrase{{Game, "MENU_BACK"}});
  CHECK(label(autosave) == Phrase{{Plain, "0"}, {Plain, "AUTO-SALVAMENTO"}, {Plain, "4%"}});
  CHECK(label(empty) == Phrase{{Plain, "2"}, {Plain, "VAZIO"}});
}

TEST_CASE("a page of How to play is read from the game's words") {
  FakeMenus f;
  const auto root = f.control(kRoot), back = f.control(kText);
  f.children(root, {back});
  const auto m = f.menu(addr::kHowToMenu, root);
  f.put(m + 0xc4, back);
  f.put<uint32_t>(m + addr::kHowToPage, 2);
  f.highlight(m, back);
  const auto item = read_menu(f, m);
  REQUIRE(item);
  CHECK(item->label == Phrase{{Game, "MENU_BACK"}});
  CHECK(item->body == std::vector<MenuLine>{{{{Game, "MENU_HOW_TO_PLAY_PAGE_3_TITLE"}}, {}}, {{{Game, "MENU_HOW_TO_PLAY_PAGE_3_BODY_PC"}}, {}}});
}

TEST_CASE("the controls page lists the keys, or the gamepad on its second page") {
  FakeMenus f;
  const auto root = f.control(kRoot), back = f.control(kText), pad = f.control(kText, "", false);
  f.children(root, {back, pad});
  const auto m = f.menu(addr::kControlsMenu, root);
  f.put(m + 0xb8, back);
  f.put(m + 0xac, pad);
  f.highlight(m, back);
  auto item = read_menu(f, m);
  REQUIRE(item);
  REQUIRE(item->body.size() > 5);
  CHECK(item->body[0] == MenuLine{{{Own, "key.escape"}}, {{Game, "MENU_CONTROLS_MENU"}}});
  CHECK(item->body.back() == MenuLine{{{Plain, "F4"}}, {{Own, "controls.scene"}}});
  const auto keys = item->body;
  CHECK(std::ranges::find(keys, MenuLine{{{Plain, "D"}}, {{Own, "controls.describe"}, {Own, "controls.ride"}, {Own, "controls.crane"}, {Own, "controls.arena"}}}) != keys.end());
  CHECK(std::ranges::find(keys, MenuLine{{{Own, "key.derby"}}, {{Own, "controls.derby"}}}) != keys.end());
  f.put<uint8_t>(pad + addr::kControlShown, 1);
  item = read_menu(f, m);
  REQUIRE(item);
  CHECK(item->body != keys);
  CHECK(item->body[0] == MenuLine{{{Own, "pad.cross"}}, {{Game, "MENU_CONTROLS_WALK"}, {Game, "MENU_CONTROLS_OPEN_VERBS"}, {Game, "MENU_CONTROLS_CONFIRM"}, {Game, "MENU_CONTROLS_SKIP_DIALOGUE"}, {Game, "MENU_CONTROLS_ATTACK_BIKE"}, {Game, "MENU_CONTROLS_ACCELERATE"}}});
}

TEST_CASE("the audio commentary says whether it is on") {
  FakeMenus f;
  const auto root = f.control(kRoot), c = f.control(kPicture);
  for (uint32_t i = 0; i < 0x2800; i++) f.bytes[0x900000 + i] = 0;
  f.put<uint32_t>(addr::kGameObject, 0x900000);
  f.children(root, {c});
  const auto m = f.menu(addr::kBonusMenu, root);
  f.put(m + 0xc4, c);
  f.highlight(m, c);
  CHECK(read_menu(f, m)->label == Phrase{{Game, "MENU_COMMENTARY_TITLE"}});
  CHECK(read_menu(f, m)->value == Phrase{{Game, "MENU_OFF"}});
  f.put<uint8_t>(0x900000 + addr::kCommentaryOn, 1);
  CHECK(read_menu(f, m)->value == Phrase{{Game, "MENU_ON"}});
}

TEST_CASE("a picture of the concept art is told by its number, and whether it is locked") {
  FakeMenus f;
  const auto root = f.control(kRoot), back = f.control(kText), n = f.control(kText, "001"), all = f.control(kText, "147"), lock = f.control(kText);
  f.children(root, {back, n, all, lock});
  const auto m = f.menu(addr::kConceptArtMenu, root);
  f.put(m + 0xb4, back);
  f.put(m + 0xc0, n);
  f.put(m + 0xc4, all);
  f.put(m + 0xcc, lock);
  f.highlight(m, back);
  CHECK(read_menu(f, m)->body == std::vector<MenuLine>{{{{Own, "menu.picture"}}, {{Plain, "1 / 147"}, {Game, "MENU_LOCKED"}}}});
  f.put<uint8_t>(lock + addr::kControlShown, 0);
  CHECK(read_menu(f, m)->body == std::vector<MenuLine>{{{{Own, "menu.picture"}}, {{Plain, "1 / 147"}}}});
}

TEST_CASE("the juke box tells its places apart and says how its switches stand") {
  FakeMenus f;
  const auto root = f.control(kRoot), first = f.control(kButton), second = f.control(kButton), sound = f.control(kText),
             music = f.control(kText), talk = f.control(kText);
  f.children(root, {first, second, sound, music, talk});
  f.children(first, {f.control(kText, "Bloqueado")});
  f.children(second, {f.control(kText, "Increased Chances"), f.control(kText, "The Gone Jackals")});
  const auto m = f.menu(addr::kJukeboxMenu, root);
  f.put(m + 0xfc, first);
  f.put(m + 0x18c, second);
  f.put(m + 0xf0, sound);
  f.put(m + 0xd8, music);
  f.put(m + 0xdc, talk);
  f.put<uint32_t>(m + addr::kJukeboxHiFi, 1);
  auto at = [&](uint32_t c) {
    f.highlight(m, c);
    const auto item = read_menu(f, m);
    REQUIRE(item);
    return *item;
  };
  CHECK(at(first).label == Phrase{{Plain, "1"}, {Plain, "Bloqueado"}});
  CHECK(at(second).label == Phrase{{Plain, "2"}, {Plain, "Increased Chances"}, {Plain, "The Gone Jackals"}});
  CHECK(at(sound).label == Phrase{{Own, "menu.sound"}});
  CHECK(at(sound).value == Phrase{{Plain, "Hi-Fi"}});
  CHECK(at(music).label == Phrase{{Own, "menu.songs"}});
  CHECK(at(music).value == Phrase{{Own, "menu.chosen"}});
  CHECK(at(talk).label == Phrase{{Game, "MENU_JUKE_BOX_COMMENTARY"}});
  CHECK(at(talk).value.empty());
  f.put<uint32_t>(m + addr::kJukeboxHiFi, 0);
  f.put<uint32_t>(m + addr::kJukeboxList, 1);
  CHECK(at(sound).value == Phrase{{Plain, "Lo-Fi"}});
  CHECK(at(music).value.empty());
  CHECK(at(talk).value == Phrase{{Own, "menu.chosen"}});
}

TEST_CASE("the choices of a conversation") {
  FakeMenus f;
  const uint32_t panel = f.block(), list = f.block();
  f.put(panel, addr::kChoicePanel);
  f.put(panel + addr::kPanelLines, list);
  f.put<uint32_t>(panel + addr::kPanelLineCount, 4);
  const uint32_t lines[] = {f.control(kText, "Eu consigo."), f.control(kText, "N\xE3o."), f.control(kText, ""), f.control(kText, "old", false)};
  for (uint32_t i = 0; i < 4; i++) f.put(list + 4 * i, lines[i]);
  CHECK(read_choices(f, panel) == Choices{{"Eu consigo.", "Não."}, {}});
  f.put<uint8_t>(lines[1] + addr::kControlHighlighted, 1);
  CHECK(read_choices(f, panel) == Choices{{"Eu consigo.", "Não."}, 1});
  f.put<uint32_t>(panel, 0x1234);
  CHECK_FALSE(read_choices(f, panel));
  CHECK_FALSE(read_choices(f, 0));
}

TEST_CASE("the credits have nothing to choose, and are open until they are finished") {
  FakeMenus f;
  const uint32_t m = f.menu(addr::kCreditsMenu, f.control(kRoot));
  const auto item = read_menu(f, m);
  REQUIRE(item);
  CHECK(item->menu == MenuKind::Credits);
  CHECK(item->label.empty());
  f.put<uint32_t>(m + addr::kCreditsFinished, 1);
  CHECK_FALSE(read_menu(f, m));
  f.put<uint32_t>(m + addr::kCreditsFinished, 0);
  f.put<uint8_t>(m + addr::kMenuInUse, 0);
  CHECK_FALSE(read_menu(f, m));
}

namespace {
// A menu with a picture button at each of the given places. shown: those that the picture shows.
struct Listed : FakeMenus {
  uint32_t root = control(kRoot), m;
  std::map<uint32_t, uint32_t> at;
  Listed(uint32_t kind, std::vector<uint32_t> fields, std::vector<uint32_t> hidden = {}) {
    std::vector<uint32_t> all;
    for (uint32_t f : fields) all.push_back(at[f] = control(kPicture, "", std::ranges::find(hidden, f) == hidden.end()));
    children(root, all);
    m = menu(kind, root);
    for (uint32_t f : fields) put(m + f, at[f]);
  }
  std::vector<uint32_t> controls(std::vector<uint32_t> fields) {
    std::vector<uint32_t> all;
    for (uint32_t f : fields) all.push_back(at[f]);
    return all;
  }
};
const std::vector<uint32_t> kMainFields = {0xac, 0xb4, 0xb8, 0xc0, 0xc8, 0xcc, 0xd0};
}  // namespace

TEST_CASE("the main menu's buttons come in the list's order") {
  Listed f(addr::kMainMenu, kMainFields, {0xc0, 0xc8});
  CHECK(menu_buttons(f, f.m) == f.controls({0xac, 0xb8, 0xcc, 0xd0, 0xb4}));
}

TEST_CASE("the pause menu counts Resume and Save") {
  Listed f(addr::kMainMenu, kMainFields);
  f.put<uint32_t>(f.m + addr::kMainIsPause, 1);
  CHECK(menu_buttons(f, f.m) == f.controls({0xc8, 0xac, 0xc0, 0xb8, 0xcc, 0xd0, 0xb4}));
}

TEST_CASE("Help and Options and Bonus have their order") {
  Listed options(addr::kOptionsMenu, {0xc0, 0xbc, 0xb8, 0xb4, 0xb0});
  CHECK(menu_buttons(options, options.m) == options.controls({0xb0, 0xb4, 0xb8, 0xbc, 0xc0}));
  Listed bonus(addr::kBonusMenu, {0xdc, 0xd8, 0xc4, 0xc0});
  CHECK(menu_buttons(bonus, bonus.m) == bonus.controls({0xc0, 0xc4, 0xd8, 0xdc}));
}

TEST_CASE("the highlighted button knows its place") {
  Listed f(addr::kMainMenu, kMainFields, {0xc0, 0xc8});
  f.highlight(f.m, f.at[0xcc]);
  const auto item = read_menu(f, f.m);
  REQUIRE(item);
  CHECK(item->label == Phrase{{Game, "MENU_BONUS_TITLE"}});
  CHECK(item->place == 3);
  CHECK(item->of == 5);
}

TEST_CASE("other menus have no place") {
  FakeMenus f;
  const auto root = f.control(kRoot), back = f.control(kText);
  f.children(root, {back});
  const auto m = f.menu(addr::kHowToMenu, root);
  f.put(m + 0xc4, back);
  f.highlight(m, back);
  const auto item = read_menu(f, m);
  REQUIRE(item);
  CHECK(item->place == 0);
  CHECK(item->of == 0);
  CHECK(menu_buttons(f, m).empty());
}

TEST_CASE("a menu not in use has no buttons") {
  Listed f(addr::kMainMenu, kMainFields);
  f.put<uint8_t>(f.m + addr::kMenuInUse, 0);
  CHECK(menu_buttons(f, f.m).empty());
}

TEST_CASE("a box in front hides the list") {
  Listed f(addr::kMainMenu, kMainFields, {0xc0, 0xc8});
  const auto box = f.menu(addr::kMessageBox, f.control(kRoot));
  const uint32_t alone[] = {f.m}, both[] = {f.m, box};
  CHECK(front_menu_buttons(f, alone) == f.controls({0xac, 0xb8, 0xcc, 0xd0, 0xb4}));
  CHECK(front_menu_buttons(f, both).empty());
  f.put<uint8_t>(box + addr::kMenuInUse, 0);  // the box has closed
  CHECK(front_menu_buttons(f, both) == f.controls({0xac, 0xb8, 0xcc, 0xd0, 0xb4}));
}

TEST_CASE("what is no menu any more is passed over") {
  Listed f(addr::kMainMenu, kMainFields, {0xc0, 0xc8});
  const auto gone = f.menu(0x123456, f.control(kRoot));  // its memory holds something else by now
  const uint32_t both[] = {f.m, gone};
  CHECK(front_menu_buttons(f, both) == f.controls({0xac, 0xb8, 0xcc, 0xd0, 0xb4}));
}

TEST_CASE("where the game does not let you save, Save is not in the list") {
  auto fields = kMainFields;
  fields.push_back(addr::kMainNoSavingSign);
  Listed f(addr::kMainMenu, fields);
  f.put<uint32_t>(f.m + addr::kMainIsPause, 1);
  CHECK(menu_buttons(f, f.m) == f.controls({0xc8, 0xac, 0xb8, 0xcc, 0xd0, 0xb4}));
  f.highlight(f.m, f.at[0xb8]);
  CHECK(read_menu(f, f.m)->place == 3);
  CHECK(read_menu(f, f.m)->of == 6);
  f.put<uint8_t>(f.at[addr::kMainNoSavingSign] + addr::kControlShown, 0);
  CHECK(menu_buttons(f, f.m).size() == 7);
}
