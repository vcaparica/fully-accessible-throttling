#include <process.h>

#include "doctest.h"
#include "logic.h"
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
using setup::State;

namespace {
std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
void put(const fs::path& p, std::string_view text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}
fs::path fresh(const char* name) {
  auto dir = fs::temp_directory_path() / ("fat_setup" + std::to_string(_getpid())) / name;
  fs::remove_all(dir);
  fs::create_directories(dir);
  return dir;
}
// A made-up game folder, with a save that nothing may touch.
fs::path game_in(const char* name) {
  auto game = fresh(name);
  put(game / "Throttle.exe", "the game");
  put(game / "build.version", "Throttle-1.1.891868");
  put(game / "savedata" / "slot0", "a save");
  return game;
}
bool untouched(const fs::path& game) {
  return slurp(game / "Throttle.exe") == "the game" && slurp(game / "savedata" / "slot0") == "a save";
}
std::span<const std::byte> bytes(std::string_view s) { return std::as_bytes(std::span(s.data(), s.size())); }
// What the mod's own version.dll is known by: its name as the program holds it, two bytes a letter.
std::string named(std::string_view text, std::string_view name) {
  std::string s(text);
  for (char c : name) { s += c; s += '\0'; }
  return s;
}
const std::string kNewMod = named("new mod", "FullyAccessibleThrottling");
const std::string kOldMod = named("old mod", "FullThrottleAccess");
std::vector<setup::File> package() {
  return {{"version.dll", bytes(kNewMod)},
          {fs::path("A11y") / "Tolk.dll", bytes("tolk")},
          {fs::path("A11y") / "text" / "en.txt", bytes("new words")}};
}
std::string vdf_text(const std::vector<std::string>& paths) {
  std::string s = "\"libraryfolders\"\n{\n";
  int n = 0;
  for (const auto& p : paths) {
    std::string doubled;
    for (char c : p) { doubled += c; if (c == '\\') doubled += c; }
    s += "\t\"" + std::to_string(n++) + "\"\n\t{\n\t\t\"path\"\t\t\"" + doubled + "\"\n\t\t\"label\"\t\t\"\"\n\t\t\"apps\"\n\t\t{\n\t\t\t\"228360\"\t\t\"5\"\n\t\t}\n\t}\n";
  }
  return s + "}\n";
}
const char kManifest[] = "\"AppState\"\n{\n\t\"appid\"\t\t\"228360\"\n\t\"name\"\t\t\"Full Throttle Remastered\"\n"
                         "\t\"installdir\"\t\t\"Full Throttle Remastered\"\n}\n";
std::string narrow(const fs::path& p) { auto u = p.u8string(); return {u.begin(), u.end()}; }
}  // namespace

TEST_CASE("Steam's list of libraries gives every path, with its letters intact") {
  const auto paths = setup::library_paths(vdf_text({"C:\\Program Files (x86)\\Steam", "D:\\Jogos\\Ação"}));
  REQUIRE(paths.size() == 2);
  CHECK(paths[0] == fs::path(L"C:\\Program Files (x86)\\Steam"));
  CHECK(paths[1] == fs::path(L"D:\\Jogos\\A\u00e7\u00e3o"));
}

TEST_CASE("an empty or cut-off list of libraries gives no path and no crash") {
  CHECK(setup::library_paths("").empty());
  CHECK(setup::library_paths("\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Progr").empty());
  CHECK(setup::library_paths("\"path\"").empty());
}

TEST_CASE("the game's manifest tells its folder's name") {
  CHECK(setup::install_dir(kManifest) == "Full Throttle Remastered");
  CHECK_FALSE(setup::install_dir("\"AppState\"\n{\n}\n"));
}

