#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>

#include "core/arrival.h"
#include "core/alarm_lines.h"
#include "core/control_watch.h"
#include "core/credits.h"
#include "core/describer.h"
#include "core/drawn_watch.h"
#include "core/explorer.h"
#include "core/log.h"
#include "core/menu_speech.h"
#include "core/mod_text.h"
#include "core/pak.h"
#include "core/start_notice.h"
#include "core/text_clean.h"
#include "game/addresses.h"
#include "game/close_ups.h"
#include "game/game_state.h"
#include "game/hooks.h"
#include "game/keys.h"
#include "game/live_memory.h"
#include "game/menu_reader.h"
#include "game/menu_walk.h"
#include "game/probe.h"
#include "derby_scene.h"
#include "ride_sounds.h"
#include "scenes/crane_watch.h"
#include "scenes/fight_watch.h"
#include "scenes/ramp_watch.h"
#include "scenes/field_watch.h"
#include "scenes/stadium_watch.h"
#include "scenes/ride_watch.h"
#include "speech.h"

namespace {
std::filesystem::path game_folder() {
  wchar_t path[MAX_PATH];
  GetModuleFileNameW(nullptr, path, MAX_PATH);
  return std::filesystem::path(path).parent_path();
}

bool this_build_is_supported() {
  auto base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
  auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
  log_line(std::format("program timestamp {:08x} size {:x}", nt->FileHeader.TimeDateStamp,
                       nt->OptionalHeader.SizeOfImage));
  return is_supported_build(nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
}

Lang windows_language() {
  return language_of_windows(GetUserDefaultUILanguage());
}

// Everything the player hears is in the language chosen in the game, also after a change.
class PlayerLanguage {
 public:
  explicit PlayerLanguage(const std::filesystem::path& game) : game_(game) {}

  void use(Lang lang) {
    if (lang_ == lang) return;
    lang_ = lang;
    const std::string name = language_code(lang);
    const auto file = read_language_file(game_, "localization/" + name + ".speech.info");
    const auto menus = read_language_file(game_, "localization/" + name + ".uitext.info");
    // The Russian translation by fans stands in the place of one of the game's languages.
    const Letters spoken = file && is_russian(*file) ? Letters::Russian : Letters::Western;
    letters = menus && is_russian(*menus) ? Letters::Russian : Letters::Western;
    if (spoken == Letters::Russian || letters == Letters::Russian) lang = Lang::Ru;
    words = ModText::load(game_ / "A11y" / "text", lang);
    const auto english = read_from_pak(game_ / "full.data", "localization/en.speech.info");
    table_ = file && english ? LocTable::parse(*file, *english, spoken) : std::nullopt;
    names = ModText::load(game_ / "A11y" / "text", lang, "names.");
    rooms = ModText::load(game_ / "A11y" / "text", lang, "rooms.");
    scenes = ModText::load(game_ / "A11y" / "text", lang, "scenes.");
    game_words = (menus ? UiText::parse(*menus, letters) : std::nullopt).value_or(UiText{});
    log_line(std::format("language {}{}, {} translated lines, {} menu words, {} words of our own", name, lang == Lang::Ru ? " in Russian" : "",
                         table_ ? table_->records() : 0, game_words.size(), words.all().size()));
  }

  std::string line(const std::vector<uint8_t>& raw) const {
    RawLine line = parse_line(raw, letters);
    if (!line.voice_id) line.text = game_words.find_printed(line.text).value_or(line.text);  // printed on a monitor
    return line_for_player(line, table_ ? &*table_ : nullptr);
  }

  bool known() const { return lang_.has_value(); }

  ModText words;
  UiText game_words;
  Letters letters = Letters::Western;  // of the words in the menus
  ModText names, rooms, scenes;

 private:
  std::filesystem::path game_;
  std::optional<Lang> lang_;
  std::optional<LocTable> table_;
};

bool game_is_in_front() {
  DWORD process = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &process);
  return process == GetCurrentProcessId();
}

// NVDA can miss that the game has taken over from Steam's own window. It then stays in
// browse mode and keeps Enter and the arrow keys for itself. Saying again that the game
// has the focus puts that right; if NVDA already knows, it ignores it.
class FocusReminder {
 public:
  void check() {
    const bool front = game_is_in_front();
    const uint64_t now = GetTickCount64();
    if (front && !was_front_) since_ = now, sent_ = 0;
    was_front_ = front;
    constexpr uint64_t after[] = {500, 2000, 5000};
    if (!front || sent_ == std::size(after) || now - since_ < after[sent_]) return;
    sent_++;
    NotifyWinEvent(EVENT_OBJECT_FOCUS, GetForegroundWindow(), OBJID_CLIENT, CHILDID_SELF);
  }

