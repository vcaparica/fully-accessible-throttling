#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/explorer.h"
#include "core/field.h"
#include "core/key_box.h"

// Crossing the minefield: one square at a time, and what happens on it.
class FieldWatch {
 public:
  // The words may change their content with the language, but not their place.
  explicit FieldWatch(const ModText& words) : words_(words) {}
  struct News {
    std::string text, kind;  // kind: see SpeechQueue::push
  };
  std::vector<News> update(const std::optional<Field>& now, int64_t now_ms);
  Answer step(Key key, int64_t now_ms);  // one of the four step keys
  std::string now() const;               // for the key D
  bool here() const { return field_.has_value(); }

 private:
  struct Step {
    Square to;
    int64_t since;         // Ben last moved
    bool refused = false;  // the player has heard that he stays
  };
  std::string ground(Square s, bool inside_a_sentence = false) const;
  std::string arrived(Square s) const;

  const ModText& words_;
  std::optional<Field> field_;
  std::optional<Step> step_;
  Square came_from_;
};
