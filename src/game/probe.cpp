#include "game/probe.h"

#ifdef FTA_PROBE
#include <windows.h>

#include <GL/gl.h>

#include <atomic>
#include <cstdio>
#include <format>
#include <fstream>
#include <map>
#include <vector>

#include "MinHook.h"
#include "core/log.h"
#include "game/addresses.h"
#include "game/game_state.h"
#include "game/hooks.h"
#include "game/live_memory.h"

namespace {
std::filesystem::path out;
int enter_room = 0, from_room = 0;  // goto.txt: "from to", for scenes with no start number
struct Placed {
  double at;  // seconds since the arena was first there
  int car, x, y, heading;
};
std::vector<Placed> places;  // place.txt; the orange car is stalled as well
std::atomic<int> next_shot{0};
std::atomic<bool> want_shot{false};  // the road shows something new
int wanted_rider = -1;   // rider.txt: 0 to 8
int extra = 0;           // extra.txt: 1 all weapons in hand, 2 the opponent is almost beaten, 4 goes straight to a fight, 8 Ben can be hurt, 16 Ben stays on the road, added up

void changed(const std::string& name, const std::string& value) {
  static std::map<std::string, std::string> seen;
  auto& old = seen[name];
  if (old == value) return;
  old = value;
  log_line(name + " " + value);
}

void menu_read_all();
extern WNDPROC real_window;
LRESULT CALLBACK window(HWND, UINT, WPARAM, LPARAM);
BOOL(WINAPI* real_swap)(HDC);

void save_picture(HDC dc, int n) {
  RECT r;
  GetClientRect(WindowFromDC(dc), &r);
  const int w = r.right, h = r.bottom, w2 = w / 2, h2 = h / 2, stride = (w2 * 3 + 3) & ~3;
  if (w <= 0 || h <= 0) return;
  using ReadPixels = void(WINAPI*)(int, int, int, int, unsigned, unsigned, void*);
  static auto read = reinterpret_cast<ReadPixels>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), "glReadPixels"));
  std::vector<uint8_t> px(w * h * 4), half(stride * h2);
  read(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  for (int y = 0; y < h2; y++)
    for (int x = 0; x < w2; x++)
      for (int c = 0; c < 3; c++) half[y * stride + x * 3 + c] = px[(y * 2 * w + x * 2) * 4 + 2 - c];
  BITMAPFILEHEADER fh{0x4d42, DWORD(54 + half.size()), 0, 0, 54};
  BITMAPINFOHEADER ih{40, w2, h2, 1, 24};
  std::ofstream f(out / std::format("shot_{:03}.bmp", n), std::ios::binary);
  f.write(reinterpret_cast<char*>(&fh), 14).write(reinterpret_cast<char*>(&ih), 40);
  f.write(reinterpret_cast<char*>(half.data()), half.size());
}

// What the game was doing when it fell: registers, and every return address left on the stack.
LONG CALLBACK fallen(EXCEPTION_POINTERS* e) {
  if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
  static int times = 0;
  if (times++ > 2) return EXCEPTION_CONTINUE_SEARCH;
  const auto& c = *e->ContextRecord;
  const auto base = reinterpret_cast<uint32_t>(LiveMemory::at(0x400000));
  std::string words;
  const auto* stack = reinterpret_cast<const uint32_t*>(c.Esp);
  for (int i = 0; i < 90 && !IsBadReadPtr(stack + i, 4); i++) {
    const uint32_t v = stack[i], there = v - base + 0x400000;
    words += there > 0x401000 && there < 0x900000 ? std::format(" [{:x}]", there) : std::format(" {:x}", v);
  }
  log_line(std::format("probe: fell at {:x} eax {:x} ebx {:x} ecx {:x} edx {:x} esi {:x} edi {:x}; stack{}", uint32_t(c.Eip) - base + 0x400000, c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, words));
  return EXCEPTION_CONTINUE_SEARCH;
}

void(__cdecl* real_load_room)(int, int, int);

