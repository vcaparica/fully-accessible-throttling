#include "core/loc_table.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <vector>

namespace {
constexpr size_t kRecord = 32, kVoiceId = 4, kText = 28;

struct Line {
  uint32_t voice_id;
  std::string text;
};

std::optional<std::vector<Line>> read_lines(std::span<const uint8_t> file, Letters letters) {
  auto u32 = [&](size_t at) {
    uint32_t v;
    std::memcpy(&v, &file[at], 4);
    return v;
  };
  if (file.size() < 4) return std::nullopt;
  const size_t count = u32(0);
  if (count > (file.size() - 4) / kRecord) return std::nullopt;
  std::vector<Line> lines;
  for (size_t i = 0; i < count; i++) {
    const size_t record = 4 + kRecord * i;
    const uint64_t start = uint64_t(record + kText) + u32(record + kText);
    if (start >= file.size()) return std::nullopt;
    const auto text = file.subspan(size_t(start));
    const void* end = std::memchr(text.data(), 0, text.size());
    if (!end) return std::nullopt;
    const size_t length = static_cast<const uint8_t*>(end) - text.data();
    lines.push_back({u32(record + kVoiceId), parse_line(text.first(length), letters).text});
  }
  return lines;
}
}  // namespace

const char* language_code(Lang lang) {
  constexpr const char* codes[] = {"en", "fr", "it", "de", "sp", "pt", "ru"};
  return codes[(int)lang];
}

Lang language_of_windows(uint16_t id) {
  switch (id & 0x3FF) {  // the rest is the country
    case 0x0C: return Lang::Fr;
    case 0x10: return Lang::It;
    case 0x07: return Lang::De;
    case 0x0A: return Lang::Es;
    case 0x16: return Lang::Pt;
  }
  return Lang::En;
}

std::optional<LocTable> LocTable::parse(std::span<const uint8_t> file, std::span<const uint8_t> english, Letters letters) {
  const auto lines = read_lines(file, letters), originals = read_lines(english, Letters::Western);
  if (!lines || !originals || lines->size() != originals->size()) return std::nullopt;
  LocTable table;
  // One recording can have several captions with pauses between them: all are read, in
  // order. A caption listed again has the same English text and is read once.
  std::set<std::pair<uint32_t, std::string>> seen;
  table.records_ = lines->size();
  for (size_t i = 0; i < lines->size(); i++) {
    const uint32_t id = (*lines)[i].voice_id;
    if (id != (*originals)[i].voice_id) return std::nullopt;
    if (!id || !seen.emplace(id, (*originals)[i].text).second) continue;
    std::string& line = table.lines_[id];
    if (!line.empty()) line += ' ';
    line += (*lines)[i].text;
  }
  return table;
}

std::optional<std::string> LocTable::find(uint32_t voice_id) const {
  const auto it = lines_.find(voice_id);
  return it == lines_.end() ? std::nullopt : std::optional(it->second);
}

std::string line_for_player(const RawLine& line, const LocTable* table) {
  std::string text = line.text;
  if (table && line.voice_id)
    if (auto translated = table->find(*line.voice_id); translated && !translated->empty()) text = *translated;
  // Around a sound someone makes.
  if (text.starts_with('<') && text.ends_with('>')) text = text.substr(1, text.size() - 2);
  if (text.starts_with(' ')) text.erase(0, 1);
  if (text.ends_with(' ')) text.pop_back();
  std::ranges::replace(text, '`', '"');
  return text;
}
