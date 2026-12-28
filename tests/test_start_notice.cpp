#include "core/start_notice.h"
#include "doctest.h"

TEST_CASE("the notice waits for the game's window and is said twice") {
  StartNotice n;
  CHECK_FALSE(n.due(false, 0));
  CHECK_FALSE(n.due(false, 9000));
  CHECK_FALSE(n.due(true, 10000));
  CHECK_FALSE(n.due(true, 11999));
  CHECK(n.due(true, 12000));
  CHECK_FALSE(n.due(true, 12010));
  CHECK_FALSE(n.finished());
  CHECK(n.due(true, 20000));
  CHECK(n.finished());
  CHECK_FALSE(n.due(true, 60000));
}

TEST_CASE("leaving the window starts the wait again") {
  StartNotice n;
  n.due(true, 0);
  n.due(false, 1000);
  CHECK_FALSE(n.due(true, 5000));
  CHECK(n.due(true, 7000));
}

TEST_CASE("the greeting says when the reading of dialogue is off") {
  const auto words = ModText::load(std::filesystem::path(FTA_ROOT) / "text", Lang::Pt);
  CHECK(greeting(words, true) == "Fully Accessible Throttling carregado.");
  CHECK(greeting(words, false) == "Fully Accessible Throttling carregado. Leitura de diálogos desligada.");
}