void __cdecl load_room(int room, int actor, int object) {
  if (enter_room && room == from_room) {
    room = std::exchange(enter_room, 0);
    log_line(std::format("probe: room {} instead", room));
    // Flag 95 off puts Ben in the crane's cabin instead of on the ground.
    if (room == 28) (*reinterpret_cast<uint8_t**>(LiveMemory::at(addr::kFlagsPointer)))[95 / 8] &= ~(1 << (95 % 8));
  }
  real_load_room(room, actor, object);
}

// Who turns up on the road.
int(__cdecl* real_choose_rider)();
int __cdecl choose_rider() {
  const int own = real_choose_rider();
  if (wanted_rider < 0) return own;
  log_line(std::format("probe: rider {} instead of {}", wanted_rider, own));
  *reinterpret_cast<int*>(LiveMemory::at(0xa61fe0)) = *reinterpret_cast<int*>(LiveMemory::at(0xa61fe4)) = wanted_rider;
  return wanted_rider;
}

BOOL WINAPI swap(HDC dc) {
  if (!real_window) real_window = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(WindowFromDC(dc), GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(window)));
  static DWORD last = 0;
  const DWORD now = GetTickCount();
  if (now - last > 1000 || (want_shot && now - last > 180)) {
    last = now;
    want_shot = false;
    const int n = next_shot++;
    if (n < 9000) {
      save_picture(dc, n);
      std::string cars;
      for (int i : {1, 3, 5, 6, 7})
        cars += std::format(" {}={},{}", i, *reinterpret_cast<int16_t*>(LiveMemory::at(addr::kActorX + 2 * i)),
                            *reinterpret_cast<int16_t*>(LiveMemory::at(addr::kActorY + 2 * i)));
      log_line(std::format("shot {}{}", n, cars));
    }
  }
  static DWORD read = 0;
  if (now - read > 60) read = now, menu_read_all();
  const int room = *reinterpret_cast<int*>(LiveMemory::at(addr::kRoom));
  static DWORD derby = 0;
  if (room == 142) {
    if (!derby) derby = now;
    LiveMemory m;
    GameState g(m);
    while (!places.empty() && now - derby >= places.front().at * 1000 && g.var(467).value_or(0) > 0) {
      const Placed p = places.front();
      places.erase(places.begin());
      *reinterpret_cast<int16_t*>(LiveMemory::at(addr::kActorX + 2 * p.car)) = int16_t(p.x);
      *reinterpret_cast<int16_t*>(LiveMemory::at(addr::kActorY + 2 * p.car)) = int16_t(p.y);
      auto dir = *reinterpret_cast<uint32_t**>(LiveMemory::at(addr::kTableDirectory));
      reinterpret_cast<int16_t*>(dir[*g.var(467)] + 20)[p.car] = int16_t(p.heading);
      reinterpret_cast<int16_t*>(dir[*g.var(469)] + 20)[p.car] = 0;
      if (p.car == 6)
        for (int flag : {253, 258}) (*reinterpret_cast<uint8_t**>(LiveMemory::at(addr::kFlagsPointer)))[flag / 8] |= 1 << (flag % 8);
      log_line(std::format("probe: car {} placed", p.car));
    }
  }
  return real_swap(dc);
}

std::string text(std::optional<int> v) { return v ? std::to_string(*v) : "?"; }


// Menus: the whole tree of controls when a menu appears or a text in it changes, and the highlighted one.

std::string control_text(const LiveMemory& m, uint32_t control) {
  uint32_t chars = 0;
  if (!m.read_pointer(control + addr::kControlText, &chars, 4) || !chars) return "";
  std::string t;
  for (char c; t.size() < 60 && m.read_pointer(chars + (uint32_t)t.size(), &c, 1) && c;) {
    if ((uint8_t)c < 32 && c != 10 && c != 13) return "";
    t += c < 32 && c >= 0 ? '/' : c;
  }
  return t;
}

