#include "core/key_box.h"

#include <algorithm>
#include <utility>

namespace {
std::optional<Key> meaning(int code) {
  for (int first : {int('1'), 0x61})  // the number pad has its own codes
    if (code >= first && code < first + 9) return Key(int(Key::One) + code - first);
  switch (code) {
    case 0x25: return Key::Left;
    case 0x26: return Key::Up;
    case 0x27: return Key::Right;
    case 0x28: return Key::Down;
    case 0x0D: return Key::Enter;
    case 0x1B: return Key::Escape;
    case 'E': return Key::Look;  // the letters of 1995
    case 'T': return Key::Mouth;
    case 'K': return Key::Kick;
    case 'P': return Key::Hands;
    case 'W': return Key::Walk;
    case 'I': return Key::Carried;
    case 'D': return Key::Describe;
  }
  return {};
}
}  // namespace

void KeyBox::keep(bool ours, bool escape_too, bool digits_too, bool steps_too) {
  std::scoped_lock hold(lock_);
  ours_ = ours;
  escape_ = ours && escape_too;
  digits_ = ours && digits_too;
  steps_ = ours && steps_too;
  if (!ours) pressed_.clear();
}

bool KeyBox::down(int code, bool repeated, bool with_control, bool with_shift) {
  std::scoped_lock hold(lock_);
  const bool held = std::ranges::find(held_, code) != held_.end();
  auto key = meaning(code);
  if (key && *key <= Key::Down && with_shift && steps_) key = Key(int(Key::StepLeft) + int(*key));
  const bool wanted = key && ours_ && (*key != Key::Escape || escape_) && (*key < Key::One || *key > Key::Nine || digits_) && !with_control;
  last_kept_ = repeated ? held : wanted;
  if (code == 0xBE) skip_ = Skip::Line;  // the period
  if (code == 0x08) skip_ = Skip::Scene;  // Backspace
  if (!repeated) {
    std::erase(held_, code);
    if (wanted) held_.push_back(code);
  }
  if (last_kept_ && wanted && (!repeated || *key <= Key::Down)) pressed_.push_back(*key);
  return last_kept_;
}

bool KeyBox::up(int code) {
  std::scoped_lock hold(lock_);
  return std::erase(held_, code) > 0;
}

bool KeyBox::character() const {
  std::scoped_lock hold(lock_);
  return last_kept_;
}

std::vector<Key> KeyBox::take() {
  std::scoped_lock hold(lock_);
  return std::exchange(pressed_, {});
}

Skip KeyBox::take_skip() {
  std::scoped_lock hold(lock_);
  return std::exchange(skip_, Skip::None);
}