 private:
  bool was_front_ = false;
  uint64_t since_ = 0;
  size_t sent_ = 0;
};

// F2 turns the reading of dialogue on and off. The choice is kept for the next time.
class DialogueSwitch {
 public:
  explicit DialogueSwitch(const std::filesystem::path& ini) : ini_(ini) {
    on_ = GetPrivateProfileIntW(L"speech", L"dialogue", 1, ini_.c_str()) != 0;
    speech_set_dialogue(on_);
  }

  bool on() const { return on_; }

  void check(const ModText& words) {
    const bool down = GetAsyncKeyState(VK_F2) < 0;
    const bool pressed = down && !was_down_ && game_is_in_front();
    was_down_ = down;
    if (!pressed) return;
    on_ = !on_;
    speech_set_dialogue(on_);
    if (!WritePrivateProfileStringW(L"speech", L"dialogue", on_ ? L"1" : L"0", ini_.c_str()))
      log_line("config.ini could not be written");
    say(Priority::Warning, words.get(on_ ? "speech.on" : "speech.off"));
  }

 private:
  std::filesystem::path ini_;
  bool on_, was_down_ = false;
};

// F3 goes through how loud the sounds of the road are. The choice is kept for the next time.
class RoadLoudness {
 public:
  explicit RoadLoudness(const std::filesystem::path& ini) : ini_(ini) {
    now_ = std::clamp<int>(GetPrivateProfileIntW(L"road", L"loudness", 2, ini_.c_str()), 0, 3);
  }

  int now() const { return now_; }

  void check(const ModText& words) {
    const bool down = GetAsyncKeyState(VK_F3) < 0;
    const bool pressed = down && !was_down_ && game_is_in_front();
    was_down_ = down;
    if (!pressed) return;
    now_ = (now_ + 1) % 4;
    if (!WritePrivateProfileStringW(L"road", L"loudness", std::to_wstring(now_).c_str(), ini_.c_str()))
      log_line("config.ini could not be written");
    say(Priority::Warning, words.get(std::format("ride.loudness.{}", now_)));
  }

 private:
  std::filesystem::path ini_;
  int now_ = 2;
  bool was_down_ = false;
};

// Everything told and sounded while riding.
class Riding {
 public:
  Riding(const PlayerLanguage& l, RideSounds& sounds) : words_(l), sounds_(sounds) {}

  bool shouting() const { return ride_watch_.shouting(GetTickCount64()); }