void walk(const LiveMemory& m, uint32_t control, std::string path, const std::vector<uint32_t>& fields, std::string& tree, std::string& hot, int depth) {
  uint32_t head[0x20]{};
  if (depth > 9 || tree.size() > 30000 || !m.read_pointer(control, head, sizeof head)) return;
  uint8_t shown = 0, high = 0, enabled = 0;
  m.read_pointer(control + addr::kControlShown, &shown, 1);
  m.read_pointer(control + addr::kControlHighlighted, &high, 1);
  m.read_pointer(control + 0x8d, &enabled, 1);
  const uint32_t kind = head[0] - (uint32_t)(LiveMemory::at(0x400000) - (uint8_t*)nullptr) + 0x400000;
  const bool button = kind == 0x918fb4 || kind == 0x9ae084 || kind == 0x91af8c || kind == 0x91b0a4;
  std::string field;
  for (size_t i = 0; i < fields.size(); i++) if (fields[i] == control) field += std::format(" +{:x}", i * 4);
  const std::string line = std::format("{} {:x}{}{}{}{} \"{}\"", path, kind, field, shown ? "" : " hidden", button && !enabled ? " off" : "", high == 1 ? " HOT" : "", control_text(m, control));
  tree += "\n    " + line;
  if (kind == 0x9ae104) {
    float v[0x60 / 4]{};
    m.read_pointer(control + 0xe8, v, sizeof v);
    for (float x : v) tree += std::format(" {:.3g}", x);
  }
  if (high == 1) hot += " [" + line + "]";
  const uint32_t first = head[addr::kControlFirstChild / 4];
  int n = 0;
  for (uint32_t c = first; c && n < 200; n++) {
    walk(m, c, path + "." + std::to_string(n), fields, tree, hot, depth + 1);
    if (!m.read_pointer(c + addr::kControlNext, &c, 4) || c == first) break;
  }
}

void menu_read(uint32_t menu) {
  LiveMemory m;
  uint32_t kind = 0, root = 0;
  if (!m.read_pointer(menu, &kind, 4)) return;
  m.read_pointer(menu + addr::kMenuRoot, &root, 4);
  kind = kind - (uint32_t)(LiveMemory::at(0x400000) - (uint8_t*)nullptr) + 0x400000;
  if (kind < 0x91a000 || kind > 0x91c000) return;
  if (kind == addr::kSaveLoadMenu) changed("save mode", std::to_string(*reinterpret_cast<uint32_t*>(menu + addr::kSaveLoadMode)));
  std::vector<uint32_t> fields(0x700 / 4);
  for (size_t i = 0; i < fields.size(); i++) m.read_pointer(menu + (uint32_t)i * 4, &fields[i], 4);
  std::string tree, hot;
  walk(m, root, "0", fields, tree, hot, 0);
  // Which small numbers of the menu itself change, to find the ones that say it is in use.
  static std::map<uint32_t, std::vector<uint32_t>> before;
  auto& b = before[menu];
  std::string moved;
  if (b.size()) for (size_t i = 1; i < (kind == addr::kJukeboxMenu ? 0x6c0u : 0x180u) / 4; i++) if (b[i] != fields[i]) moved += std::format(" +{:x}:{:x}>{:x}", i * 4, b[i], fields[i]);
  b = fields;
  if (moved.size() && moved.size() < 400) log_line(std::format("menu {:x} fields{}", kind, moved));
  std::string plain = tree;
  for (size_t at; (at = plain.find(" HOT")) != std::string::npos;) plain.erase(at, 4);
  static std::map<std::string, std::string> seen;
  const std::string name = std::format("menu {:x}", kind);
  if (seen[name] != plain) {
    seen[name] = plain;
    log_line(name + " tree" + tree);
  }
  changed(name + " hot", hot);
  static uint32_t d8 = 0;
  if (kind == 0x91ab0c && d8 != fields[0xd8 / 4] + 1) log_line(std::format("main menu d8 = {}", fields[0xd8 / 4])), d8 = fields[0xd8 / 4] + 1;
}

// The room as the game publishes it, on the game's own thread, and orders given from there.

struct TestOrder {
  double at;
  int action, object, second;
};
std::vector<TestOrder> orders;  // order.txt: "seconds action object second", counted from the first room

std::string plain_text(const uint8_t* from, size_t longest) {
  std::string t;
  for (size_t i = 0; i < longest && from[i]; i++) t += from[i] < 32 || from[i] > 126 ? '?' : char(from[i]);
  return t;
}

