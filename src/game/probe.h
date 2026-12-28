#pragma once
#include <filesystem>

class GameState;

// Test sessions only (-DFTA_PROBE=ON): writes game values to the log and saves pictures beside them.
void probe_start(const std::filesystem::path& folder);
void probe_tick(const GameState& game);
void probe_room();  // on the game's thread
void probe_picture();  // takes one now
