#include "core/ride_signs.h"

#include <algorithm>

bool is_film(int kind, const char* file) { return kind == 0 && file; }

std::string film_name(const std::string& path) {
  std::string name = path.substr(path.find_last_of("\\/") + 1);
  name = name.substr(0, name.find('.'));
  std::ranges::transform(name, name.begin(), [](unsigned char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : char(c); });
  return name;
}
