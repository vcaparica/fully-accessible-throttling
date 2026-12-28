#include "logic.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <iterator>
#include <system_error>

namespace setup {
namespace fs = std::filesystem;

namespace {

constexpr char kOurFolder[] = "A11y";
constexpr char kLibrary[] = "version.dll";
constexpr char kAside[] = "version.dll.before-mod";
constexpr char kInstalled[] = "installed.txt";
// What the mod itself writes while the game runs. An update must not lose them.
constexpr std::array<std::string_view, 3> kKept = {"config.ini", "a11y.log", "a11y.prev.log"};

// The quoted strings of a text, in order, with \\ and \" undone. Steam's files and JSON both quote this way.
// A string that the text cuts off is left out.
std::vector<std::string> quoted(std::string_view text) {
  std::vector<std::string> found;
  size_t at = 0;
  while ((at = text.find('"', at)) != std::string_view::npos) {
    std::string s;
    bool closed = false;
    for (++at; at < text.size(); ++at) {
      if (text[at] == '\\' && at + 1 < text.size()) {
        s += text[++at];
      } else if (text[at] == '"') {
        closed = true;
        ++at;
        break;
      } else {
        s += text[at];
      }
    }
    if (closed) found.push_back(std::move(s));
  }
  return found;
}

// The string that follows each string equal to key.
std::vector<std::string> values_of(std::string_view text, std::string_view key) {
  std::vector<std::string> values;
  const auto all = quoted(text);
  for (size_t i = 0; i + 1 < all.size(); ++i)
    if (all[i] == key) values.push_back(all[++i]);
  return values;
}

fs::path from_utf8(std::string_view s) { return fs::path(std::u8string(s.begin(), s.end())); }

std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

bool is_file(const fs::path& p) {
  std::error_code ec;
  return fs::is_regular_file(p, ec);
}
bool is_folder(const fs::path& p) {
  std::error_code ec;
  return fs::is_directory(p, ec);
}

std::optional<fs::path> game_in_library(const fs::path& library) {
  const auto apps = library / "steamapps";
  const auto manifest = apps / (std::string("appmanifest_") + kAppNumber + ".acf");
  if (!is_file(manifest)) return {};
  const auto name = install_dir(slurp(manifest));
  if (!name || name->empty()) return {};
  auto game = apps / "common" / from_utf8(*name);
  if (!is_file(game / kProgram)) return {};
  return game;
}

// The numbers of a version, or nothing if it is not numbers and periods.
std::optional<std::vector<int>> numbers(std::string_view v) {
  if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.remove_prefix(1);
  if (v.empty()) return {};
  std::vector<int> parts;
  while (true) {
    const auto dot = v.find('.');
    const auto part = v.substr(0, dot);
    int n = 0;
    const auto [end, error] = std::from_chars(part.data(), part.data() + part.size(), n);
    if (part.empty() || error != std::errc() || end != part.data() + part.size() || n < 0) return {};
    parts.push_back(n);
    if (dot == std::string_view::npos) break;
    v.remove_prefix(dot + 1);
  }
  return parts;
}

bool write(const fs::path& p, std::span<const std::byte> bytes) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  f.flush();
  return f.good();
}

// Whether a version.dll is this mod's, of any version. Every version holds one of these: the name it gives
// to a window property, two bytes a letter, under the mod's present or first name, or the name of its log.
bool is_ours(const fs::path& library) {
  const auto bytes = slurp(library);
  const auto wide = [](std::string_view name) {
    std::string w;
    for (char c : name) { w += c; w += '\0'; }
    return w;
  };
  return bytes.find(wide("FullyAccessibleThrottling")) != std::string::npos ||
         bytes.find(wide("FullThrottleAccess")) != std::string::npos || bytes.find("a11y.log") != std::string::npos;
}

// Whether a path from the package stays inside the game's folder.
bool inside(const fs::path& where) {
  if (where.empty() || where.is_absolute() || where.has_root_name() || where.has_root_directory()) return false;
  return std::none_of(where.begin(), where.end(), [](const fs::path& part) { return part == ".."; });
}

}  // namespace

std::vector<fs::path> library_paths(std::string_view vdf) {
  std::vector<fs::path> paths;
  for (const auto& p : values_of(vdf, "path"))
    if (!p.empty()) paths.push_back(from_utf8(p));
  return paths;
}

std::optional<std::string> install_dir(std::string_view acf) {
  const auto found = values_of(acf, "installdir");
  if (found.empty()) return {};
  return found.front();
}

std::optional<fs::path> find_game(const std::vector<fs::path>& steam_roots) {
  for (const auto& root : steam_roots) {
    // Steam's own folder first: it is a library even when the list is missing or damaged.
    std::vector<fs::path> libraries = {root};
    for (auto& p : library_paths(slurp(root / "steamapps" / "libraryfolders.vdf"))) libraries.push_back(std::move(p));
    for (const auto& library : libraries)
      if (auto game = game_in_library(library)) return game;
  }
  return {};
}

