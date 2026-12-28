#include <string>
#include <vector>

#include "core/speech_queue.h"
#include "doctest.h"

using enum Priority;

namespace {
void check(std::optional<Output> out, const char* text, bool interrupt) {
  REQUIRE(out);
  CHECK(out->text == text);
  CHECK(out->interrupt == interrupt);
}
const std::string kLong(50, 'a');  // 3000 ms at 60 ms per character
}  // namespace

TEST_CASE("nothing waiting, nothing said") {
  SpeechQueue q;
  CHECK_FALSE(q.next(0));
  q.push(Event, "", 0);
  CHECK_FALSE(q.next(0));
}

TEST_CASE("a warning cuts into dialogue at once") {
  SpeechQueue q;
  q.push(Dialogue, kLong, 0);
  check(q.next(0), kLong.c_str(), false);
  q.push(Warning, "Booster!", 100);
  check(q.next(100), "Booster!", true);
}

TEST_CASE("a second warning cuts into the first") {
  SpeechQueue q;
  q.push(Warning, "In reach.", 0);
  check(q.next(0), "In reach.", false);
  q.push(Warning, "Out of reach.", 50);
  check(q.next(50), "Out of reach.", true);
}

TEST_CASE("only the newest warning is said") {
  SpeechQueue q;
  q.push(Warning, "In reach.", 0);
  q.push(Warning, "Out of reach.", 1);
  check(q.next(2), "Out of reach.", false);
  CHECK_FALSE(q.next(5000));
}

TEST_CASE("an event waits for the dialogue to end") {
  SpeechQueue q;
  q.push(Dialogue, kLong, 0);
  q.next(0);
  q.push(Event, "Ramp.", 1000);
  CHECK_FALSE(q.next(2999));
  check(q.next(3000), "Ramp.", false);
}

TEST_CASE("short lines are given at least 600 ms") {
  SpeechQueue q;
  q.push(Dialogue, "No.", 0);
  q.next(0);
  q.push(Dialogue, "Yes.", 10);
  CHECK_FALSE(q.next(599));
  check(q.next(600), "Yes.", false);
}

TEST_CASE("the time is counted in letters, not bytes") {
  SpeechQueue q;
  std::string twenty;
  for (int i = 0; i < 20; i++) twenty += "ã";
  q.push(Dialogue, twenty, 0);
  q.next(0);
  q.push(Dialogue, "Yes.", 10);
  CHECK_FALSE(q.next(1199));
  CHECK(q.next(1200));
}

TEST_CASE("the player's own speech rate is used") {
  SpeechQueue q(20);
  q.push(Dialogue, kLong, 0);
  q.next(0);
  q.push(Dialogue, "Yes.", 10);
  CHECK_FALSE(q.next(999));
  CHECK(q.next(1000));
}

TEST_CASE("the most important comes first, then the oldest") {
  SpeechQueue q;
  q.push(Description, "description", 0);
  q.push(Event, "event", 0);
  q.push(Dialogue, "dialogue one", 0);
  q.push(Dialogue, "dialogue two", 0);
  q.push(Warning, "warning", 0);
  int64_t t = 0;
  for (auto text : {"warning", "dialogue one", "dialogue two", "event", "description"}) check(q.next(t), text, false), t += 720;
}

TEST_CASE("the game repeating a line at once does not repeat it aloud") {
  SpeechQueue q;
  q.push(Dialogue, "Hey.", 0);
  q.push(Dialogue, "Hey.", 100);
  CHECK(q.next(100));
  CHECK_FALSE(q.next(5000));
}

TEST_CASE("the same short answer to quick clicks is spoken each time") {
  SpeechQueue q;
  int said = 0;
  for (int i = 0; i < 6; i++) {
    q.push(Dialogue, "Nope.", i * 900);
    if (q.next(i * 900)) said++;
  }
  CHECK(said == 6);
}

TEST_CASE("the same line said again later is spoken again") {
  SpeechQueue q;
  q.push(Dialogue, "Hey.", 0);
  CHECK(q.next(0));
  q.push(Dialogue, "Hey.", 2000);
  CHECK(q.next(2000));
}

