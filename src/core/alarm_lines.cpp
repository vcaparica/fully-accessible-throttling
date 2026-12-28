#include "core/alarm_lines.h"

namespace {
constexpr int kMonitor = 170, kFilmScreen = 1;
}  // namespace

void AlarmLines::filter(std::vector<Line>& lines, int room) {
  if (room != kMonitor && room != kFilmScreen) said_.clear();
  std::erase_if(lines, [&](const Line& line) { return room == kMonitor ? !said_.insert(line).second : said_.contains(line); });
}