TEST_CASE("the game is found in a second library, and a library that is not there is skipped") {
  const auto first = fresh("steam1"), second = fresh("steam2"), other = fresh("library");
  put(first / "steamapps" / "libraryfolders.vdf", vdf_text({narrow(first), "Q:\\not there"}));
  put(second / "steamapps" / "libraryfolders.vdf", vdf_text({narrow(second), "Q:\\not there", narrow(other)}));
  put(other / "steamapps" / "appmanifest_228360.acf", kManifest);
  const auto game = other / "steamapps" / "common" / "Full Throttle Remastered";
  CHECK_FALSE(setup::find_game({first, second}));  // the manifest alone is not the game
  put(game / "Throttle.exe", "the game");
  const auto found = setup::find_game({first, second});
  REQUIRE(found);
  CHECK(fs::equivalent(*found, game));
  CHECK_FALSE(setup::find_game({first}));
  CHECK_FALSE(setup::find_game({}));
}

TEST_CASE("the game is found in Steam's own folder when the list of libraries is missing") {
  const auto steam = fresh("steam_alone");
  put(steam / "steamapps" / "appmanifest_228360.acf", kManifest);
  put(steam / "steamapps" / "common" / "Full Throttle Remastered" / "Throttle.exe", "the game");
  CHECK(setup::find_game({steam}));
}

TEST_CASE("versions are compared by their numbers") {
  CHECK(setup::compare_versions("0.1", "v0.1") == 0);
  CHECK(setup::compare_versions("0.1", "0.1.0") == 0);
  CHECK(setup::compare_versions("0.10", "0.9") > 0);
  CHECK(setup::compare_versions("0.2", "0.1") > 0);
  CHECK(setup::compare_versions("0.1", "V0.2") < 0);
  CHECK(setup::compare_versions("1.0", "0.9.9") > 0);
  CHECK(setup::compare_versions("rubbish", "0.1") == 0);
  CHECK(setup::compare_versions("0.2", "") == 0);
  CHECK(setup::compare_versions("0.2", "0.x") == 0);
}

TEST_CASE("the newest release's tag is read from GitHub's answer, and anything else gives nothing") {
  CHECK(setup::latest_tag(R"({"url":"x","tag_name":"v0.2","name":"n"})") == "v0.2");
  CHECK(setup::latest_tag("{\n  \"body\": \"say \\\"tag_name\\\" twice\",\n  \"tag_name\": \"v0.3\"\n}") == "v0.3");
  CHECK_FALSE(setup::latest_tag(R"({"message":"Not Found"})"));
  CHECK_FALSE(setup::latest_tag("<html><body class=\"x\">Service unavailable</body></html>"));
  CHECK_FALSE(setup::latest_tag(""));
  CHECK_FALSE(setup::latest_tag(R"({"tag_name":)"));
}

TEST_CASE("a folder's state tells whether the game and the mod are there") {
  const auto empty = fresh("no_game");
  CHECK(setup::state_of(empty) == State::NoGame);
  const auto game = game_in("states");
  CHECK(setup::state_of(game) == State::Clean);
  put(game / "version.dll", "somebody else's");
  CHECK(setup::state_of(game) == State::Foreign);
  put(game / "A11y" / "Tolk.dll", "tolk");
  CHECK(setup::state_of(game) == State::Foreign);  // a folder left behind does not make the file ours
  put(game / "version.dll", kOldMod);
  CHECK(setup::state_of(game) == State::Ours);
  put(game / "version.dll", kNewMod);
  CHECK(setup::state_of(game) == State::Ours);
  fs::remove_all(game / "A11y");
  CHECK(setup::state_of(game) == State::Ours);  // and ours stays ours without its folder
}

TEST_CASE("only the supported build of the game is called supported") {
  const auto game = game_in("builds");
  CHECK(setup::supported_build(game));
  put(game / "build.version", "Throttle-1.1.900000");
  CHECK_FALSE(setup::supported_build(game));
  put(game / "build.version", "Throttle-1.1.8918680");
  CHECK_FALSE(setup::supported_build(game));
  fs::remove(game / "build.version");
  CHECK_FALSE(setup::supported_build(game));
}