TEST_CASE("an old event is dropped, old dialogue and descriptions are not") {
  SpeechQueue q;
  q.push(Event, "old", 0);
  q.push(Description, "description", 0);
  q.push(Dialogue, "dialogue", 0);
  check(q.next(3001), "dialogue", false);
  check(q.next(9000), "description", false);
  CHECK_FALSE(q.next(20000));
}

TEST_CASE("what a cutscene shows is dropped when its picture is gone") {
  SpeechQueue q;
  q.push(Priority::Scene, "gone", 0);
  q.push(Dialogue, "dialogue", 0);
  check(q.next(0), "dialogue", false);
  CHECK_FALSE(q.next(3001));
  q.push(Priority::Scene, "seen", 4000);
  q.push(Event, "event", 4000);
  check(q.next(4000), "event", false);
  check(q.next(6900), "seen", false);
  q.push(Priority::Scene, "covered by a menu", 9000);
  q.push(Priority::Menu, "menu", 9000);
  check(q.next(9000), "menu", true);
  CHECK_FALSE(q.next(11000));
}

TEST_CASE("with dialogue off, everything else still comes") {
  SpeechQueue q;
  q.push(Dialogue, "waiting", 0);
  q.set_dialogue(false);
  q.push(Dialogue, "new", 0);
  q.push(Event, "event", 0);
  check(q.next(0), "event", false);
  CHECK_FALSE(q.next(5000));
  q.set_dialogue(true);
  q.push(Dialogue, "back", 6000);
  check(q.next(6000), "back", false);
}

TEST_CASE("clear forgets what waits and what is being said") {
  SpeechQueue q;
  q.push(Dialogue, kLong, 0);
  q.next(0);
  q.push(Dialogue, "waiting", 0);
  q.clear();
  CHECK_FALSE(q.next(1));
  q.push(Event, "new", 1);
  CHECK(q.next(1));
}

namespace {
struct FakeBackend : SpeechBackend {
  bool works = false;
  std::vector<std::string> spoken;
  int silences = 0;
  void silence() override { silences++; }
  bool speak(const std::string& text, bool) override {
    if (works) spoken.push_back(text);
    return works;
  }
};
}  // namespace

TEST_CASE("a line is kept until the screen reader is there") {
  FakeBackend backend;
  Speaker speaker(backend);
  speaker.queue.push(Dialogue, "Hello.", 0);
  CHECK_FALSE(speaker.tick(0));
  backend.works = true;
  CHECK_FALSE(speaker.tick(1999));  // tried again only every 2 seconds
  auto said = speaker.tick(2000);
  REQUIRE(said);
  CHECK(said->text == "Hello.");
  CHECK(backend.spoken == std::vector<std::string>{"Hello."});
  CHECK_FALSE(speaker.tick(9000));
}

TEST_CASE("lines said while there was no speech at all do not pile up") {
  FakeBackend backend;
  Speaker speaker(backend);
  for (int i = 0; i < 100; i++) speaker.queue.push(Dialogue, "line " + std::to_string(i), i * 1000), speaker.tick(i * 1000);
  backend.works = true;
  for (int i = 0; i < 100; i++) speaker.tick(102000 + i * 1000);
  CHECK(backend.spoken == std::vector<std::string>{"line 99"});
}

TEST_CASE("the menu item just reached cuts off the one before and any dialogue") {
  SpeechQueue q;
  q.push(Priority::Dialogue, "Uma fala bem comprida do jogo", 0);
  q.next(0);
  q.push(Priority::Menu, "Retomar", 100);
  auto a = q.next(100);
  REQUIRE(a);
  CHECK(a->interrupt);
  q.push(Priority::Menu, "Novo jogo", 200);
  q.push(Priority::Menu, "Sair", 210);
  auto b = q.next(220);
  REQUIRE(b);
  CHECK(b->text == "Sair");
  CHECK(b->interrupt);
  CHECK_FALSE(q.next(5000));
}