struct Verb {
  int number, x, y, width, height, active;
};
std::vector<Verb> choices_on_screen() {
  std::vector<Verb> all;
  const auto count = *reinterpret_cast<uint32_t*>(LiveMemory::at(addr::kVerbCount));
  const auto* v = *reinterpret_cast<uint8_t**>(LiveMemory::at(addr::kVerbs));
  for (uint32_t i = 0; i < count; i++, v += addr::kVerbSize) {
    auto at = [&](uint32_t field) { return *reinterpret_cast<const int*>(v + field); };
    if (at(0) >= 120 && at(0) <= 128 && v[addr::kVerbActive] == 1) all.push_back({at(0), at(addr::kVerbX), at(addr::kVerbY), at(addr::kVerbWidth), at(addr::kVerbHeight), v[addr::kVerbActive]});
  }
  return all;
}

// As a click there would: the script looks for what is at variables 3 and 4 of the pointer.
void click_at(int x, int y, int area) {
  auto* vars = *reinterpret_cast<int16_t**>(LiveMemory::at(addr::kVarsPointer));
  const int16_t old[] = {vars[1], vars[2], vars[3], vars[4]};
  vars[1] = vars[3] = int16_t(x), vars[2] = vars[4] = int16_t(y);
  int16_t args[16]{int16_t(area), 0, 1, 0};
  reinterpret_cast<void(__cdecl*)(int, int, int, int16_t*)>(LiveMemory::at(addr::kRunScript))(vars[55], 0, 0, args);
  for (int i = 0; i < 4; i++) vars[i + 1] = old[i];
}

