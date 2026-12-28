#include "core/speech_queue.h"

#include <algorithm>

namespace {
constexpr int64_t kShortestMs = 600, kEventLifeMs = 3000, kShoutLifeMs = 1500, kCreditsLifeMs = 15'000, kRepeatMs = 300, kRetryMs = 2000, kSlowVoiceMs = 3000;

bool is_dialogue(Priority p) { return p == Priority::Dialogue || p == Priority::Shout; }
}

void SpeechQueue::push(Priority priority, std::string text, int64_t now, std::string_view kind) {
  if (text.empty()) return;
  if (priority == Priority::Credits && !dialogue_) return;
  if (is_dialogue(priority)) {
    if (!dialogue_) return;
    if (text == last_dialogue_ && now - last_dialogue_time_ < kRepeatMs) return;
    last_dialogue_ = text;
    last_dialogue_time_ = now;
  }
  // A warning, a menu item and the place are about this moment, so a newer one replaces it.
  if (priority >= Priority::Menu || priority == Priority::Place) std::erase_if(waiting_, [&](const Item& i) { return i.priority == priority; });
  if (priority == Priority::Menu) std::erase_if(waiting_, [](const Item& i) { return i.priority <= Priority::Scene; });
  if (!kind.empty()) std::erase_if(waiting_, [&](const Item& i) { return i.priority == priority && i.kind == kind; });
  waiting_.push_back({priority, std::move(text), now, std::string(kind)});
}

std::optional<Output> SpeechQueue::next(int64_t now) {
  std::erase_if(waiting_, [&](const Item& i) {
    return ((i.priority == Priority::Event || i.priority == Priority::Scene) && now - i.time > kEventLifeMs) || (i.priority == Priority::Shout && now - i.time > kShoutLifeMs) ||
           (i.priority == Priority::Credits && now - i.time > kCreditsLifeMs) || (i.fades_at && now > i.fades_at);
  });
  auto best = std::ranges::max_element(waiting_, {}, &Item::priority);  // the first of equals is the oldest
  if (best == waiting_.end()) return std::nullopt;
  const bool gives_way = speaking_ == Priority::Shout || speaking_ == Priority::Credits;
  const bool speaking = now < busy_until_, busy = speaking && !cut_ && !(gives_way && best->priority > speaking_);
  if (busy && (best->priority < Priority::Menu || best->priority < speaking_)) return std::nullopt;
  // A voice may be slower than the estimate, and a menu must answer at once.
  const bool interrupt = speaking || (best->priority == Priority::Menu && speaking_ != Priority::Warning);
  Output out{std::move(best->text), interrupt, best->priority};
  speaking_ = out.priority;
  cut_ = false;
  waiting_.erase(best);
  const auto letters = std::ranges::count_if(out.text, [](char c) { return (c & 0xC0) != 0x80; });
  busy_until_ = now + std::max<int64_t>(letters * ms_per_character_, kShortestMs);
  return out;
}

void SpeechQueue::clear() {
  waiting_.clear();
  busy_until_ = 0;
}

void SpeechQueue::set_dialogue(bool on) {
  dialogue_ = on;
  if (!on) std::erase_if(waiting_, [](const Item& i) { return is_dialogue(i.priority) || i.priority == Priority::Credits; });
}

std::optional<Output> Speaker::tick(int64_t now) {
  auto out = queue.next(now);
  if (unspoken_) {
    if (out) {
      unspoken_ = std::move(out);
      queue.clear();
    }
    if (now < retry_at_) return std::nullopt;
    out = std::move(unspoken_);
    unspoken_.reset();
  }
  if (!out || backend_.speak(out->text, out->interrupt)) return out;
  unspoken_ = std::move(out);
  queue.clear();
  retry_at_ = now + kRetryMs;
  return std::nullopt;
}

void SpeechQueue::moved(int64_t now) {
  std::erase_if(waiting_, [](const Item& i) { return i.priority == Priority::Place || i.priority == Priority::Description; });
  for (Item& i : waiting_)
    if (i.priority == Priority::Change) i.fades_at = now + kEventLifeMs;
}

void Speaker::cut(Priority kind, int64_t now) {
  if (queue.cut(kind, now)) backend_.silence();
}

bool SpeechQueue::cut(Priority kind, int64_t now) {
  std::erase_if(waiting_, [&](const Item& i) { return i.priority == kind; });
  if (speaking_ != kind || cut_) return false;
  cut_ = true;
  return now < busy_until_ + kSlowVoiceMs;
}
