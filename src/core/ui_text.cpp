#include "core/ui_text.h"

#include <cstring>

#include "core/text_clean.h"

namespace {
std::string letters_only(const std::string& text) {
  std::string out;
  for (char c : text)
    if (c >= 'A' && c <= 'Z') out += static_cast<char>(c + ('a' - 'A'));
    else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c < 0) out += c;
  return out;
}
}  // namespace

std::optional<UiText> UiText::parse(std::span<const uint8_t> file, Letters letters) {
  if (file.size() < 4) return std::nullopt;
  auto u32 = [&](size_t at) {
    uint32_t v;
    std::memcpy(&v, &file[at], 4);
    return v;
  };
  // Each offset counts from the place where it is written.
  auto text = [&](size_t at) -> std::optional<std::string_view> {
    const uint64_t start = uint64_t(at) + u32(at);
    if (start >= file.size()) return std::nullopt;
    const auto* from = reinterpret_cast<const char*>(&file[size_t(start)]);
    const void* end = std::memchr(from, 0, file.size() - size_t(start));
    if (!end) return std::nullopt;
    return std::string_view(from, static_cast<const char*>(end));
  };
  UiText table;
  table.count_ = u32(0);
  if (table.count_ > (file.size() - 4) / 8) return std::nullopt;
  for (size_t i = 0; i < table.count_; i++) {
    const auto key = text(4 + 8 * i), words = text(8 + 8 * i);
    if (!key || !words) return std::nullopt;
    table.printed_.emplace(letters_only(utf8_from_game(*key, letters)), utf8_from_game(*words, letters));
    table.texts_.emplace(utf8_from_game(*key, letters), utf8_from_game(*words, letters));
  }
  return table;
}

std::optional<std::string> UiText::find(const std::string& key) const {
  const auto it = texts_.find(key);
  return it == texts_.end() ? std::nullopt : std::optional(it->second);
}

std::optional<std::string> UiText::find_printed(const std::string& words) const {
  const std::string key = letters_only(words);
  const auto it = printed_.find(key);
  if (key.empty() || it == printed_.end()) return std::nullopt;
  std::string text;
  for (size_t i = 0; i < it->second.size(); i++) {
    const bool line_break = it->second.compare(i, 2, "\\n") == 0;
    const char c = line_break ? ' ' : it->second[i];
    i += line_break;
    if (c != ' ' || (!text.empty() && text.back() != ' ')) text += c;
  }
  if (text.ends_with(' ')) text.pop_back();
  return text;
}