TEST_CASE("installing into a clean game writes every file and the version") {
  const auto game = game_in("clean");
  const auto files = package();
  const auto done = setup::install(game, files, "0.1");
  CHECK(done.ok);
  CHECK(slurp(game / "version.dll") == kNewMod);
  CHECK(slurp(game / "A11y" / "Tolk.dll") == "tolk");
  CHECK(slurp(game / "A11y" / "text" / "en.txt") == "new words");
  CHECK(setup::installed_version(game) == "0.1");
  CHECK(setup::state_of(game) == State::Ours);
  CHECK_FALSE(fs::exists(game / "version.dll.before-mod"));
  CHECK(untouched(game));
}

TEST_CASE("installing over an older mod keeps the settings and the logs, and leaves no old file") {
  const auto game = game_in("older");
  put(game / "version.dll", kOldMod);
  put(game / "A11y" / "config.ini", "[speech]\ndialogue = 0\n");
  put(game / "A11y" / "a11y.log", "log");
  put(game / "A11y" / "a11y.prev.log", "log before");
  put(game / "A11y" / "text" / "en.txt", "old words");
  put(game / "A11y" / "text" / "gone.txt", "a file the new version no longer has");
  CHECK(setup::installed_version(game) == "");
  const auto files = package();
  CHECK(setup::install(game, files, "0.1").ok);
  CHECK(slurp(game / "A11y" / "config.ini") == "[speech]\ndialogue = 0\n");
  CHECK(slurp(game / "A11y" / "a11y.log") == "log");
  CHECK(slurp(game / "A11y" / "a11y.prev.log") == "log before");
  CHECK(slurp(game / "A11y" / "text" / "en.txt") == "new words");
  CHECK_FALSE(fs::exists(game / "A11y" / "text" / "gone.txt"));
  CHECK(slurp(game / "version.dll") == kNewMod);
  CHECK_FALSE(fs::exists(game / "version.dll.before-mod"));  // an older mod is not somebody else's file
  CHECK(untouched(game));
}

TEST_CASE("somebody else's version.dll is kept aside, and uninstalling brings it back") {
  const auto game = game_in("foreign");
  put(game / "version.dll", "somebody else's");
  const auto files = package();
  CHECK(setup::install(game, files, "0.1").ok);
  CHECK(slurp(game / "version.dll.before-mod") == "somebody else's");
  CHECK(slurp(game / "version.dll") == kNewMod);
  // Installing again must not take the mod's own file for somebody else's.
  CHECK(setup::install(game, files, "0.1").ok);
  CHECK(slurp(game / "version.dll.before-mod") == "somebody else's");
  CHECK(setup::uninstall(game).ok);
  CHECK(slurp(game / "version.dll") == "somebody else's");
  CHECK_FALSE(fs::exists(game / "version.dll.before-mod"));
  CHECK_FALSE(fs::exists(game / "A11y"));
  CHECK(untouched(game));
}

TEST_CASE("uninstalling removes the mod and nothing else") {
  const auto game = game_in("remove");
  const auto files = package();
  CHECK(setup::install(game, files, "0.1").ok);
  put(game / "A11y" / "a11y.log", "log");
  CHECK(setup::uninstall(game).ok);
  CHECK_FALSE(fs::exists(game / "version.dll"));
  CHECK_FALSE(fs::exists(game / "A11y"));
  CHECK(untouched(game));
  CHECK(fs::exists(game / "build.version"));
  CHECK(setup::state_of(game) == State::Clean);
}

TEST_CASE("uninstalling where the mod never was deletes nothing") {
  const auto game = game_in("never");
  CHECK(setup::uninstall(game).ok);
  CHECK(untouched(game));
  put(game / "version.dll", "somebody else's");
  CHECK(setup::uninstall(game).ok);
  CHECK(slurp(game / "version.dll") == "somebody else's");
}

