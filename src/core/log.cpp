#include "core/log.h"

#include <share.h>
#include <windows.h>

#include <cstdio>
#include <mutex>

namespace {
std::mutex lock;
std::FILE* file = nullptr;
}  // namespace

void log_open(const std::filesystem::path& path) {
  std::scoped_lock hold(lock);
  if (file) std::fclose(file);
  std::error_code ignored;
  std::filesystem::create_directories(path.parent_path(), ignored);
  auto previous = path;
  previous.replace_extension(".prev.log");
  std::filesystem::rename(path, previous, ignored);
  file = _wfsopen(path.c_str(), L"wb", _SH_DENYWR);
}

void log_line(std::string_view text) {
  std::scoped_lock hold(lock);
  if (!file) return;
  SYSTEMTIME t;
  GetLocalTime(&t);
  std::fprintf(file, "%02d:%02d:%02d.%03d %.*s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
               static_cast<int>(text.size()), text.data());
  std::fflush(file);
}
