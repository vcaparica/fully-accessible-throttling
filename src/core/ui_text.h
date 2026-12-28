#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>

#include "core/text_clean.h"

// One of the game's localization\<language>.uitext.info files: menu words and object names.
class UiText {
 public:
  static std::optional<UiText> parse(std::span<const uint8_t> file, Letters letters = Letters::Western);
  std::optional<std::string> find(const std::string& key) const;
  // For words as the game prints them: line breaks, spaces and capitals may differ from the key.
  std::optional<std::string> find_printed(const std::string& words) const;
  size_t size() const { return count_; }

 private:
  size_t count_ = 0;
  std::unordered_map<std::string, std::string> texts_, printed_;
};
