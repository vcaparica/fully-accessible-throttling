#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/mod_text.h"

// What Ben can say next, as the game shows it.
struct Choices {
  std::vector<std::string> lines;
  std::optional<size_t> highlighted;
  bool operator==(const Choices&) const = default;
};

struct ChoiceNews {
  std::string text;
  bool can_wait;  // for the end of what is being said; otherwise the player has just moved
};

class ChoiceSpeech {
 public:
  // shown: nothing when there is no conversation. can_choose: the game takes keys now.
  std::optional<ChoiceNews> update(const std::optional<Choices>& shown, bool can_choose, const ModText& own, int64_t now_ms);

 private:
  Choices seen_, said_;
  bool waited_ = true;
  bool told_ = false;  // that they cannot be read
  int64_t since_ = 0;
};