  void update(const GameState& state, bool menu_open, int loudness) {
    const auto ride = state.ride();
    auto signs = take_ride_signs();
    const bool front = game_is_in_front();
    if (!front || menu_open) signs.edges.reset(), ride_watch_.forget_edges();  // no edge is heard or told then
    const auto fight = ride ? ride->fight : std::nullopt;
    const auto news = fight_watch_.update(fight);
    const auto told = ride_watch_.update(ride, signs, GetTickCount64(), front && GetAsyncKeyState(VK_BACK) < 0);
    // A warning drops the one before it, so what comes at one moment is one line.
    std::string warning;
    for (const auto& n : told) {
      if (n.priority == Priority::Warning) warning += (warning.empty() ? "" : " ") + words_.words.get(n.key);
      else say(n.priority, words_.words.get(n.key));
    }
    // Who it is comes before what they do.
    if (news.rider && !warning.empty()) warning = words_.words.get(news.rider) + " " + warning;
    else if (news.rider) say(Priority::Event, words_.words.get(news.rider));
    if (!warning.empty()) say(Priority::Warning, warning);
    const bool d_down = GetAsyncKeyState('D') < 0;
    if (d_down && !std::exchange(d_was_down_, d_down) && ride && front && !menu_open) {
      std::string text;
      for (const auto& key : ride_watch_.now(*ride)) text += (text.empty() ? "" : " ") + words_.words.get(key);
      say(Priority::Menu, text);
    }
    d_was_down_ = d_down;
    // In a fight the game's own Tab changes the weapon; for the goggles it has only the mouse.
    const bool tab_down = GetAsyncKeyState(VK_TAB) < 0 && GetAsyncKeyState(VK_MENU) >= 0;
    if (tab_down && !tab_was_down_ && ride && front && !menu_open && ride_watch_.goggles_key(*ride)) press_right_button();
    tab_was_down_ = tab_down;
    const bool reach = ride && sound_wanted(fight_watch_.in_reach(), can_strike(fight, ride->part), front, menu_open);
    const auto edge = ride ? edge_cue(signs.edges, ride->ben_x) : EdgeCue{};
    if (reach != was_reach_) log_line(std::format("reach sound {} distance {}", reach, fight ? fight->foe.x - fight->ben.x : 0));
    if (edge.off != was_off_) log_line(std::format("off the road {} at {}", edge.off, ride ? ride->ben_x : 0));
    was_reach_ = reach, was_off_ = edge.off;
#ifdef FTA_PROBE
    // For a test player that gets nothing but what can be heard.
    static std::string heard;
    if (auto cue = std::format("cue {:.1f} {:.1f} {} {}", edge.left, edge.right, reach, fight ? 1 : 0); cue != heard) log_line(heard = cue);
#endif
    if (!sounds_.set(reach, edge, loudness) && !std::exchange(told_no_sound_, true)) say(Priority::Event, words_.words.get("ride.no_sound"));
  }

 private:
  const PlayerLanguage& words_;
  FightWatch fight_watch_;
  RideWatch ride_watch_;
  RideSounds& sounds_;
  bool was_reach_ = false, was_off_ = false, d_was_down_ = false, tab_was_down_ = false, told_no_sound_ = false;
};

// What the cutscenes show, and the key F4, which repeats it.
class Scenes {
 public:
  explicit Scenes(const PlayerLanguage& l) : words_(l), describer_(l.scenes) {}

