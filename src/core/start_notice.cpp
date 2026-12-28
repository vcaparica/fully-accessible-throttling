#include "core/start_notice.h"

bool StartNotice::due(bool in_front, int64_t now) {
  constexpr int64_t kAfterMs[] = {2000, 10000};
  if (!in_front) {
    front_since_ = -1;
    return false;
  }
  if (front_since_ < 0) front_since_ = now;
  if (finished() || now - front_since_ < kAfterMs[said_]) return false;
  said_++;
  return true;
}

std::string greeting(const ModText& words, bool dialogue_on) {
  const std::string loaded = words.get("mod.loaded");
  return dialogue_on ? loaded : loaded + " " + words.get("speech.off");
}
