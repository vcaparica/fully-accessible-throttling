#include "core/choice_speech.h"

std::optional<ChoiceNews> ChoiceSpeech::update(const std::optional<Choices>& shown, bool can_choose, const ModText& own, int64_t now) {
  constexpr int64_t kSilentMs = 1500;
  constexpr int64_t kSettleMs = 100;  // the lines of before can still be there for a moment
  if (!shown) {
    said_ = seen_ = {};
    since_ = now;
    waited_ = true;
    return {};
  }
  if (!can_choose || shown->lines != seen_.lines) since_ = now;
  seen_ = *shown;
  if (!can_choose) {
    waited_ = true;
    return {};
  }
  const std::string line = shown->highlighted ? shown->lines[*shown->highlighted] : "";
  const bool same = shown->lines == said_.lines;
  if (same && !waited_) {
    if (shown->highlighted == said_.highlighted) return {};
    said_ = *shown;
    return line.empty() ? std::nullopt : std::optional(ChoiceNews{line, false});
  }
  if (shown->lines.empty()) {
    if (now - since_ < kSilentMs || told_) return {};
    told_ = true;
    return ChoiceNews{own.get("choices.silent"), true};
  }
  if (now - since_ < kSettleMs) return {};
  told_ = false;
  waited_ = false;
  said_ = *shown;
  if (same) return line.empty() ? std::nullopt : std::optional(ChoiceNews{line, true});
  const size_t count = shown->lines.size();
  const std::string much = count == 1 ? own.get("choices.one") : own.get("choices.count", {std::to_string(count)});
  return ChoiceNews{line.empty() ? much : much + ". " + line, true};
}