  void update(const GameState& state, bool menu_open, const LineBox::Taken& spoken) {
    const int64_t now = GetTickCount64();
    if (spoken.scene) describer_.scene_skipped(), speech_cut(Priority::Scene), speech_cut(Priority::Credits);
    else if (spoken.skipped) describer_.skipped();
    for (const auto& film : take_film_news()) {
      in_film_ = !film.name.empty();
      if (in_film_) speech_cut(Priority::Scene), speech_cut(Priority::Credits);
      in_film_ ? describer_.event("film." + film.name, film.when) : describer_.film_over(film.when);
    }
    if (const int room = state.room().value_or(0); room != room_) {
      const int from = std::exchange(room_, room);
      describer_.event(std::format("room.{}-{}", room == addr::kScreenSaver ? 0 : from, room), now);
    }
    const bool control = state.in_control().value_or(false);
    if (!menu_open && control_.update(room_, control)) describer_.event(std::format("scene.{}", room_), now);
    for (const int id : drawn_.update(room_, state.drawn(), now)) describer_.event(std::format("thing.{}", id), now);
    if (credits_ended()) describer_.event("names.end", now);
    // A ride begins with the part that the one before ended with, so only a change is news.
    const auto ride = state.ride();
    const int part = ride ? ride->part : 0;
    if (const int before = std::exchange(part_, part); before && part && part != before) describer_.event(std::format("road.{}", part), now);
    // Who is seen at the wheel, when the picture is the inside of a car.
    if (const int seen = room_ == addr::kInsideCar ? state.var(addr::kSeenInCar).value_or(0) : 0; seen != in_car_ && (in_car_ = seen)) {
      describer_.event(std::format("car.{}", seen), now);
    }
    // The alarm at the gas tower is a siren and nothing else.
    if (const bool alarm = state.flag(addr::kTowerAlarm).value_or(false); alarm != alarm_ && (alarm_ = alarm) && room_ == addr::kTowerYard) {
      describer_.event(std::format("flag.{}", addr::kTowerAlarm), now);
    }
    for (const auto& raw : spoken.lines) {
      const RawLine line = parse_line(raw);
      describer_.voice(letters_in(words_.line(raw)), now);
      if (line.voice_id) describer_.event(std::format("voice.{:X}", *line.voice_id), now);
    }
    if (menu_open) return;
    if (const auto text = describer_.update(now, !in_film_ && control)) say(Priority::Scene, *text);
    const bool f4 = GetAsyncKeyState(VK_F4) < 0 && GetAsyncKeyState(VK_MENU) >= 0;
    if (f4 && !std::exchange(f4_was_down_, f4) && game_is_in_front()) say(Priority::Menu, describer_.last().empty() ? words_.words.get("scene.none") : describer_.last());
    f4_was_down_ = f4;
  }

 private:
  const PlayerLanguage& words_;
  Describer describer_;
  DrawnWatch drawn_;
  ControlWatch control_;
  int room_ = 0, in_car_ = 0, part_ = 0;
  bool in_film_ = false, f4_was_down_ = false, alarm_ = false;
};

// The names in the opening film, at the end of the game, and in the menu.
class CreditsReader {
 public:
  explicit CreditsReader(const std::filesystem::path& game) : roll_(credits_in_file(read_from_pak(game / "full.data", "ui/credits/credits.credits.xml").value_or(std::vector<uint8_t>{}))) {}

  void update(const std::optional<MenuItem>& menu, bool scene_skipped, Letters letters) {
    const bool open = menu && menu->menu == MenuKind::Credits;
    if (was_open_ && !open) speech_cut(Priority::Credits);
    was_open_ = open;
    if (const auto names = take_credits(!menu && !scene_skipped, letters)) say(Priority::Credits, *names);
    if (open && !game_is_in_front()) return;  // the list waits; it would be read over another program
    if (const auto line = roll_.next(open, GetTickCount64())) say(Priority::Credits, *line);
  }

 private:
  CreditsRoll roll_;
  bool was_open_ = false;
};

// The crane, the dog below it, the Cavefish's ramp and the stadium's floor.
class Puzzles {
 public:
  Puzzles(const PlayerLanguage& l, FieldWatch& field) : words_(l.words), watch_(l.words), field_(field) {}