TEST_CASE("a menu item waits for a warning to end") {
  SpeechQueue q;
  q.push(Priority::Warning, "Leitura ligada", 0);
  q.next(0);
  q.push(Priority::Menu, "Sair", 100);
  CHECK_FALSE(q.next(200));
  auto a = q.next(2000);
  REQUIRE(a);
  CHECK(a->text == "Sair");
  CHECK_FALSE(a->interrupt);
}

TEST_CASE("a menu item does not wait for a voice slower than the estimate") {
  SpeechQueue q;
  q.push(Priority::Menu, "Novo jogo", 0);
  q.next(0);
  q.push(Priority::Menu, "Sair", 5000);
  auto a = q.next(5000);
  REQUIRE(a);
  CHECK(a->interrupt);
}

TEST_CASE("skipping a line in the game drops it here too, and the next one does not wait") {
  SpeechQueue q;
  q.push(Priority::Dialogue, "Uma fala bem longa que ainda está sendo lida.", 0);
  q.next(0);
  q.push(Priority::Dialogue, "Outra.", 100);
  q.push(Priority::Event, "Bar", 100);
  q.cut(Priority::Dialogue, 100);
  auto a = q.next(110);
  REQUIRE(a);
  CHECK(a->text == "Bar");
  CHECK(a->interrupt);
}

TEST_CASE("skipping does not cut anything but dialogue") {
  SpeechQueue q;
  q.push(Priority::Event, "Um acontecimento que ainda está sendo lido", 0);
  q.next(0);
  q.push(Priority::Event, "Bar", 100);
  q.cut(Priority::Dialogue, 100);
  CHECK_FALSE(q.next(110));
}

TEST_CASE("moving in a list drops a longer text that was still waiting") {
  SpeechQueue q;
  q.push(Priority::Dialogue, "Uma fala.", 0);
  q.next(0);
  q.push(Priority::Description, "4 opções. Um", 10);
  q.push(Priority::Menu, "Dois", 20);
  CHECK(q.next(20)->text == "Dois");
  CHECK_FALSE(q.next(9000));
}

TEST_CASE("a long page is not waited for once its menu has closed") {
  SpeechQueue q;
  q.push(Priority::Menu, std::string(600, 'a'), 0);
  q.next(0);
  q.cut(Priority::Menu, 100);
  q.push(Priority::Event, "Bar", 500);
  auto a = q.next(500);
  REQUIRE(a);
  CHECK(a->text == "Bar");
  CHECK(a->interrupt);
}

TEST_CASE("where Ben has arrived is still said after a long dialogue, but only the last place") {
  SpeechQueue q;
  q.push(Priority::Dialogue, std::string(100, 'a'), 0);
  q.next(0);
  q.push(Priority::Place, "Bar", 100);
  q.push(Priority::Place, "Estrada", 200);
  auto a = q.next(9000);
  REQUIRE(a);
  CHECK(a->text == "Estrada");
  CHECK_FALSE(q.next(20000));
}

TEST_CASE("a shout is said once, and an old one is dropped") {
  SpeechQueue q;
  q.push(Priority::Shout, "Rrrrr!", 0);
  CHECK(q.next(0)->text == "Rrrrr!");
  CHECK_FALSE(q.next(5000));
  q.push(Priority::Shout, "Rrrrr!", 6000);
  CHECK_FALSE(q.next(7501));
}

TEST_CASE("a shout does not hold back an event, a warning or what the player asks for") {
  for (Priority p : {Priority::Event, Priority::Menu, Priority::Warning}) {
    SpeechQueue q;
    q.push(Priority::Shout, "a long shout that goes on and on and on", 0);
    q.next(0);
    q.push(p, "now", 100);
    const auto out = q.next(100);
    REQUIRE(out);
    CHECK(out->text == "now");
    CHECK(out->interrupt);
  }
}

TEST_CASE("a shout waits for an event, and a second shout for the first") {
  SpeechQueue q;
  q.push(Priority::Shout, "first shout of all", 0);
  q.push(Priority::Event, "Opponent down.", 0);
  CHECK(q.next(0)->text == "Opponent down.");
  CHECK_FALSE(q.next(100));
  CHECK(q.next(900)->text == "first shout of all");
  q.push(Priority::Shout, "second", 1000);
  CHECK_FALSE(q.next(1000));
}