bool is_version(std::string_view text) { return numbers(text).has_value(); }

int compare_versions(std::string_view a, std::string_view b) {
  auto x = numbers(a), y = numbers(b);
  if (!x || !y) return 0;
  const auto n = std::max(x->size(), y->size());
  x->resize(n);
  y->resize(n);
  for (size_t i = 0; i < n; ++i)
    if ((*x)[i] != (*y)[i]) return (*x)[i] < (*y)[i] ? -1 : 1;
  return 0;
}

std::optional<std::string> latest_tag(std::string_view json) {
  // A key is a string followed by a colon; a value that only says "tag_name" is not.
  size_t at = 0;
  while ((at = json.find("\"tag_name\"", at)) != std::string_view::npos) {
    const bool escaped = at > 0 && json[at - 1] == '\\';
    at += 10;
    if (escaped) continue;
    auto rest = json.substr(at);
    const auto colon = rest.find_first_not_of(" \t\r\n");
    if (colon == std::string_view::npos || rest[colon] != ':') continue;
    rest.remove_prefix(colon + 1);
    const auto quote = rest.find_first_not_of(" \t\r\n");
    if (quote == std::string_view::npos || rest[quote] != '"') return {};
    const auto all = quoted(rest.substr(quote));
    if (all.empty() || all.front().empty()) return {};
    return all.front();
  }
  return {};
}

State state_of(const fs::path& game) {
  if (!is_file(game / kProgram)) return State::NoGame;
  if (!is_file(game / kLibrary)) return State::Clean;
  return is_ours(game / kLibrary) ? State::Ours : State::Foreign;
}

bool mod_present(const fs::path& game) {
  return state_of(game) == State::Ours || is_folder(game / kOurFolder) || is_file(game / kAside);
}

std::string installed_version(const fs::path& game) {
  auto text = slurp(game / kOurFolder / kInstalled);
  const auto end = text.find_first_of(" \t\r\n");
  if (end != std::string::npos) text.resize(end);
  return text;
}

bool supported_build(const fs::path& game) {
  const auto text = slurp(game / "build.version");
  const std::string_view build = kSupportedBuild;
  const auto at = text.find(build);
  if (at == std::string::npos) return false;
  const auto after = at + build.size();
  return after >= text.size() || text[after] < '0' || text[after] > '9';
}

Result install(const fs::path& game, std::span<const File> files, std::string_view version) {
  std::error_code ec;
  for (const auto& file : files)
    if (!inside(file.where)) return {false, file.where};
  const auto state = state_of(game);
  if (state == State::NoGame) return {false, game / kProgram};
  const auto ours = game / kOurFolder;
  // Renaming would replace a file kept aside earlier, and one of two tools' files would be lost.
  if (state == State::Foreign && fs::exists(game / kAside, ec)) return {false, game / kAside};
  fs::create_directories(ours, ec);
  if (ec || !is_folder(ours)) return {false, ours};
  if (state == State::Foreign) {
    fs::rename(game / kLibrary, game / kAside, ec);
    if (ec) return {false, game / kAside};
  }
  // What an older version left, so that no file of it stays behind.
  for (const auto& entry : fs::directory_iterator(ours, ec)) {
    // Compared as wide letters: a name in another alphabet cannot be turned into narrow ones.
    const auto name = entry.path().filename().wstring();
    if (std::any_of(kKept.begin(), kKept.end(), [&](std::string_view kept) { return name == std::wstring(kept.begin(), kept.end()); })) continue;
    std::error_code gone;
    fs::remove_all(entry.path(), gone);
    if (gone) return {false, entry.path()};
  }
  for (const auto& file : files) {
    const auto target = game / file.where;
    fs::create_directories(target.parent_path(), ec);
    if (!write(target, file.bytes)) return {false, target};
  }
  const auto note = ours / kInstalled;
  if (!write(note, std::as_bytes(std::span(version.data(), version.size())))) return {false, note};
  return {};
}

Result uninstall(const fs::path& game) {
  std::error_code ec;
  // Each step stands by itself, so that a second try finishes what a first one could not.
  if (state_of(game) == State::Ours) {
    fs::remove(game / kLibrary, ec);
    if (ec) return {false, game / kLibrary};
  }
  // Only into an empty place: another tool's version.dll that is there now stays.
  if (is_file(game / kAside) && !fs::exists(game / kLibrary, ec)) {
    fs::rename(game / kAside, game / kLibrary, ec);
    if (ec) return {false, game / kAside};
  }
  const auto ours = game / kOurFolder;
  if (is_folder(ours)) {
    fs::remove_all(ours, ec);
    if (ec) return {false, ours};
  }
  return {};
}

}  // namespace setup
