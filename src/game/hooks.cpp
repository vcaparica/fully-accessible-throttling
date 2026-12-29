#include "game/hooks.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <atomic>
#include <format>
#include <intrin.h>
#include <map>
#include <mutex>

#include "MinHook.h"
#include "core/credits.h"
#include "core/film_lines.h"
#include "core/fresh_list.h"
#include "core/log.h"
#include "core/order_box.h"
#include "core/turn_keys.h"
#include "game/addresses.h"
#include "game/game_state.h"
#include "game/live_memory.h"
#ifdef FTA_PROBE
#include "game/probe.h"
#endif

namespace {
constexpr uint32_t kLongestLine = 2048, kPage = 4096;

std::mutex lock;
LineBox lines;

void(__cdecl* real_speak_line)();
std::vector<uint32_t> menus;

void* real_load_table;
void* real_menu_update;
bool highlight_found = false;
void* real_open_credits;
void* volatile localization;
void* volatile localization_kind;  // its first field, which changes when the game throws it away

// Runs on the game's thread, so it only copies.
void keep_line() {
#ifdef FTA_PROBE
  static const bool said = (log_line(std::format("probe: lines on thread {}", GetCurrentThreadId())), true);
  (void)said;
#endif
  LiveMemory memory;
  uint32_t text = 0;
  if (!memory.read(addr::kSpeakText, &text, 4) || !text) return;
  std::vector<uint8_t> line;
  // Page by page, because the text may end just before memory that cannot be read.
  while (line.size() < kLongestLine) {
    const uint32_t from = text + (uint32_t)line.size(), n = kPage - from % kPage;
    std::vector<uint8_t> part(std::min(n, kLongestLine - (uint32_t)line.size()));
    if (!memory.read_pointer(from, part.data(), part.size())) break;
    line.insert(line.end(), part.begin(), part.end());
  }
  lines.add(std::move(line));
}

// The game's function takes no arguments, neither on the stack nor in registers.
void __cdecl speak_line() {
  keep_line();
  real_speak_line();
}

Credits credits;  // under lock

const char*(__cdecl* real_film_line)(void*, int, int);

// The lines inside films, and what riders shout: the game looks them up here, already translated.
const char* __cdecl film_line(void* texts, int number, int translated) {
  const char* text = real_film_line(texts, number, translated);
  try {
    if (translated && text) {
      static std::mutex own;
      static FilmLines films;
      const std::string line(text, strnlen(text, kLongestLine));
      std::scoped_lock hold(own);
      if (films.is_new(static_cast<int16_t>(number), line, GetTickCount64())) lines.add({line.begin(), line.end()});
      else if (line.starts_with("^f")) {
        std::scoped_lock names(lock);
        credits.add(static_cast<int16_t>(number), line, GetTickCount64());
      }
    }
  } catch (...) {  // the game must go on
  }
  return text;
}

void(__cdecl* real_draw_text)(const char*, const char*, int, int, int, int, int, int);
void __cdecl draw_text(const char* text, const char* same, int lettering, int color, int x, int y, int centered, int elsewhere) {
  try {
    uint8_t room = 0;
    if (text && LiveMemory().read(addr::kRoom, &room, 1) && room == addr::kClosingCredits) {
      std::scoped_lock hold(lock);
      credits.add_closing(std::string(text, strnlen(text, kLongestLine)), GetTickCount64(), y);
    }
  } catch (...) {  // the game must go on
  }
  real_draw_text(text, same, lettering, color, x, y, centered, elsewhere);
}

// Notes which object holds the texts and goes on as if nothing happened.
__declspec(naked) void load_table() {
  __asm {
    push eax
    mov eax, [ecx]
    mov localization_kind, eax
    mov localization, ecx
    pop eax
    jmp dword ptr [real_load_table]
  }
}

// On the game's thread, on every update of a menu that fades in or out.
void __stdcall keep_menu(uint32_t menu) {
  std::scoped_lock hold(lock);
  if (!menus.empty() && menus.back() == menu) return;
  std::erase(menus, menu);
  menus.push_back(menu);
  if (menus.size() > 16) menus.erase(menus.begin());
}

__declspec(naked) void menu_update() {
  __asm {
    pushad
    push ecx
    call keep_menu
    popad
    jmp dword ptr [real_menu_update]
  }
}

__declspec(naked) void open_credits() {
  __asm {
    pushad
    push ecx
    call keep_menu
    popad
    jmp dword ptr [real_open_credits]
  }
}

// What the ride puts on the screen. The game does all of this on its own thread.
std::vector<std::string> films_started;
std::map<int, uint64_t> icons_seen;  // when
std::optional<RoadEdges> edges;
uint64_t edges_seen = 0;
constexpr int kCaveIcon = -1;  // the same picture as the exit's

int(__cdecl* real_ride_part)(int, void*, const char*, int, int, int, int);
int __cdecl ride_part(int part, void* a, const char* film, int b, int c, int d, int e) {
  try {
    const std::string name = film ? film_name(std::string(film, strnlen(film, MAX_PATH))) : "";
    static FilmLines asked;  // the game asks again until the film has begun
    std::scoped_lock hold(lock);
    if (asked.is_new(part, name, GetTickCount64())) {
      films_started.push_back(name);
      log_line(std::format("ride part {} {}", part, name));
#ifdef FTA_PROBE
      probe_picture();
#endif
    }
  } catch (...) {  // the game must go on
  }
  return real_ride_part(part, a, film, b, c, d, e);
}

void(__cdecl* real_show_icon)(int, int, int);
void __cdecl show_icon(int icon, int x, int y) {
  try {
    if (icon == 6 && _ReturnAddress() == LiveMemory::at(addr::kCaveIconFrom)) icon = kCaveIcon;
    std::scoped_lock hold(lock);
    auto& seen = icons_seen[icon];
    if (GetTickCount64() - seen > 1000) {
      log_line(std::format("sign {}", icon));
#ifdef FTA_PROBE
      probe_picture();
#endif
    }
    seen = GetTickCount64();
  } catch (...) {
  }
  real_show_icon(icon == kCaveIcon ? 6 : icon, x, y);
}

int(__cdecl* real_mine_road_cue)(int, int, int, int, const int16_t*, int, int);
int __cdecl mine_road_cue(int a, int b, int c, int d, const int16_t* words, int e, int f) {
  if (words && words[0] == addr::kEdgeCue && words[1] == addr::kEdgeCueKind) {
    std::scoped_lock hold(lock);
    edges = {words[addr::kEdgeLeft], words[addr::kEdgeRight]};
    edges_seen = GetTickCount64();
  }
  return real_mine_road_cue(a, b, c, d, words, e, f);
}

std::vector<FilmNews> film_news;  // under lock
void(__cdecl* real_play_film)(int, const char*);
void __cdecl play_film(int kind, const char* file) {
  const auto tell = [](std::string name) {
    try {
      log_line(name.empty() ? "film over" : "film " + name);
      std::scoped_lock hold(lock);
      film_news.push_back({std::move(name), GetTickCount64()});
    } catch (...) {  // the game must go on
    }
  };
  const bool film = is_film(kind, file);
  if (film) tell(film_name(std::string(file, strnlen(file, MAX_PATH))));
  real_play_film(kind, file);
  if (film) tell({});
}

std::atomic<uint64_t> right_button_until{0};
void(__cdecl* real_mouse_state)(int, int, int, int);
void __cdecl mouse_state(int x, int y, int left, int right) {
  real_mouse_state(x, y, left, GetTickCount64() < right_button_until ? 1 : right);
}

OrderBox orders;
RoomNow latest;
uint64_t latest_time = 0;
void* real_build_choices;

RoomNow look_around(const GameState& game) {
  RoomNow now;
  now.room = game.room().value_or(0);
  now.usual_controls = game.usual_controls();
  now.in_control = game.in_control().value_or(false);
  now.choosing = game.controls() == Controls::Conversation;
  now.close_up = game.controls() == Controls::CloseUp;
  now.things = game.things();
  static FreshList list;
  if (!list.is_fresh(now.room, now.things)) now.usual_controls = now.in_control = false;
  if (now.close_up) now.things = game.close_up();
  now.carried = game.carried();
  if (const auto ben = game.actor(addr::kBen); ben && ben->room == now.room) now.ben_x = ben->x, now.ben_y = ben->y;
  return now;
}

// As a click of the mouse there, without moving the pointer: the room's own script looks at variables 1 to 4.
void click(const GameState& game, const Order& order) {
  auto* vars = *reinterpret_cast<int16_t**>(LiveMemory::at(addr::kVarsPointer));
  const bool line = order.action == Action::ClickLine;
  const int16_t old[] = {vars[1], vars[2], vars[3], vars[4]};
  if (!line) vars[1] = vars[3] = static_cast<int16_t>(order.object), vars[2] = vars[4] = static_cast<int16_t>(order.second);
  int16_t values[16]{static_cast<int16_t>(line ? 1 : 2), static_cast<int16_t>(line ? order.object : 0), 1, 0};
  reinterpret_cast<void(__cdecl*)(int, int, int, int16_t*)>(LiveMemory::at(addr::kRunScript))(game.var(addr::kClickScript).value_or(0), 0, 0, values);
  std::copy(std::begin(old), std::end(old), vars + 1);
}

// On the game's thread, many times a second, when its scripts have done their work.
void __cdecl room_tick() {
  try {
    LiveMemory memory;
    const GameState game(memory);
    const bool clicks = game.controls() == Controls::CloseUp && game.in_control().value_or(false);
    const auto order = orders.take(clicks || game.usual_controls(), GetTickCount64());
    if (order && (order->action == Action::Click || order->action == Action::ClickLine) == clicks) {
      if (clicks) return click(game, *order);
      if (game.out_of_reach(*order)) return;
      // As the game's own keys do it: what Ben was about to do is forgotten.
      *reinterpret_cast<int32_t*>(LiveMemory::at(addr::kOrdersWaiting)) = 0;
      if (const auto place = game.clicked_place(order->object)) {
        auto* vars = *reinterpret_cast<int16_t**>(LiveMemory::at(addr::kVarsPointer));
        vars[addr::kClickedX] = static_cast<int16_t>(place->first), vars[addr::kClickedX + 1] = static_cast<int16_t>(place->second);
      }
      reinterpret_cast<void(__cdecl*)(int, int, int)>(LiveMemory::at(addr::kGiveOrder))((int)order->action, number_for_game(order->object), number_for_game(order->second));
    }
    static DWORD last = 0;
    if (GetTickCount() - last >= 50) {
      last = GetTickCount();
      auto now = look_around(game);
      std::scoped_lock hold(lock);
      latest = std::move(now);
      latest_time = GetTickCount64();
    }
#ifdef FTA_PROBE
    probe_room();
#endif
  } catch (...) {  // the game must go on
  }
}

__declspec(naked) void build_choices() {
  __asm {
    pushad
    call room_tick
    popad
    jmp dword ptr [real_build_choices]
  }
}

void* real_draw_panel;
void* volatile panel;

__declspec(naked) void draw_panel() {
  __asm {
    mov panel, ecx
    jmp dword ptr [real_draw_panel]
  }
}

// In the derby each press of Left or Right is one step, as the count of taps says. Everywhere else the game's own answer goes through.
TurnKeys turn_keys;
DWORD mod_thread = 0;  // the test build asks from there, which is no look of the game
int(__cdecl* real_key_held)(int);
int __cdecl key_held(int key) {
  const int held = real_key_held(key);
  const int code = static_cast<int16_t>(key);
  if ((code != addr::kKeyLeft && code != addr::kKeyRight) || GetCurrentThreadId() == mod_thread) return held;
  if (GameState(LiveMemory()).room() != addr::kArena) return held;
  return turn_keys.down(code == addr::kKeyRight, held != 0, GetTickCount64());
}

bool starts_with(uint32_t va, std::initializer_list<uint8_t> expected) {
  uint8_t found[16]{};
  if (LiveMemory().read(va, found, expected.size()) && std::equal(expected.begin(), expected.end(), found)) return true;
  log_line(std::format("the code at {:x} is not what was expected", va));
  return false;
}
}  // namespace

