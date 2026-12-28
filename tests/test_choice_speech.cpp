#include <filesystem>

#include "core/choice_speech.h"
#include "doctest.h"

namespace {
struct Talk {
  ModText own = ModText::load(std::filesystem::path(FTA_ROOT) / "text", Lang::Pt);
  ChoiceSpeech speech;
  int64_t now = 0;
  Choices four{{"Eu consigo.", "Tempo livre.", "Aquele caminhão?", "Foi legal."}, 0};
  // As the mod's loop does it, long enough for anything to be said; joins what is said.
  std::string wait(const std::optional<Choices>& c, bool can = true, bool* can_wait = nullptr) {
    std::string all;
    for (int i = 0; i < 30; i++, now += 10)
      if (auto news = speech.update(c, can, own, now)) {
        all += (all.empty() ? "" : " / ") + news->text;
        if (can_wait) *can_wait = news->can_wait;
      }
    return all;
  }
};
}  // namespace

TEST_CASE_FIXTURE(Talk, "new choices are counted, and the highlighted one is read") {
  bool can_wait = false;
  CHECK(wait(four, true, &can_wait) == "4 opções. Eu consigo.");
  CHECK(can_wait);
  CHECK(wait(four).empty());
}

TEST_CASE_FIXTURE(Talk, "in the graphics of 1995, where the choices cannot be read, the way out is told once") {
  std::string all;
  for (int i = 0; i < 10; i++) all += wait(Choices{});
  CHECK(all == "Nos gráficos de 1995 as opções não são lidas. F1 muda de volta.");
  CHECK(wait(four) == "4 opções. Eu consigo.");
}

TEST_CASE_FIXTURE(Talk, "choices that take a moment to appear are not taken for the graphics of 1995") {
  now = 60000;
  wait(std::nullopt);
  CHECK(wait(Choices{}).empty());
  CHECK(wait(four) == "4 opções. Eu consigo.");
}

TEST_CASE_FIXTURE(Talk, "moving reads the line, at once") {
  wait(four);
  four.highlighted = 2;
  const auto news = speech.update(four, true, own, now);
  REQUIRE(news);
  CHECK(news->text == "Aquele caminhão?");
  CHECK_FALSE(news->can_wait);
}

TEST_CASE_FIXTURE(Talk, "nothing is said while the game takes no keys") {
  CHECK(wait(four, false).empty());
  CHECK(wait(four) == "4 opções. Eu consigo.");
}

TEST_CASE_FIXTURE(Talk, "the same choices after an answer are not counted again") {
  wait(four);
  wait(four, false);
  CHECK(wait(four) == "Eu consigo.");
}

TEST_CASE_FIXTURE(Talk, "changed choices are counted again") {
  wait(four);
  wait(four, false);
  four.lines[2] = "Preciso de carona.";
  CHECK(wait(four) == "4 opções. Eu consigo.");
}

TEST_CASE_FIXTURE(Talk, "old lines still on the screen for a moment are not read") {
  wait(four);
  wait(four, false);
  CHECK_FALSE(speech.update(four, true, own, now));
  Choices one{{"Tchau."}, 0};
  now += 20;
  CHECK(wait(one) == "1 opção. Tchau.");
}

TEST_CASE_FIXTURE(Talk, "another conversation starts anew, and none is silent") {
  wait(four);
  CHECK(wait({}).empty());
  CHECK(wait(four) == "4 opções. Eu consigo.");
  CHECK(wait(Choices{}).empty());
}

TEST_CASE_FIXTURE(Talk, "with no line highlighted there is still a count") {
  four.highlighted.reset();
  CHECK(wait(four) == "4 opções");
  four.highlighted = 1;
  CHECK(wait(four) == "Tempo livre.");
}
