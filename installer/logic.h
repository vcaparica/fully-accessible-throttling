// What the installer does, without its window: finding the game in Steam, putting the mod in place,
// taking it away, and reading GitHub's answer. Only the standard library, so that it can be tested.
#pragma once
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace setup {

inline constexpr char kAppNumber[] = "228360";         // Full Throttle Remastered on Steam
inline constexpr char kSupportedBuild[] = "1.1.891868";
inline constexpr char kProgram[] = "Throttle.exe";

// Every "path" in Steam's steamapps\libraryfolders.vdf.
std::vector<std::filesystem::path> library_paths(std::string_view vdf);
// The "installdir" of an appmanifest_*.acf: the folder's name under steamapps\common.
std::optional<std::string> install_dir(std::string_view acf);
// The game's folder, looked for in every library of every Steam folder given. It counts only with Throttle.exe in it.
std::optional<std::filesystem::path> find_game(const std::vector<std::filesystem::path>& steam_roots);

// Below zero, zero or above zero, as a is older than, the same as or newer than b. A leading v is ignored,
// 0.1 is 0.1.0, and anything that is not numbers and periods compares as the same: never a false "newer".
int compare_versions(std::string_view a, std::string_view b);
// Whether a text is a version this program can compare: numbers and periods, with or without a leading v.
bool is_version(std::string_view text);
// The "tag_name" in GitHub's answer for a release. Nothing if the answer is something else.
std::optional<std::string> latest_tag(std::string_view json);

enum class State {
  NoGame,   // Throttle.exe is not in the folder
  Clean,    // the game without the mod
  Ours,     // the version.dll there is this mod's, of any version: it is known by names inside it
  Foreign,  // a version.dll of another mod or tool
};
State state_of(const std::filesystem::path& game);
// Whether anything of the mod is there to take away: its version.dll, its folder A11y, or a file it kept aside.
// True also after an uninstall that was cut short.
bool mod_present(const std::filesystem::path& game);
// From A11y\installed.txt. Empty for a mod that was copied by hand, or for none.
std::string installed_version(const std::filesystem::path& game);
// Whether build.version names the one build the mod knows.
bool supported_build(const std::filesystem::path& game);

struct File {
  std::filesystem::path where;  // from the game's folder
  std::span<const std::byte> bytes;
};
struct Result {
  bool ok = true;
  std::filesystem::path failed_at;  // the file or folder that could not be written or deleted
};
// Writes the files and A11y\installed.txt. Somebody else's version.dll is kept as version.dll.before-mod.
// If a file was already kept aside, nothing is written and failed_at names it: neither of the two may be lost.
// Of an older mod, config.ini and the two logs stay and everything else in A11y goes. savedata is never opened.
Result install(const std::filesystem::path& game, std::span<const File> files, std::string_view version);
// Deletes the mod's version.dll and its folder A11y, and puts version.dll.before-mod back.
// Another tool's version.dll is never deleted.
Result uninstall(const std::filesystem::path& game);

}  // namespace setup
