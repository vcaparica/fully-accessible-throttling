#include "core/credits.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string_view>
#include <utility>

namespace {
constexpr std::string_view kNames = "^f02", kFirst = "In memory of", kLast = "Thanks for Playing!";
constexpr int64_t kTogetherMs = 300, kShortestMs = 600, kGoneMs = 1000;
constexpr int64_t kTitleMs = 1500;  // the menu says its own name first
constexpr int kMsPerLetter = 60, kLineHeight = 12;

bool has_words(std::string_view text) { return std::ranges::any_of(text, [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || (c & 0x80); }); }

// Whether a title goes on from the one above it: "and Director", or a small Russian letter.
bool goes_on(std::string_view text) {
  if (text.starts_with("&") || text.starts_with("and ")) return true;
  return text.size() > 1 && ((text[0] == '\xD0' && text[1] >= '\xB0') || (text[0] == '\xD1' && text[1] <= '\x8F'));
}
}  // namespace

// The same name may stand twice on the screen, a line or more apart.
bool Credits::is_new(int number, const std::string& text, int64_t now, int y) {
  std::erase_if(shown_, [&](const Shown& s) { return now - s.last > kGoneMs; });
  const auto it = std::ranges::find_if(shown_, [&](const Shown& s) { return s.number == number && std::abs(s.y - y) < kLineHeight / 2 && s.text == text; });
  if (it == shown_.end()) return shown_.push_back({number, y, text, now}), true;
  it->y = y, it->last = now;
  return false;
}

void Credits::add(int number, std::string text, int64_t now, int y) { put(number, utf8_from_game(text, letters_), now, y); }

void Credits::put(int number, std::string text, int64_t now, int y) {
  if (text.starts_with(kNames)) text.erase(0, kNames.size());
  std::erase_if(text, [](char c) { return static_cast<unsigned char>(c) < ' '; });  // the sign of a trade mark
  if (!has_words(text) || text.starts_with("^") || !is_new(number, text, now, y)) return;
  if (page_.empty()) began_ = now;
  else page_ += page_.ends_with(',') || page_.ends_with('.') || goes_on(text) ? " " : ". ";
  page_ += text;
}

// As in the drawing at 6d6420 of the program.
void Credits::add_closing(std::string text, int64_t now, int y) {
  if (text == "San Francisco, CA 94142-6847") return;
  if (text == "The End") {
    if (end_ != End::No) return;
    end_ = End::Come;
  }
  if (text == "CONTRIBUTING") put(0, "In memory of Roy Conrad", now, y - 40);
  if (text == "P.O. Box 426847") text = "www.blueblack.com";
  if (text == "Ben") text = "Ben Throttle";
  std::string words;
  for (char c : text) c == '_' ? words += "©" : c == '`' ? words += '"' : c == '\xA4' ? words += "ñ" : words += c;
  put(0, std::move(words), now, y);
}

std::optional<std::string> Credits::take(int64_t now) {
  if (page_.empty() || now - began_ < kTogetherMs) return std::nullopt;
  return std::exchange(page_, {});
}

bool Credits::ended() { return end_ == End::Come && (end_ = End::Told, true); }

void Credits::stop() {
  page_.clear();
  end_ = End::No;
}

std::optional<std::string> CreditsRoll::next(bool open, int64_t now) {
  if (!open) at_ = 0;
  if (open && !std::exchange(was_open_, open)) free_at_ = now + kTitleMs;
  was_open_ = open;
  if (!open || now < free_at_ || at_ == lines_.size()) return std::nullopt;
  free_at_ = now + std::max(static_cast<int64_t>(letters_in(lines_[at_])) * kMsPerLetter, kShortestMs);
  return lines_[at_++];
}

std::vector<std::string> credits_in_file(const std::vector<uint8_t>& file) {
  std::vector<std::string> found;
  const auto first = std::search(file.begin(), file.end(), kFirst.begin(), kFirst.end());
  std::string text;
  for (auto i = first; i != file.end(); ++i) {
    if (*i) {
      text += static_cast<char>(*i);
      continue;
    }
    const bool last = text == kLast;
    if (has_words(text)) found.push_back(std::move(text));
    text.clear();
    if (last) break;
  }
  return found;
}
