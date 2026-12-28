#pragma once
#include <filesystem>
#include <string_view>

// One line per event, UTF-8, written at once so a crash loses nothing.
// The previous run is kept next to it as <name>.prev.log.
void log_open(const std::filesystem::path& file);
void log_line(std::string_view text);
