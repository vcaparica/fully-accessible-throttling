#include "core/mod_text.h"

#include <fstream>

ModText ModText::load(const std::filesystem::path& folder, Lang lang, const std::string& prefix) {
  ModText text;
  std::ifstream file(folder / (prefix + language_code(lang) + ".txt"), std::ios::binary);
  if (!file) file.open(folder / (prefix + "en.txt"), std::ios::binary);
  for (std::string line; std::getline(file, line);) {
    if (line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);
    if (line.ends_with('\r')) line.pop_back();
    const size_t equals = line.find(" = ");
    if (line.starts_with('#') || equals == std::string::npos) continue;
    text.lines_[line.substr(0, equals)] = line.substr(equals + 3);
  }
  return text;
}

std::string ModText::get(const std::string& key, std::initializer_list<std::string> args) const {
  auto it = lines_.find(key);
  if (it == lines_.end()) return {};
  std::string out;
  const std::string& s = it->second;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '{' && i + 2 < s.size() && s[i + 2] == '}' && size_t(s[i + 1] - '0') < args.size()) {
      out += args.begin()[s[i + 1] - '0'];
      i += 2;
    } else {
      out += s[i];
    }
  }
  return out;
}
