#include "derby_scene.h"

#include <windows.h>

#include <format>
#include <utility>

#include "core/log.h"
#include "game/addresses.h"
#include "speech.h"

namespace {
constexpr uint64_t kAgainMs = 1000;  // D twice in a row: also how the arena looks
}

void DerbyScene::update(const GameState& state, bool menu_open, bool listening, int loudness) {
  const auto derby = state.derby();
  const int room = state.room().value_or(0);
  if (menu_open || (room != addr::kArena && room != addr::kInsideCar)) watch_.reset();  // another game may be loaded
  if (!menu_open) {
    std::string warning;  // what comes at one moment is one line
    bool of_the_car = false;
    for (const auto& n : watch_.update(derby, GetTickCount64(), listening && (GetAsyncKeyState(VK_UP) < 0 || GetAsyncKeyState(VK_DOWN) < 0))) {
      if (n.priority == Priority::Warning) warning += (warning.empty() ? "" : " ") + n.text, of_the_car |= n.kind == "car";
      else say(n.priority, n.text, n.kind);
    }
    if (!warning.empty()) say(Priority::Warning, warnings_.join(warning, of_the_car, GetTickCount64()));
  }
  for (int key : {'1', '2', '3', '4', '5', '6', 'D'}) {
    const bool down = GetAsyncKeyState(key) < 0, was = std::exchange(down_[key], down);
    if (!down || was || !derby || !listening) continue;
    say(Priority::Menu, key == 'D' ? watch_.place(*derby) : watch_.tell(key - '0', *derby));
    if (key != 'D') continue;
    const uint64_t now = GetTickCount64();
    if (now - std::exchange(place_told_, now) < kAgainMs) say(Priority::Description, rooms_.get(std::to_string(addr::kArena) + ".text"));
  }
  std::optional<Pulse> wood, metal;
  if (derby && listening) {
    const float volume = RideSounds::volume(loudness);
    wood = pulse(watch_.to_orange(*derby), kCarReach, volume), metal = pulse(watch_.to_ramp(*derby), kRampReach, volume);
  }
#ifdef FTA_PROBE
  // For a test player that gets nothing but what can be heard.
  static std::string heard;
  const auto told = [](const std::optional<Pulse>& p) { return p ? std::format("{:.2f} {:.2f} {:.1f} {} {}", p->left, p->right, p->pitch, p->gap_ms, p->twice ? 1 : 0) : "none"; };
  if (auto cue = "pulses " + told(wood) + " / " + told(metal); cue != heard) log_line(heard = cue);
#endif
  if (!sounds_.set_pulses(wood, metal) && !std::exchange(told_no_sound_, true)) say(Priority::Event, words_.get("derby.no_sound"));
}