bool can_highlight() { return highlight_found; }

bool install_hooks() {
  highlight_found = starts_with(addr::kHighlightControl, {0x55, 0x8b, 0xec, 0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x14});
  if (!starts_with(addr::kSpeakLine, {0x56, 0x8b, 0x35}) ||
      !starts_with(addr::kLoadSpeechTable, {0x55, 0x8b, 0xec, 0x81, 0xec, 0x0c, 0x01, 0x00, 0x00}) ||
      !starts_with(addr::kMenuUpdate, {0x8b, 0x81, 0xa0, 0x00, 0x00, 0x00}) ||
      !starts_with(addr::kOpenCredits, {0x56, 0x8b, 0xf1, 0x6a, 0x01, 0x8b, 0x06}) ||
      !starts_with(addr::kBuildChoices, {0x55, 0x8b, 0xec, 0x81, 0xec, 0x28, 0x02, 0x00, 0x00}) ||
      !starts_with(addr::kGiveOrder, {0x55, 0x8b, 0xec, 0x8b, 0x55, 0x0c, 0x56, 0x8b, 0x75, 0x10}) ||
      !starts_with(addr::kRunScript, {0x55, 0x8b, 0xec, 0x51, 0x56, 0x8b, 0x75, 0x08, 0x85, 0xf6}) ||
      !starts_with(addr::kFilmLine, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x68, 0xa1}) ||
      !starts_with(addr::kRidePart, {0x55, 0x8b, 0xec, 0x80, 0x3d}) ||
      !starts_with(addr::kShowIcon, {0x55, 0x8b, 0xec, 0x81, 0xec, 0x14, 0x01, 0x00, 0x00}) ||
      !starts_with(addr::kMouseState, {0x55, 0x8b, 0xec, 0x8b, 0x45, 0x08, 0xff, 0x75, 0x14}) ||
      !starts_with(addr::kMineRoadCue, {0x55, 0x8b, 0xec, 0x8b, 0x4d, 0x18, 0x53}) ||
      !starts_with(addr::kDrawText, {0x55, 0x8b, 0xec, 0x53, 0x8b, 0x5d, 0x20, 0x56}) ||
      !starts_with(addr::kKeyHeld, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x1c, 0x56, 0x0f, 0xbf, 0x75, 0x08}) ||
      !starts_with(addr::kDrawPanel, {0x55, 0x8b, 0xec, 0x81, 0xec, 0x84, 0x00, 0x00, 0x00}))
    return false;
  mod_thread = GetCurrentThreadId();
  MH_Initialize();
  const struct {
    uint32_t target;
    void* ours;
    void** real;
  } hooks[] = {{addr::kSpeakLine, speak_line, reinterpret_cast<void**>(&real_speak_line)},
               {addr::kLoadSpeechTable, load_table, &real_load_table},
               {addr::kMenuUpdate, menu_update, &real_menu_update},
               {addr::kOpenCredits, open_credits, &real_open_credits},
               {addr::kBuildChoices, build_choices, &real_build_choices},
               {addr::kFilmLine, film_line, reinterpret_cast<void**>(&real_film_line)},
               {addr::kRidePart, ride_part, reinterpret_cast<void**>(&real_ride_part)},
               {addr::kPlayFilm, play_film, reinterpret_cast<void**>(&real_play_film)},
               {addr::kShowIcon, show_icon, reinterpret_cast<void**>(&real_show_icon)},
               {addr::kMouseState, mouse_state, reinterpret_cast<void**>(&real_mouse_state)},
               {addr::kMineRoadCue, mine_road_cue, reinterpret_cast<void**>(&real_mine_road_cue)},
               {addr::kDrawText, draw_text, reinterpret_cast<void**>(&real_draw_text)},
               {addr::kKeyHeld, key_held, reinterpret_cast<void**>(&real_key_held)},
               {addr::kDrawPanel, draw_panel, &real_draw_panel}};
  bool ok = true;
  for (const auto& h : hooks)
    ok = ok && MH_CreateHook(LiveMemory::at(h.target), h.ours, h.real) == MH_OK && MH_QueueEnableHook(LiveMemory::at(h.target)) == MH_OK;
  if (ok && MH_ApplyQueued() == MH_OK) return true;
  for (const auto& h : hooks) MH_RemoveHook(LiveMemory::at(h.target));
  log_line("the hooks could not be installed");
  return false;
}