  void update(const GameState& state, bool menu_open, std::optional<Order> given) {
    if (menu_open) {  // another saved game may be loaded, and what differs there has not just happened
      watch_.update({}, {}, 0), yard_ = {}, ramp_ = {}, stadium_ = {}, meters_ = {}, truck_ = {};
      field_.update({}, 0);
      return;
    }
    const auto crane = state.crane();
    if (const auto room = state.room()) {
      const auto dog = state.actor(addr::kDog);
      const auto key = yard_.update({*room, state.flag(addr::kOnCraneGround).value_or(false), state.flag(addr::kMeatGiven).value_or(false), dog && dog->room == *room});
      if (!key.empty()) say(Priority::Change, words_.get(key));
    }
    if (const auto key = ramp_.update(state.ramp()); !key.empty()) say(Priority::Change, words_.get(key));
    if (const auto key = stadium_.update(state.stadium(), GetTickCount64()); !key.empty()) say(key == "stadium.on" || key == "stadium.off" || key == "stadium.caught" ? Priority::Change : Priority::Event, words_.get(key));
    for (const auto& n : field_.update(state.field(), GetTickCount64())) say(n.kind == "step" ? Priority::Menu : n.kind == "battery" ? Priority::Change : Priority::Event, n.text, n.kind);
    if (const auto key = meters_.update(state.meters()); !key.empty()) say(Priority::Change, words_.get(key), "meters");
    if (const auto key = truck_.update(state.truck(), GetTickCount64()); !key.empty()) say(Priority::Change, words_.get(key), "truck");
    std::optional<int> pulled;
    for (const auto& s : kSpots)
      if (crane && given && given->action == Action::Click && s.id / 1000 == addr::kCraneRoom && s.x == given->object && s.y == given->second) pulled = s.id % 1000;
    if (pulled)  // what the control before it did is old, and nobody waits for the rest of D
      for (Priority old : {Priority::Menu, Priority::Description}) speech_cut(old);
    if (const auto news = watch_.update(crane, pulled, GetTickCount64()); !news.empty()) say(Priority::Menu, news);
  }

  std::string now(const GameState& state) const {
    const auto crane = state.crane();
    if (crane) return watch_.now(*crane);
    auto key = RampWatch::now(state.ramp());
    if (field_.here()) return field_.now();
    if (key.empty()) key = StadiumWatch::now(state.stadium());
    if (key.empty()) key = MeterWatch::now(state.meters());
    if (key.empty()) key = TruckWatch::now(state.truck());
    return key.empty() ? "" : words_.get(key);
  }

 private:
  const ModText& words_;
  CraneWatch watch_;
  YardWatch yard_;
  RampWatch ramp_;
  StadiumWatch stadium_;
  FieldWatch& field_;
  MeterWatch meters_;
  TruckWatch truck_;
};

// The game's window goes on asking it even if the rest of the mod has stopped.
KeyBox keys_of_the_game;

// Going through the room and giving orders from the keyboard.
class Exploring {
 public:
  Exploring(const PlayerLanguage& l, FieldWatch& field) : words_(l), field_(field), explorer_(Names(l.game_words, l.names, l.words), l.words, l.rooms) {}

  // Gives back the last order to the game in this round, if any. standing: said before the description of the place.
  std::optional<Order> update(bool menu_open, const Memory& memory, const std::string& standing) {
    std::optional<Order> given;
    watch_keys(box_);
    RoomNow now = room_now();
    const int place = now.room * 2 + now.close_up;  // coming out of a close-up is arriving too
    const auto choices = now.choosing ? std::optional(read_choices(memory, choice_panel(), words_.letters).value_or(Choices{})) : std::nullopt;
    if (auto news = choice_speech_.update(choices, now.in_control && !menu_open, words_.words, GetTickCount64()))
      say(news->can_wait ? Priority::Description : Priority::Menu, news->text);
    const bool ours = now.room && now.room != addr::kFilmScreen && now.room != addr::kClosingCredits && (now.usual_controls || (now.close_up && now.in_control)) && !menu_open && game_is_in_front();
    if (ours) {
      if (!now.close_up && arrival_.done(place)) log_nameless(now);
      const bool cane = now.room == addr::kTruckFront && std::ranges::find(now.things, addr::kCane, &Thing::id) != now.things.end();
      explorer_.update(now.room, std::move(now.things), std::move(now.carried), now.ben_x, now.ben_y);
      if (cane && !cane_) explorer_.point_at(addr::kCane);  // a mouse is on it already, for it comes out where the panel was
      cane_ = cane;
    }
    if (arrival_.update(place, ours, GetTickCount64(), now.room == addr::kFilmScreen)) say(Priority::Place, explorer_.arrival());
    if (auto news = explorer_.news(); !news.empty()) say(Priority::Menu, news);
    for (Key key : box_.take()) {
      const Answer answer = press(key, standing);
      if (!answer.text.empty()) say(Priority::Menu, answer.text);
      if (!answer.order) continue;
      log_line(std::format("order {} {} {}", (int)answer.order->action, answer.order->object, answer.order->second));
      give_order(*answer.order);
      given = answer.order;
    }
    box_.keep(ours, explorer_.busy(), now.close_up, field_.here());
    return given;
  }

