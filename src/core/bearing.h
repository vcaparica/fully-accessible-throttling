#pragma once
#include <string>

#include "core/mod_text.h"

// Where something is from a driver's seat.
struct Bearing {
  int angle = 0;     // -180 to 180: 0 straight ahead, more to the right
  int distance = 0;
  bool operator==(const Bearing&) const = default;
};
// heading: 0 right, 90 up, as on the screen, where y grows downwards.
Bearing bearing(int x, int y, int heading, int to_x, int to_y);

constexpr int kCarLength = 62;

bool straight_at(const Bearing& b, int reach);  // driving on passes no farther than that from it
std::string side_words(const Bearing& b, int reach, const ModText& words);      // "à frente, 3 toques à direita"
std::string distance_words(const Bearing& b, const ModText& words);  // "3 carros"
