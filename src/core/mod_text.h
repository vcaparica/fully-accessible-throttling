#pragma once
#include <filesystem>
#include <initializer_list>
#include <map>
#include <string>

#include "core/loc_table.h"

// The mod's own words, from text\<language>.txt, or from another set such as names.<language>.txt. English where a file is missing.
class ModText {
 public:
  static ModText load(const std::filesystem::path& folder, Lang lang, const std::string& prefix = "");
  // {0}, {1}... are replaced by args. A missing key gives an empty string.
  std::string get(const std::string& key, std::initializer_list<std::string> args = {}) const;
  const std::map<std::string, std::string>& all() const { return lines_; }

 private:
  std::map<std::string, std::string> lines_;
};
