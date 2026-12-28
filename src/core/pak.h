#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "core/loc_table.h"

// Reads one file out of the game's full.data. Never writes.
std::optional<std::vector<uint8_t>> read_from_pak(const std::filesystem::path& full_data, std::string_view name);

// One of the game's language files. A translation by fans lies loose beside the game, which takes it before the packed one.
// Only the Russian one is read: of others the letters are not known, and the game's own words are better than wrong ones.
std::optional<std::vector<uint8_t>> read_language_file(const std::filesystem::path& game, std::string_view name);

// The language the player reads: the one chosen in the game, or Russian if the translation has taken its place.
// Before the game's choice is known, a translation that is there counts, and then the language of Windows.
Lang language_with(const std::filesystem::path& game, std::optional<Lang> chosen, Lang windows);