void turn_key_pressed(bool right) { turn_keys.pressed(right, GetTickCount64()); }

std::vector<uint32_t> opened_menus() {
  std::scoped_lock hold(lock);
  return menus;
}

void press_right_button() { right_button_until = GetTickCount64() + 150; }

RideSigns take_ride_signs() {
  constexpr uint64_t kStillThere = 300;
  const uint64_t now = GetTickCount64();
  std::scoped_lock hold(lock);
  RideSigns signs;
  signs.films.swap(films_started);
  static std::set<int> logged;
  for (const auto& [icon, seen] : icons_seen)
    if (now - seen > kStillThere && logged.erase(icon)) log_line(std::format("sign {} gone, last {} ms ago", icon, now - seen));
    else if (now - seen <= kStillThere) logged.insert(icon);
  for (const auto& [icon, seen] : icons_seen)
    if (now - seen <= kStillThere) signs.icons.insert(icon == kCaveIcon ? 6 : icon), signs.cave |= icon == kCaveIcon;
  if (edges && now - edges_seen <= kStillThere) signs.edges = edges;
  return signs;
}

std::vector<FilmNews> take_film_news() {
  std::scoped_lock hold(lock);
  return std::exchange(film_news, {});
}

bool credits_ended() {
  std::scoped_lock hold(lock);
  return credits.ended();
}