TEST_CASE("a folder that cannot be written is reported, with the place") {
  const auto game = game_in("blocked");
  put(game / "A11y", "a file where the folder should be");  // so that nothing can be created inside it
  const auto files = package();
  const auto done = setup::install(game, files, "0.1");
  CHECK_FALSE(done.ok);
  CHECK_FALSE(done.failed_at.empty());
  CHECK(untouched(game));
}

TEST_CASE("a file that would land outside the game's folder is refused") {
  const auto game = game_in("outside");
  const std::vector<setup::File> files = {{fs::path("..") / "escaped.txt", bytes("x")}};
  CHECK_FALSE(setup::install(game, files, "0.1").ok);
  CHECK_FALSE(fs::exists(game.parent_path() / "escaped.txt"));
}

TEST_CASE("the mod's own file is never kept aside as somebody else's, even without its folder") {
  const auto game = game_in("ours_alone");
  put(game / "version.dll.before-mod", "tool A");
  put(game / "version.dll", kOldMod);  // the folder A11y was deleted by hand
  const auto files = package();
  CHECK(setup::install(game, files, "0.1").ok);
  CHECK(slurp(game / "version.dll.before-mod") == "tool A");
  CHECK(setup::uninstall(game).ok);
  CHECK(slurp(game / "version.dll") == "tool A");
}

TEST_CASE("a file kept aside earlier is never overwritten by a second one") {
  const auto game = game_in("two_tools");
  put(game / "version.dll.before-mod", "tool A");
  put(game / "version.dll", "tool B");
  const auto files = package();
  const auto done = setup::install(game, files, "0.1");
  CHECK_FALSE(done.ok);
  CHECK(done.failed_at.filename() == "version.dll.before-mod");
  CHECK(slurp(game / "version.dll.before-mod") == "tool A");
  CHECK(slurp(game / "version.dll") == "tool B");
  CHECK_FALSE(fs::exists(game / "A11y"));
}

TEST_CASE("another tool's file beside a folder the mod left behind is asked about, not taken") {
  const auto game = game_in("left_behind");
  put(game / "A11y" / "a11y.log", "log");
  put(game / "version.dll", "tool B");
  CHECK(setup::state_of(game) == State::Foreign);
  CHECK(setup::mod_present(game));
  CHECK(setup::uninstall(game).ok);  // takes the mod's folder away and leaves the tool alone
  CHECK(slurp(game / "version.dll") == "tool B");
  CHECK_FALSE(fs::exists(game / "A11y"));
  CHECK_FALSE(setup::mod_present(game));
}

TEST_CASE("an uninstall that was cut short can be finished") {
  const auto game = game_in("cut_short");
  // As after a first try that deleted version.dll and then could not delete the folder.
  put(game / "A11y" / "a11y.log", "log");
  put(game / "version.dll.before-mod", "tool A");
  CHECK(setup::state_of(game) == State::Clean);
  CHECK(setup::mod_present(game));
  CHECK(setup::uninstall(game).ok);
  CHECK(slurp(game / "version.dll") == "tool A");
  CHECK_FALSE(fs::exists(game / "A11y"));
  CHECK_FALSE(fs::exists(game / "version.dll.before-mod"));
  CHECK(untouched(game));
}

TEST_CASE("a file in the mod's folder with a name in any alphabet does not stop an installation") {
  const auto game = game_in("alphabets");
  put(game / "A11y" / fs::path(L"\u0437\u0430\u043c\u0435\u0442\u043a\u0438 \u65e5\u672c.txt"), "notes");
  const auto files = package();
  CHECK(setup::install(game, files, "0.1").ok);
  CHECK(slurp(game / "version.dll") == kNewMod);
}

TEST_CASE("only numbers and periods, with or without a v, are a version") {
  CHECK(setup::is_version("v0.2"));
  CHECK(setup::is_version("0.10.3"));
  CHECK_FALSE(setup::is_version("v0.2-beta"));
  CHECK_FALSE(setup::is_version("latest"));
  CHECK_FALSE(setup::is_version(""));
}
