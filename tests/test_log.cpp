#include <process.h>

#include "core/log.h"
#include "doctest.h"
#include <fstream>
#include <iterator>

static std::string slurp(const std::filesystem::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

TEST_CASE("log lines are readable at once and the previous run is kept") {
  auto dir = std::filesystem::temp_directory_path() / ("fta_log_test" + std::to_string(_getpid()));
  std::filesystem::remove_all(dir);
  log_open(dir / "a11y.log");
  log_line("Maça");
  auto text = slurp(dir / "a11y.log");
  CHECK(text.ends_with(" Maça\n"));
  CHECK(text.size() == std::string("12:34:56.789 Maça\n").size());
  log_open(dir / "a11y.log");
  CHECK(slurp(dir / "a11y.log").empty());
  CHECK(slurp(dir / "a11y.prev.log").ends_with(" Maça\n"));
}