 private:
  Answer press(Key key, const std::string& standing) {
    switch (key) {
      case Key::Left: return {explorer_.next(-1)};
      case Key::Right: return {explorer_.next(1)};
      case Key::Up: return explorer_.next_action(-1);
      case Key::Down: return explorer_.next_action(1);
      case Key::Enter: return explorer_.act();
      case Key::Look: return explorer_.act(Action::Look);
      case Key::Mouth: return explorer_.act(Action::Mouth);
      case Key::Kick: return explorer_.act(Action::Kick);
      case Key::Hands: return explorer_.act(Action::Hands);
      case Key::Walk: return explorer_.act(Action::Walk);
      case Key::Carried: return {explorer_.open_or_close()};
      case Key::Escape: return {explorer_.cancel()};
      case Key::Describe:
        speech_cut(Priority::Description);
        if (!standing.empty()) say(Priority::Menu, standing);
        say(Priority::Description, explorer_.description());
        return {};
      case Key::StepLeft:
      case Key::StepUp:
      case Key::StepRight:
      case Key::StepDown: return field_.step(key, GetTickCount64());
      default: return explorer_.nth(size_t(key) - size_t(Key::One) + 1);
    }
  }

  // So that a name can be given in the next version.
  void log_nameless(const RoomNow& now) {
    const Names names(words_.game_words, words_.names, words_.words);
    auto check = [&](int id, const std::string& english, bool carried = false) {
      if (!(carried ? names.carried(id) : names.of(id, english)) && logged_.insert(id).second) log_line(std::format("no name for object {} \"{}\" in room {}", id, english, now.room));
    };
    for (const Thing& t : now.things)
      if (!t.is_exit) check(t.id, t.english);
    for (int id : now.carried) check(id, "", true);
  }