void __cdecl room_seen() {
  LiveMemory m;
  GameState g(m);
  static const bool said = (log_line(std::format("probe: choices on thread {}", GetCurrentThreadId())), true);
  (void)said;
  const int room = g.room().value_or(0);
  static DWORD first = 0;
  const DWORD now = GetTickCount();
  if (!first && room) first = now;
  if (!first) return;
  if (!orders.empty() && now - first >= orders[0].at * 1000) {
    const TestOrder o = orders[0];
    orders.erase(orders.begin());
    *reinterpret_cast<uint8_t*>(LiveMemory::at(addr::kOrdersWaiting)) = 0;
    log_line(std::format("probe: order {} {} {}", o.action, o.object, o.second));
    if (o.action == 1000) {  // the choice with this place in the list
      const auto on = choices_on_screen();
      if (o.object < (int)on.size()) click_at(on[o.object].x + 2, on[o.object].y + 2, 1);
    } else if (o.action == 1001) {
      click_at(o.object, o.second, 2);
    } else {
      give_order(Order{(Action)o.action, o.object, o.second});
    }
  }
  static DWORD open_road = 0;
  if (*reinterpret_cast<int*>(LiveMemory::at(addr::kRoadScene)) == 4 && room == 13 && (extra & 4)) {
    if (!open_road) open_road = now;
    if (now - open_road > 1500) {  // straight to a fight on the Mine Road
      extra &= ~4;
      const int who = choose_rider();
      *reinterpret_cast<int*>(LiveMemory::at(0xa61cf8)) = *reinterpret_cast<int*>(LiveMemory::at(0xa61e1c + 56 * who));
      reinterpret_cast<int(__cdecl*)(int, void*, const char*, int, int, int, int)>(LiveMemory::at(addr::kRidePart))(13, *reinterpret_cast<void**>(LiveMemory::at(0xb0a098)), "data\\minefite.san", 64, 0, *reinterpret_cast<uint16_t*>(LiveMemory::at(0xb0a064)), 1300);
    }
  }
  static DWORD last = 0;
  if (now - last < 100) return;
  last = now;
  uint32_t fresh = 0, shot = 0, list = 0, count = 0;
  m.read(addr::kSnapshotFresh, &fresh, 4);
  m.read(fresh ? addr::kSnapshotNew : addr::kSnapshotOld, &shot, 4);
  if (!shot) return;
  m.read_pointer(shot + addr::kHotspots, &list, 4);
  m.read_pointer(shot + addr::kHotspotCount, &count, 4);
  std::string all;
  for (uint32_t i = 0; i < count && i < 100; i++) {
    uint8_t h[addr::kHotspotSize];
    if (!m.read_pointer(list + i * addr::kHotspotSize, h, sizeof h)) break;
    auto w = [&](int at) { return *reinterpret_cast<int16_t*>(h + at); };
    all += std::format("\n    {} {} [{} {} {} {}] state {} bytes {} {} {} touch {} exit {} \"{}\"", w(0), w(2), w(6), w(8), w(10), w(12), h[14], h[15], h[16], h[17],
                       h[0x13], g.has_class(w(0), 28).value_or(false), plain_text(h + 0x14, 0x100));
  }
  changed("hotspots", std::format("{}{}", count, all));
  m.read_pointer(shot + addr::kChoices, &list, 4);
  m.read_pointer(shot + addr::kChoiceCount, &count, 4);
  all.clear();
  for (uint32_t i = 0; i < count && i < 12; i++) {
    uint8_t h[addr::kChoiceSize];
    if (!m.read_pointer(list + i * addr::kChoiceSize, h, sizeof h)) break;
    all += "\n    \"" + plain_text(h, 0x100) + "\"";
    for (size_t b = 0x100; b < sizeof h; b++) all += std::format(" {:02x}", h[b]);
  }
  changed("choices", std::format("{}{}", count, all));
  if (const auto p = choice_panel()) {
    uint32_t lines = 0, n = 0;
    m.read_pointer(p + addr::kPanelLines, &lines, 4);
    m.read_pointer(p + addr::kPanelLineCount, &n, 4);
    std::string shown;
    for (uint32_t i = 0; i < n && i < 12; i++) {
      uint32_t c = 0;
      uint8_t flags[2]{};
      m.read_pointer(lines + 4 * i, &c, 4);
      m.read_pointer(c + addr::kControlHighlighted, flags, 2);
      shown += std::format("\n    {}{} \"{}\"", flags[0] ? "HOT " : "", flags[1] ? "shown" : "hidden", control_text(m, c));
    }
    changed("panel", std::format("{:x} {}{}", *reinterpret_cast<uint32_t*>(p) - m.moved_by(), n, shown));
  }
  std::string verbs;
  for (const auto& v : choices_on_screen()) verbs += std::format(" {}:{},{} {}x{}", v.number, v.x, v.y, v.width, v.height);
  changed("verbs", verbs);
  if (room == 169 || room == 170) {
    std::string bytes;
    uint32_t dir = 0;
    m.read(addr::kVerbWords, &dir, 4);
    for (uint32_t i = 0; i < 7; i++) {
      uint32_t at = 0;
      uint8_t b[48]{};
      m.read_pointer(dir + 4 * i, &at, 4);
      m.read_pointer(at, b, sizeof b);
      bytes += std::format("\n    {} {:x}:", i, at);
      for (uint8_t c : b) bytes += std::format(" {:02x}", c);
    }
    changed("verb words", bytes);
  }
  uint8_t control = 0;
  m.read_pointer(shot + addr::kInControl, &control, 1);
  changed("control", std::format("{} click {} arrow {} mode {}", control, text(g.var(55)), text(g.var(304)), text(g.var(314))));
  std::string people;
  for (int i = 1; i < addr::kActorCount; i++)
    if (auto a = g.actor(i); a && a->room == room)
      if (auto t = g.table(263, i); t && *t) people += std::format(" {}:{}", i, *t);
  changed("people", people);
  uint32_t length = 0, owners = 0;
  m.read(addr::kCarriedList, &list, 4);
  m.read(addr::kCarriedLength, &length, 4);
  m.read(addr::kOwners, &owners, 4);
  std::string carried;
  for (uint32_t i = 0; i < length && i < 200; i++) {
    uint16_t object = 0;
    uint8_t owner = 0;
    if (m.read_pointer(list + 2 * i, &object, 2) && object && m.read_pointer(owners + object, &owner, 1) && owner == 1) carried += std::format(" {}", object);
  }
  changed("carried", carried);
}

