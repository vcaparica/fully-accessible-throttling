#pragma once
#include <cstdint>
#include <map>
#include <string>

// A film asks for the line on the screen again at every one of its pictures; this tells which lines are new.
class FilmLines {
 public:
  bool is_new(int number, const std::string& text, uint64_t now_ms);

 private:
  std::map<std::pair<int, std::string>, uint64_t> shown_;  // and when last
};
