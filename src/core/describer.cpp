#include "core/describer.h"

#include <algorithm>
#include <charconv>

namespace {
constexpr int64_t kTooLateMs = 4000, kShortSceneMs = 2000, kShortestVoiceMs = 1000;
constexpr int64_t kBlinkMs = 200;  // loading a game starts the opening film and stops it at once
constexpr int kMsPerLetter = 65;
const std::string kNewGame = "film.introd_8";
}  // namespace

void Describer::event(const std::string& name, int64_t now) {
  const auto& all = scenes_.all();
  const bool seen = seen_.contains(name), film = name.starts_with("film.");
  if (film) waiting_.clear();  // it begins at once, and covers everything
  if (name.starts_with("room."))  // so does another place, but the first line of a short scene is still told
    std::erase_if(waiting_, [&](const Line& l) { return l.event.starts_with("room.") && !(l.first && now - l.began < kShortSceneMs); });
  const int64_t soonest = film ? now + kBlinkMs : now;
  if (const auto brief = all.find(name + ".short"); seen && brief != all.end()) return waiting_.push_back({name, brief->first, soonest, now, std::max(soonest, speaking_until_), film, true});
  for (auto i = all.lower_bound(name + "."); i != all.end() && i->first.starts_with(name + "."); ++i) {
    const std::string at = i->first.substr(name.size() + 1);
    if (film && name != kNewGame && seen_.contains(i->first)) continue;
    int ms = 0;
    if (const auto [end, error] = std::from_chars(at.data(), at.data() + at.size(), ms); error == std::errc() && end == at.data() + at.size())
      waiting_.push_back({name, i->first, std::max(now + ms, soonest), now, std::max(now + ms, speaking_until_), film, ms == 0});
  }
}

// Of a scene shorter than its first line, that line is still told.
void Describer::drop_ended(int64_t now, bool films_only) {
  std::erase_if(waiting_, [&](Line& l) {
    if (l.kept || (films_only && !l.film)) return false;
    l.kept = l.first && now - l.began < kShortSceneMs && now - l.began >= (l.film ? kBlinkMs : 0);
    return !l.kept;
  });
}

void Describer::film_over(int64_t now) { drop_ended(now, true); }
void Describer::voice(size_t letters, int64_t now) { speaking_until_ = now + std::max(static_cast<int64_t>(letters) * kMsPerLetter, kShortestVoiceMs); }
void Describer::skipped() { speaking_until_ = 0; }

void Describer::scene_skipped() {
  waiting_.clear();
  speaking_until_ = 0;
}

void Describer::reset() {
  waiting_.clear();
  seen_.clear();
  speaking_until_ = 0;
}

std::optional<std::string> Describer::update(int64_t now, bool free) {
  if (free) drop_ended(now, false);
  std::erase_if(waiting_, [&](const Line& l) { return now - l.heard > kTooLateMs; });
  if (now < speaking_until_) return std::nullopt;
  const auto next = std::ranges::min_element(waiting_, {}, &Line::due);
  if (next == waiting_.end() || next->due > now) return std::nullopt;
  last_ = next->key;
  if (next->event == kNewGame && next->first) seen_.clear();
  seen_.insert(next->event), seen_.insert(next->key);
  waiting_.erase(next);
  return last();
}