WNDPROC real_window;

LRESULT CALLBACK window(HWND w, UINT message, WPARAM a, LPARAM b) {
  if (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_CHAR || message == WM_SYSKEYDOWN) {
    log_line(std::format("probe: message {:x} key {:x} thread {}", message, a, GetCurrentThreadId()));
  }
  if (message == WM_INPUT) {
    static const bool said = (log_line("probe: the game asks for raw input"), true);
    (void)said;
  }
  return CallWindowProcW(real_window, w, message, a, b);
}

void menu_read_all() {
  for (uint32_t menu : opened_menus()) menu_read(menu);
}
}  // namespace

void probe_start(const std::filesystem::path& folder) {
  AddVectoredExceptionHandler(1, fallen);
  out = folder;
  std::ifstream(folder / "goto.txt") >> from_room >> enter_room;
  std::ifstream(folder / "rider.txt") >> wanted_rider;
  std::ifstream(folder / "extra.txt") >> extra;
  std::ifstream where(folder / "place.txt");
  for (Placed p; where >> p.at >> p.car >> p.x >> p.y >> p.heading;) places.push_back(p);
  std::ifstream file(folder / "order.txt");
  for (TestOrder o; file >> o.at >> o.action >> o.object >> o.second;) orders.push_back(o);
  MH_Initialize();
  void* target = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "SwapBuffers"));
  log_line(std::format("probe: swap hook {}", int(MH_CreateHook(target, swap, reinterpret_cast<void**>(&real_swap)))));
  MH_CreateHook(LiveMemory::at(0x6d7b40), load_room, reinterpret_cast<void**>(&real_load_room));
  MH_CreateHook(LiveMemory::at(0x6ecbe0), choose_rider, reinterpret_cast<void**>(&real_choose_rider));
  MH_EnableHook(MH_ALL_HOOKS);
}

void probe_picture() { want_shot = true; }

void probe_room() { room_seen(); }