std::optional<std::string> take_credits(bool wanted, Letters letters) {
  std::scoped_lock hold(lock);
  credits.letters(letters);
  if (!wanted) credits.stop();
  return credits.take(GetTickCount64());
}

LineBox::Taken take_spoken_lines() { return lines.take(); }
void spoken_line_skipped(bool scene) { lines.skip(scene); }

std::optional<Lang> current_language() {
  const auto object = reinterpret_cast<uint32_t>(localization);
  uint32_t kind = 0, lang = 0;
  if (!object || !LiveMemory().read_pointer(object, &kind, 4) || kind != reinterpret_cast<uint32_t>(localization_kind) ||
      !LiveMemory().read_pointer(object + addr::kLanguageField, &lang, 4) || lang > (uint32_t)Lang::Pt)
    return std::nullopt;
  return static_cast<Lang>(lang);
}

RoomNow room_now() {
  std::scoped_lock hold(lock);
  RoomNow now = latest;
  // The game stops asking during a film: nobody has the controls then.
  if (GetTickCount64() - latest_time > 500) now.usual_controls = now.in_control = now.choosing = false;
  return now;
}

void give_order(const Order& order) { orders.give(order, GetTickCount64()); }

uint32_t choice_panel() { return reinterpret_cast<uint32_t>(panel); }