  const PlayerLanguage& words_;
  FieldWatch& field_;
  bool cane_ = false;
  KeyBox& box_ = keys_of_the_game;
  Explorer explorer_;
  Arrival arrival_;
  ChoiceSpeech choice_speech_;
  std::set<int> logged_;
};

// Tells the player why nothing else will be heard.
void say_off(const std::filesystem::path& a11y, const char* why) {
  log_line(std::format("the mod is off: {}", why));
  const auto words = ModText::load(a11y / "text", language_with(a11y.parent_path(), current_language(), windows_language()));
  for (StartNotice notice; !notice.finished(); Sleep(50))
    if (notice.due(game_is_in_front(), GetTickCount64())) say(Priority::Warning, words.get(why));
}

void run_mod(const std::filesystem::path& game, const std::filesystem::path& a11y) {
  int fail = 0;  // test sessions only: 1 as on an unknown build, 2 an error during play
#ifdef FTA_PROBE
  std::ifstream(a11y / "fail.txt") >> fail;
#endif
  if (!this_build_is_supported() || fail == 1) return say_off(a11y, "mod.wrong_build");
  if (!install_hooks()) return say_off(a11y, "mod.failed");
  PlayerLanguage language(game);
  LiveMemory memory;
  GameState state(memory);
  DialogueSwitch dialogue(a11y / "config.ini");
#ifdef FTA_PROBE
  int scene = 0;
  std::ifstream(a11y / "scene.txt") >> scene;
  probe_start(a11y);
#endif
  FocusReminder focus;
  MenuSpeech menu_speech;
  FieldWatch field(language.words);
  Exploring exploring(language, field);
  RoadLoudness loudness(a11y / "config.ini");
  RideSounds sounds;
  Riding riding(language, sounds);
  DerbyScene derby(language.words, language.rooms, sounds);
  Puzzles puzzles(language, field);
  Scenes scenes(language);
  CreditsReader credits(game);
  AlarmLines alarm;
  const uint64_t start = GetTickCount64();
  bool greeted = false, menu_was_open = false;
  int last_room = -1, room_heard = 0;
  std::string asked;
  for (;; Sleep(10)) {
    focus.check();
    if (fail == 2 && GetTickCount64() - start > 8000) throw std::runtime_error("test");
    if (const auto lang = current_language()) {
      language.use(*lang);
    } else if (!language.known() && GetTickCount64() - start > 10'000) {
      log_line("the game's language is not known, using the one of Windows");
      language.use(windows_language());
    }
    const bool ready = language.known();  // even without our own words, dialogue and menus are read
    if (ready && !greeted) say(Priority::Event, greeting(language.words, dialogue.on()));
    greeted |= ready;
    if (ready) {
      if (const int now = state.room().value_or(0); now != room_heard) room_heard = now, speech_moved();
      auto spoken = take_spoken_lines();
      alarm.filter(spoken.lines, state.room().value_or(0));
      if (spoken.skipped) speech_cut(Priority::Dialogue);
      dialogue.check(language.words);
      const auto menu = read_front_menu(memory, opened_menus(), language.letters);
      if (menu_was_open && !menu) speech_cut(Priority::Menu);
      menu_was_open = menu.has_value();
      puzzles.update(state, menu.has_value(), exploring.update(menu.has_value(), memory, puzzles.now(state)));
      if (take_menu_repeat()) menu_speech.again();
      if (auto text = menu_speech.update(menu, language.game_words, language.words, GetTickCount64()))
        say(Priority::Menu, *text);
      // The game stands still until its question is answered.
      if (auto text = state.asked(); text != asked) {
        asked = std::move(text);
        asked.empty() ? speech_cut(Priority::Menu) : say(Priority::Menu, language.game_words.find_printed(asked).value_or(asked));
      }
      loudness.check(language.words);
      riding.update(state, menu.has_value(), loudness.now());
      derby.update(state, menu.has_value(), !menu && asked.empty() && game_is_in_front(), loudness.now());
      // What riders shout in a fight must not hold back what the player needs to know.
      for (const auto& raw : spoken.lines) say(riding.shouting() ? Priority::Shout : Priority::Dialogue, language.line(raw));
      scenes.update(state, menu.has_value(), spoken);
      credits.update(menu, spoken.scene, language.letters);
    }
    const auto room = state.room();
    if (!room) continue;
#ifdef FTA_PROBE
    if (scene && *room == 0) {
      *reinterpret_cast<int16_t*>(LiveMemory::at(addr::kStartScene)) = static_cast<int16_t>(scene);
      *reinterpret_cast<int32_t*>(LiveMemory::at(addr::kSceneStartOn)) = 1;
    }
#endif
    if (*room != last_room) log_line(std::format("room {}", last_room = *room));
#ifdef FTA_PROBE
    probe_tick(state);
#endif
  }
}

DWORD WINAPI run(void*) {
  const auto game = game_folder(), a11y = game / "A11y";
  try {
    log_open(a11y / "a11y.log");
    speech_start(a11y);
    run_mod(game, a11y);
  } catch (const std::exception& e) {
    // The game must go on, whatever happens to the mod.
    keys_of_the_game.keep(false, false);
    try {
      log_line(std::format("error: {}", e.what()));
      say_off(a11y, "mod.failed");
    } catch (...) {
    }
  }
  return 0;
}
}  // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, void*) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(self);
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (_wcsicmp(std::filesystem::path(path).filename().c_str(), L"Throttle.exe") == 0)
      CloseHandle(CreateThread(nullptr, 0, run, nullptr, 0, nullptr));
  }
  return TRUE;
}