TEST_CASE("with dialogue off there are no shouts either") {
  SpeechQueue q;
  q.push(Priority::Shout, "one", 0);
  q.set_dialogue(false);
  q.push(Priority::Shout, "two", 0);
  CHECK_FALSE(q.next(0));
}

TEST_CASE("what stays true is still said after a long dialogue, and each of it") {
  SpeechQueue q;
  q.push(Priority::Dialogue, std::string(200, 'a'), 0);
  q.next(0);
  q.push(Priority::Change, "A rampa voltou.", 100);
  q.push(Priority::Change, "O cachorro entrou no carro.", 200);
  CHECK_FALSE(q.next(5000));
  auto a = q.next(12000);
  REQUIRE(a);
  CHECK(a->text == "A rampa voltou.");
  a = q.next(20000);
  REQUIRE(a);
  CHECK(a->text == "O cachorro entrou no carro.");
}

TEST_CASE("a newer event of the same kind takes the place of the one waiting") {
  SpeechQueue q;
  q.push(Event, "crash", 0, "crash");
  CHECK(q.next(0));
  q.push(Event, "up and to the left", 10, "turn");
  q.push(Event, "left border", 20, "border");
  q.push(Event, "straight up", 30, "turn");
  check(q.next(700), "left border", false);
  check(q.next(1500), "straight up", false);
  CHECK_FALSE(q.next(2900));
}

TEST_CASE("credits wait for everything else, and give way at once") {
  SpeechQueue q;
  q.push(Credits, kLong, 0);
  q.push(Scene, "A bike.", 0);
  check(q.next(0), "A bike.", false);
  check(q.next(700), kLong.c_str(), false);
  q.push(Dialogue, "Hey, Ben?", 1000);
  check(q.next(1000), "Hey, Ben?", true);
}

TEST_CASE("credits are not read when dialogue is off, nor long after they were shown") {
  SpeechQueue q;
  q.push(Credits, "Peter Chan", 0);
  CHECK_FALSE(q.next(16'000));
  q.push(Credits, "Peter Chan", 20'000);
  q.set_dialogue(false);
  CHECK_FALSE(q.next(20'000));
  q.push(Credits, "Peter Chan", 20'000);
  CHECK_FALSE(q.next(20'000));
}

TEST_CASE("a menu silences the credits") {
  SpeechQueue q;
  q.push(Credits, kLong, 0);
  q.next(0);
  q.push(Credits, "Peter Chan", 100);
  q.push(Menu, "Continue", 200);
  check(q.next(200), "Continue", true);
  CHECK_FALSE(q.next(5000));
}

TEST_CASE("in another room, what waited about the old one is dropped at once or soon") {
  SpeechQueue q;
  q.push(Dialogue, std::string(100, 'a'), 0);
  q.next(0);  // until 6000
  q.push(Description, "A tall gate.", 0);
  q.push(Place, "Gate.", 0);
  q.push(Change, "The dog is gone.", 0);
  q.moved(4000);
  check(q.next(6000), "The dog is gone.", false);
  CHECK_FALSE(q.next(9000));
}

TEST_CASE("a change in the old room is not told long after it") {
  SpeechQueue q;
  q.push(Dialogue, std::string(100, 'a'), 0);
  q.next(0);
  q.push(Change, "The dog is gone.", 0);
  q.moved(100);
  q.push(Change, "The ramp is tied.", 200);
  check(q.next(6000), "The ramp is tied.", false);
  CHECK_FALSE(q.next(9000));
}

TEST_CASE("what is cut falls silent, and nothing else does") {
  FakeBackend backend;
  backend.works = true;
  Speaker speaker(backend);
  speaker.queue.push(Dialogue, kLong, 0);
  speaker.tick(0);
  speaker.cut(Scene, 100);
  CHECK(backend.silences == 0);
  speaker.cut(Dialogue, 200);
  CHECK(backend.silences == 1);
  speaker.queue.push(Dialogue, "No.", 300);
  speaker.tick(300);
  speaker.cut(Dialogue, 5000);  // it has ended by itself
  CHECK(backend.silences == 1);
}
