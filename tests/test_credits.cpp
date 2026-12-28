#include "core/credits.h"
#include "doctest.h"

TEST_CASE("names that appear together are read as one line, in the order of the screen") {
  Credits c;
  c.add(5, "^f02Lead Artist", 1000);
  CHECK_FALSE(c.take(1000));
  c.add(6, "^f02Peter Chan", 1050);
  CHECK(c.take(1400) == "Lead Artist. Peter Chan");
  CHECK_FALSE(c.take(2000));
}

TEST_CASE("a name shown over many pictures is read once, and a heading that stays is not read again") {
  Credits c;
  for (int t = 1000; t < 4000; t += 100) {
    c.add(1, "^f02Starring", t);
    c.add(t < 2000 ? 2 : 3, t < 2000 ? "^f02Roy Conrad" : "^f02Mark Hamill", t);
    if (const auto page = c.take(t)) CHECK(*page == (t < 2000 ? "Starring. Roy Conrad" : "Mark Hamill"));
  }
  c.add(9, "^f02Mark Hamill", 4000);  // the same person again on the next page
  CHECK(c.take(4500) == "Mark Hamill");
}

TEST_CASE("lettering of other kinds and signs without words are left out") {
  Credits c;
  c.add(5000, "^f01EXIT", 0);
  CHECK_FALSE(c.take(500));
  c.add(36, "^f02Orchestral Composer", 1000);
  c.add(37, "^f02Music Producer", 1000);
  c.add(98, "^f02&", 1000);
  c.add(55, "^f02Scumm\x0f Programmed by", 1000);
  c.add(26, "^f023D Artists", 1000);
  CHECK(c.take(1500) == "Orchestral Composer. Music Producer. Scumm Programmed by. 3D Artists");
}

TEST_CASE("a heading that goes on in the next line stays one phrase") {
  Credits c;
  for (const char* text : {"Writer, Designer,", "and Project Leader", "Tim Schafer", "Voice Editor", "& Production", "Coordinator"}) c.add(0, text, 0);
  CHECK(c.take(500) == "Writer, Designer, and Project Leader. Tim Schafer. Voice Editor & Production. Coordinator");
}

TEST_CASE("in a list that rolls up, a name that is there twice is read twice") {
  Credits c;
  std::string all;
  for (int t = 0; t < 6000; t += 40) {  // one line of the screen every 80 ms, twelve lines from one text to the next
    const int up = t / 80;
    const char* texts[] = {"Horrace", "Bill Farmer", "Mavis", "Bill Farmer"};
    for (int i = 0; i < 4; i++)
      if (const int y = 190 + 12 * i - up; y < 190) c.add(0, texts[i], t, y);
    if (const auto page = c.take(t)) all += *page + "/";
  }
  CHECK(all == "Horrace/Bill Farmer/Mavis/Bill Farmer/");
}

TEST_CASE("nothing is left when the player leaves") {
  Credits c;
  c.add(1, "Roy Conrad", 0);
  c.stop();
  CHECK_FALSE(c.take(1000));
}

TEST_CASE("the menu's credits are read line by line, at the speed of speech, and begin again when opened again") {
  CreditsRoll roll({"In memory of Roy Conrad", "Full Throttle", "Remastered"});
  CHECK_FALSE(roll.next(false, 0));
  CHECK_FALSE(roll.next(true, 1000));  // the menu says its own name first, and would cut the line
  CHECK_FALSE(roll.next(true, 2400));
  CHECK(roll.next(true, 2500) == "In memory of Roy Conrad");
  CHECK_FALSE(roll.next(true, 3500));  // 23 letters: 1380 ms
  CHECK(roll.next(true, 3900) == "Full Throttle");
  CHECK_FALSE(roll.next(false, 4000));
  CHECK_FALSE(roll.next(true, 9000));
  CHECK(roll.next(true, 10500) == "In memory of Roy Conrad");
}

TEST_CASE("the credits' texts are found in the menu's file") {
  std::string file("\1\0\0\0\xffm\xbd\0\0In memory of Roy Conrad\0\0\0Say Oh\0\0Montr\xc3\xa9" "al\0-\0Thanks for Playing!\0\x02\0Later", 90);
  CHECK(credits_in_file({file.begin(), file.end()}) == std::vector<std::string>{"In memory of Roy Conrad", "Say Oh", "Montr\xc3\xa9" "al", "Thanks for Playing!"});
}

TEST_CASE("at the end of the game the names are read as the remastered game shows them") {
  const auto shown = [](const char* text) {
    Credits c;
    for (int t = 0; t < 200; t += 40) c.add_closing(text, t, 100);
    return c.take(500);
  };
  CHECK(shown("CONTRIBUTING") == "In memory of Roy Conrad. CONTRIBUTING");
  CHECK(shown("Ben") == "Ben Throttle");
  CHECK(shown("P.O. Box 426847") == "www.blueblack.com");
  CHECK_FALSE(shown("San Francisco, CA 94142-6847"));
  CHECK(shown("Peter Chan") == "Peter Chan");
}

TEST_CASE("the old lettering has other signs") {
  Credits c;
  c.add_closing("Except `Drop the Hammer` _1995", 0, 100);
  c.add_closing("Bego\xA4" "a Colomar", 0, 112);
  CHECK(c.take(500) == "Except \"Drop the Hammer\" ©1995. Begoña Colomar");
}

TEST_CASE("the last words are read once, and tell that the list is over") {
  Credits c;
  c.add_closing("Michele Harrell", 0, 100);
  CHECK_FALSE(c.ended());
  c.add_closing("The End", 0, 160);
  CHECK(c.ended());
  CHECK_FALSE(c.ended());
  CHECK(c.take(500) == "Michele Harrell. The End");
  c.add_closing("The End", 540, 172);  // the game draws them a line lower for a moment
  CHECK_FALSE(c.take(1000));
  c.stop();
  c.add_closing("The End", 90'000, 160);  // the game played to its end again
  CHECK(c.ended());
}

TEST_CASE("a name that ends in a full stop gets no second one") {
  Credits c;
  c.add(0, "Doyle Gilstrap, Jr.", 0);
  c.add(0, "Jim Davison", 0);
  CHECK(c.take(500) == "Doyle Gilstrap, Jr. Jim Davison");
}

TEST_CASE("titles in the letters of the Russian translation, some of which go on in the next line") {
  Credits c;
  c.letters(Letters::Russian);
  c.add(1, "^f02\xCA\xEE\xEC\xEF\xEE\xE7\xE8\xF2\xEE\xF0", 0);                                       // Композитор
  c.add(2, "^f02\xE8 \xEC\xF3\xE7\xFB\xEA\xE0\xEB\xFC\xED\xFB\xE9 \xEF\xF0\xEE\xE4\xFE\xF1\xE5\xF0", 0);  // и музыкальный продюсер
  c.add(3, "^f02Peter McConnell", 0);
  CHECK(c.take(500) == "Композитор и музыкальный продюсер. Peter McConnell");
}

TEST_CASE("the closing names keep their signs in every language") {
  Credits c;
  c.letters(Letters::Russian);
  c.add_closing("_1995 Espa\xA4ol", 0, 0);
  CHECK(c.take(500) == "©1995 Español");
}
