#include "core/describer.h"

#include <process.h>

#include <filesystem>
#include <fstream>

#include "doctest.h"

namespace {
struct Scene {
  ModText text;
  Describer d{text};
  Scene() {
    const auto folder = std::filesystem::temp_directory_path() / ("ftaccess_test_describer" + std::to_string(_getpid()));
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "scenes.pt.txt") << "film.boom.0 = It begins.\nfilm.boom.1500 = A car.\nfilm.boom.9000 = Smoke.\nfilm.boom.short = The car again.\nfilm.long.0 = One.\nfilm.long.3000 = Two.\nfilm.introd_8.0 = A sky.\n"
                                               "voice.808CE7.0 = He turns.\nroom.51-96.500 = The gang.\n";
    text = ModText::load(folder, Lang::Pt, "scenes.");
    REQUIRE(text.all().size() == 9);
  }
  // "time text" for everything told until then, looking every tenth of a second.
  std::vector<std::string> until(int64_t end, bool free = false) {
    std::vector<std::string> all;
    for (; t <= end; t += 100)
      if (auto s = d.update(t, free)) all.push_back(std::to_string(t) + " " + *s);
    return all;
  }
  int64_t t = 0;
};
using Told = std::vector<std::string>;
}  // namespace

TEST_CASE_FIXTURE(Scene, "a line waits for its moment") {
  d.event("film.boom", 0);
  CHECK(until(10000) == Told{"200 It begins.", "1500 A car.", "9000 Smoke."});
}

TEST_CASE_FIXTURE(Scene, "a film that is over in a blink, as when a game is loaded, is not described, and not taken as seen") {
  d.event("film.boom", 0);
  CHECK_FALSE(d.update(20, false));
  d.film_over(40);
  CHECK(until(10000).empty());
  d.event("film.boom", t);
  CHECK(until(t + 1000) == Told{"10300 It begins."});
}

TEST_CASE_FIXTURE(Scene, "an event nobody has described is silent") {
  d.event("film.other", 0);
  d.event("film", 0);
  CHECK(until(10000).empty());
}

TEST_CASE_FIXTURE(Scene, "a line waits until the character stops speaking") {
  d.event("voice.808CE7", 0), d.voice(40, 0);  // about 2.6 seconds
  CHECK(until(10000) == Told{"2600 He turns."});
  t = 20000;
  d.event("voice.808CE7", t), d.voice(40, t);
  until(20500);
  d.skipped();
  CHECK(until(30000) == Told{"20600 He turns."});
}

TEST_CASE_FIXTURE(Scene, "a line that is too late is dropped") {
  d.event("film.boom", 0), d.voice(100, 0);  // until 6500: 1500 is 5 seconds late
  CHECK(until(10000) == Told{"9000 Smoke."});
}

TEST_CASE_FIXTURE(Scene, "after a long line of the character, its description is not too late") {
  d.voice(100, 0), d.event("voice.808CE7", 0);  // the game's order: the character is heard until 6500
  CHECK(until(20000) == Told{"6500 He turns."});
  d.reset(), d.voice(100, t), d.event("voice.808CE7", t);
  const auto spoken = t;
  until(t + 6000), d.voice(100, t);  // the next character begins at once and is long too
  CHECK(until(spoken + 30000).empty());
}

TEST_CASE_FIXTURE(Scene, "an event seen before is told in short, if it has a short text") {
  d.event("film.boom", 0);
  until(10000);
  d.film_over(t), d.event("film.boom", t);
  CHECK(until(30000) == Told{"10300 The car again."});
  d.event("room.51-96", t);
  until(40000);
  d.event("room.51-96", t);
  CHECK(until(50000).size() == 1);
  d.reset(), d.event("film.boom", t);
  CHECK(until(70000).size() == 3);
}

TEST_CASE_FIXTURE(Scene, "the end of a film, or having the controls back, ends the description") {
  d.event("film.boom", 0);
  until(2500);
  d.film_over(t);
  CHECK(until(20000).empty());
  d.reset(), d.event("film.boom", t);
  until(t + 2500);
  CHECK(until(40000, true).empty());
  CHECK(until(60000).empty());
}

