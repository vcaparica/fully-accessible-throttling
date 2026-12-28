#include "core/pak.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "core/text_clean.h"

namespace {
constexpr int kFiles = 6208;
constexpr std::streamoff kEntries = 48, kNames = 173872, kData = 508686;
constexpr size_t kNamesSize = 334814, kEntrySize = 24;
}  // namespace

std::optional<std::vector<uint8_t>> read_from_pak(const std::filesystem::path& full_data, std::string_view name) {
  std::ifstream f(full_data, std::ios::binary);
  char magic[4];
  if (!f.read(magic, 4) || std::memcmp(magic, "KAPL", 4)) return std::nullopt;
  std::string names(kNamesSize, '\0');
  if (!f.seekg(kNames).read(names.data(), names.size())) return std::nullopt;
  // Names go with entries in order; the name offset in an entry does not match.
  size_t at = 0;
  for (int i = 0; i < kFiles && at < names.size(); i++) {
    const std::string_view here = names.c_str() + at;
    at += here.size() + 1;
    if (here != name) continue;
    char entry[kEntrySize];
    uint64_t offset;
    uint32_t size;
    if (!f.seekg(kEntries + kEntrySize * i).read(entry, sizeof entry)) return std::nullopt;
    std::memcpy(&offset, entry, 8);
    std::memcpy(&size, entry + 12, 4);
    std::error_code error;
    const uint64_t length = std::filesystem::file_size(full_data, error);
    if (error || offset > length || kData + offset + size > length) return std::nullopt;
    std::vector<uint8_t> data(size);
    if (!f.seekg(kData + std::streamoff(offset)).read(reinterpret_cast<char*>(data.data()), size)) return std::nullopt;
    return data;
  }
  return std::nullopt;
}

namespace {
std::optional<std::vector<uint8_t>> loose_russian(const std::filesystem::path& game, std::string_view name) {
  std::ifstream loose(game / name, std::ios::binary);
  std::vector<uint8_t> data(std::istreambuf_iterator<char>(loose), {});
  return is_russian(data) ? std::optional(std::move(data)) : std::nullopt;
}
}  // namespace

std::optional<std::vector<uint8_t>> read_language_file(const std::filesystem::path& game, std::string_view name) {
  if (auto russian = loose_russian(game, name)) return russian;
  return read_from_pak(game / "full.data", name);
}

Lang language_with(const std::filesystem::path& game, std::optional<Lang> chosen, Lang windows) {
  const std::string file = std::string("localization/") + language_code(chosen.value_or(Lang::De));
  if (loose_russian(game, file + ".speech.info") || loose_russian(game, file + ".uitext.info")) return Lang::Ru;
  return chosen.value_or(windows);
}
