#pragma once
#include <optional>
#include <set>
#include <string>
#include <vector>

struct RoadEdges {
  int left, right;  // places from 0 to 320, as Ben's own
};

// What the game has put on the screen of a ride since the last look.
struct RideSigns {
  std::vector<std::string> films;  // started since then, in order: "wr2_ben" for "data\WR2_BEN.san"
  std::set<int> icons;             // shown a moment ago
  bool cave = false;               // the arrow in the goggles is for the cave, not for the exit
  std::optional<RoadEdges> edges;  // where the road pulls and has edges
};

std::string film_name(const std::string& path);
// What the game starts: kind 0 is a film, any other a part of the road, and then file is still the last film's.
bool is_film(int kind, const char* file);