void probe_tick(const GameState& g) {
  static DWORD last = 0;
  if (GetTickCount() - last < (g.fight() ? 20u : 100u)) return;
  last = GetTickCount();
  const int room = g.room().value_or(0);
  for (int i = 1; i < addr::kActorCount; i++) {
    auto a = g.actor(i);
    if (a && a->room == room && room) changed(std::format("actor {}", i), std::format("{} {}", a->x, a->y));
  }
  {
    auto held = reinterpret_cast<int(__cdecl*)(int)>(LiveMemory::at(0x52fbe0));
    std::string keys, table;
    for (int k : {328, 331, 333, 336, 27}) keys += held(k) ? " 1" : " 0";
    for (int k : {VK_UP, VK_LEFT, VK_RIGHT, VK_DOWN, VK_LBUTTON}) keys += GetAsyncKeyState(k) < 0 ? " down" : " -";
    changed("keys", keys);
    if (auto rows = *reinterpret_cast<uint32_t**>(LiveMemory::at(0xa6c0f4)))
      for (int i = 0; i < 0x30; i++) if (rows[i * 7]) table += std::format(" {:x}:{:x}/{:x}", rows[i * 7], rows[i * 7 + 3], rows[i * 7 + 4]);
    changed("key table", table);
  }
  if (room == 142) {
    for (int car : {1, 3, 5, 6, 7})
      if (auto a = g.actor(car)) changed(std::format("place {}", car), std::format("{} {}", a->x, a->y));
    changed("inside", std::format("next {} line {} crashed {} warned {}", text(g.var(481)), text(g.var(486)), g.flag(249).value_or(false), g.flag(250).value_or(false)));
    for (int car : {1, 3, 5, 6, 7})
      changed(std::format("car {}", car),
              std::format("heading {} moving {} speed {} stun {} air {} class19 {}", text(g.table(467, car)),
                          text(g.table(468, car)), text(g.table(469, car)), text(g.table(474, car)),
                          text(g.table(488, car)), g.has_class(car, 19).value_or(false)));
    changed("derby", std::format("jumper {} flags198 {} 253 {} 256 {} 258 {}", text(g.var(489)),
                                 g.flag(198).value_or(false), g.flag(253).value_or(false),
                                 g.flag(256).value_or(false), g.flag(258).value_or(false)));
  }
  if (room == 95) {  // for tests only: the shipped mod never writes where the mines are
    std::string rows;
    for (int r = 0; r < 12; r++) {
      rows += "\n    ";
      for (int c = 0; c < 25; c++) rows += text(g.table(447, c, r));
    }
    changed("field", rows);
    changed("field flags", std::format("195={} 196={} 200={} 302={} 316={}", g.flag(195).value_or(false), g.flag(196).value_or(false), g.flag(200).value_or(false), g.flag(302).value_or(false), g.flag(316).value_or(false)));
  }
  if (room == 61) changed("meters", std::format("{} {} {} {} stopped {} open {}", text(g.var(499)), text(g.var(500)), text(g.var(501)), text(g.var(502)), g.flag(192).value_or(false), g.flag(17).value_or(false)));
  if (room == 70 || room == 99 || room == 123 || room == 129 || room == 141 || room == 174 || room == 3) {
    std::string now = std::format("var234={}", text(g.var(234)));
    for (int f : {243, 245, 251, 252, 265, 274, 275, 279, 283}) now += std::format(" {}={}", f, int(g.flag(f).value_or(false)));
    now += std::format(" fan {} cane {}", g.has_class(372, 28).value_or(false), !g.has_class(378, 32).value_or(true));
    changed("ending", now);
  }
  if (room >= 48 && room <= 50) {
    static std::string seen;
    if (auto now = std::format("tied {} from {} flags 207={} 239={} 276={} 54={}", text(g.var(439)), text(g.var(438)), g.flag(207).value_or(false), g.flag(239).value_or(false), g.flag(276).value_or(false), g.flag(54).value_or(false)); now != seen)
      log_line("ramp " + (seen = now)), want_shot = true;
  }
  if (room == 28) {
    changed("mouse", std::format("{} {} room {} {} held {}", text(g.var(1)), text(g.var(2)), text(g.var(3)), text(g.var(4)), GetAsyncKeyState(VK_LBUTTON) < 0));
    std::string stacks;
    for (int t : {417, 418, 419, 420})
      for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
          if (auto v = g.table(t, c, r); v && *v) stacks += std::format(" {}:{},{}={}", t - 417, c, r, *v);
    static std::string crane_seen, stacks_seen;
    auto flags = [&] { std::string f; for (int i : {95, 99, 101, 102, 103, 277}) f += std::format(" {}={}", i, int(g.flag(i).value_or(false))); return f; }();
    if (auto now = std::format("column {} row {} height {} held {} meat {}{}", text(g.var(404)), text(g.var(405)), text(g.var(408)), text(g.var(409)), text(g.var(392)), flags); now != crane_seen)
      log_line("crane " + (crane_seen = now)), want_shot = true;
    if (stacks != stacks_seen) log_line("cars" + (stacks_seen = stacks)), want_shot = true;
    std::string cells;
    for (int c = 0; c < 7; c++)
      for (int r = 0; r < 5; r++)
        if (auto v = g.table(415, c, r); v && *v) cells += std::format(" {},{}={}/{}", c, r, *v, text(g.table(416, c, r)));
    changed("crane grid", cells);
    for (int a = 5; a < 32; a++)
      if (auto v = g.actor(a); v && v->room == 28)
        changed(std::format("costume {}", a), std::to_string(*reinterpret_cast<int16_t*>(LiveMemory::at(0xb13c60 + 2 * a))));
  }
  if (room == 13 && wanted_rider >= 0) {
    if (wanted_rider != 8) *reinterpret_cast<int*>(LiveMemory::at(0xa61fb0)) = 1;  // Father Torque counts as met
    if (!(extra & 8)) *reinterpret_cast<int*>(LiveMemory::at(addr::kFightBen)) = 0;  // and Ben takes no damage
  }
  if (room == 13 && (extra & 16)) {  // Ben stays on the road
    *reinterpret_cast<int*>(LiveMemory::at(addr::kFightBen)) = 0;
    const int scene = *reinterpret_cast<int*>(LiveMemory::at(addr::kRoadScene));
    if (scene == 1 || scene == 17) *reinterpret_cast<int*>(LiveMemory::at(0xa60cb4)) = 160;
  }
  if (room == 13) {
    auto at = [](uint32_t va) { return *reinterpret_cast<int*>(LiveMemory::at(va)); };
    if (extra & 1)
      for (int i = 0; i < 8; i++) *reinterpret_cast<int*>(LiveMemory::at(0xa60cf8 + 4 * i)) = 1;
    if (extra & 2)
      if (auto f = g.fight(); f && f->foe.damage < f->foe.max_damage - 2) *reinterpret_cast<int*>(LiveMemory::at(addr::kFightFoe)) = f->foe.max_damage - 2;
    auto look = [&](const char* name, const std::string& value) {
      static std::map<std::string, std::string> seen;
      if (seen[name] == value) return;
      seen[name] = value;
      log_line(std::string(name) + " " + value), want_shot = true;
    };
    look("foe acts", std::format("body {:x} hit {:x} arm {:x} head {:x}", at(0xa61d8c), at(0xa61da4), at(0xa61dbc), at(0xa61dd4)));
    look("ben acts", std::format("body {:x} hit {:x} arm {:x} head {:x}", at(0xa60d24), at(0xa60d3c), at(0xa60d54), at(0xa60d6c)));
    std::string has;
    for (int i = 0; i < 8; i++) has += std::format(" {}", at(0xa60cf8 + 4 * i));
    look("ben has", std::format("weapon {} of{} list {}", at(0xa60cf4), has, at(0xa609dc)));
    look("ways", std::format("{} {} {} number {} goggles {} scene61cf8 {}", at(0xaebbc0) & 0xffff, at(0xaebbc4) & 0xffff, at(0xaebbc8) & 0xffff, at(0xaebbac), at(0xaebbb8), at(0xa61cf8)));
    look("mark", std::format("{} bold {} near {}", *reinterpret_cast<int16_t*>(LiveMemory::at(0xaf15d0)), *reinterpret_cast<uint8_t*>(LiveMemory::at(0xaf194e)), at(0xaf1a08) / 100));
    look("off road", std::format("{} at {} hurt {}", *reinterpret_cast<int16_t*>(LiveMemory::at(0xaebbd8)), at(0xa60cb4) / 40 * 40, at(0xa60c98)));
    std::string bens;
    for (uint32_t v = 0xa60c98; v < 0xa60d20; v += 4) bens += std::format(" {:x}:{}", v & 0xff, at(v));
    changed("ben rest", bens);
    std::string rest;
    for (uint32_t v : {0xa61d10u, 0xa61d14u, 0xa61d18u, 0xa61d20u, 0xa61d24u, 0xa61d28u, 0xa61d2cu, 0xa61d30u, 0xa61d3cu, 0xa61d40u, 0xa61d44u, 0xa61d48u, 0xa61d4cu, 0xa61d54u}) rest += std::format(" {:x}:{}", v & 0xff, at(v));
    changed("foe rest", rest + std::format(" bold {}", *reinterpret_cast<uint8_t*>(LiveMemory::at(0xaf194e))));
    changed("road scene", std::to_string(*reinterpret_cast<int*>(LiveMemory::at(addr::kRoadScene))));
    changed("taunt", std::format("{} line {}", *reinterpret_cast<int*>(LiveMemory::at(addr::kTaunt)), *reinterpret_cast<int*>(LiveMemory::at(addr::kTaunt + 8))));
  }
  if (auto f = g.fight())
    changed("fight", std::format("rider {} at {} distance {} ben {}/{} weapon {} foe {}/{} weapon {} kick {}", f->rider, f->ben.x,
                                 f->foe.x - f->ben.x, f->ben.damage, f->ben.max_damage, f->ben.weapon, f->foe.damage,
                                 f->foe.max_damage, f->foe.weapon,
                                 *reinterpret_cast<int*>(LiveMemory::at(addr::kFightBen + 0x40))));
}
#endif