TEST_CASE_FIXTURE(Scene, "a film's end does not drop what another event has to tell") {
  d.event("film.boom", 0);
  until(8000);
  d.film_over(t), d.event("room.51-96", t);
  CHECK(until(12000) == Told{"8600 The gang."});
  d.event("room.51-96", t), d.film_over(t);
  CHECK(until(20000).size() == 1);
}

TEST_CASE_FIXTURE(Scene, "what a place shows is not told in the next one") {
  d.event("room.51-96", 0);
  until(200);
  d.event("room.96-20", 300);
  CHECK(until(3000).empty());
}

TEST_CASE_FIXTURE(Scene, "a film does not wait for what was seen before it") {
  d.event("voice.808CE7", 0), d.event("room.51-96", 0);
  d.event("film.boom", 100);
  t = 100;
  CHECK(until(5000) == Told{"300 It begins.", "1600 A car."});
}

TEST_CASE_FIXTURE(Scene, "a scene shorter than its line still gets its first one") {
  d.event("film.boom", 0), d.voice(20, 0);
  d.film_over(900);
  CHECK(until(20000, true) == Told{"1300 It begins."});
}

TEST_CASE_FIXTURE(Scene, "what was said last is kept") {
  CHECK(d.last().empty());
  d.event("film.boom", 0);
  until(2000);
  CHECK(d.last() == "A car.");
  d.film_over(t), until(3000, true);
  CHECK(d.last() == "A car.");
}

TEST_CASE_FIXTURE(Scene, "skipping the scene ends its description") {
  d.voice(100, 0), d.event("voice.808CE7", 0), d.event("film.boom", 0);
  until(1000);
  d.scene_skipped();
  CHECK(until(20000).empty());
}

TEST_CASE_FIXTURE(Scene, "what was never told is not told in short") {
  d.event("film.boom", 0), d.voice(200, 0);
  until(3000), d.film_over(t);
  CHECK(until(20000).empty());
  d.event("film.boom", t);
  CHECK(until(22000) == Told{"20300 It begins.", "21600 A car."});
}

TEST_CASE_FIXTURE(Scene, "a very short word of a character takes its time too") {
  d.event("voice.808CE7", 0), d.voice(3, 0);
  CHECK(until(5000) == Told{"1000 He turns."});
}

TEST_CASE_FIXTURE(Scene, "what was told of a film is not told again, and what was not is") {
  d.event("film.long", 0);
  until(1000);
  d.scene_skipped(), d.film_over(t), d.event("film.long", t);
  CHECK(until(9000) == Told{"4100 Two."});
  d.film_over(t), d.event("film.long", t);
  CHECK(until(20000).empty());
}

TEST_CASE_FIXTURE(Scene, "a new game begins with everything untold") {
  d.event("film.introd_8", 0), until(1000), d.film_over(t);
  d.event("film.long", t), until(9000), d.film_over(t);
  d.event("film.introd_8", t), d.film_over(t + 40);  // a game is loaded
  until(t + 1000);
  d.event("film.long", t);
  CHECK(until(20000).empty());
  d.film_over(t), d.event("film.introd_8", t);
  CHECK(until(22000).size() == 1);
  d.film_over(t), d.event("film.long", t);
  CHECK(until(30000).size() == 2);
}

TEST_CASE_FIXTURE(Scene, "after a change of language, what waits and what is repeated are in the new one") {
  d.event("film.boom", 0);
  CHECK(until(1000) == Told{"200 It begins."});
  const auto folder = std::filesystem::temp_directory_path() / ("ftaccess_test_describer" + std::to_string(_getpid()));
  std::ofstream(folder / "scenes.fr.txt") << "film.boom.0 = Ça commence.\nfilm.boom.1500 = Une voiture.\n";
  text = ModText::load(folder, Lang::Fr, "scenes.");
  CHECK(d.last() == "Ça commence.");
  CHECK(until(2000) == Told{"1500 Une voiture."});
}
