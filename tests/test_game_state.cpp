#include "doctest.h"
#include "game/addresses.h"
#include "game/game_state.h"
#include "scenes/stadium_watch.h"
#include "fake_memory.h"
#include "scenes/ramp_watch.h"

namespace {
void put_rider(FakeMemory& m, uint32_t record, int damage, int max_damage, int x, int weapon) {
  m.put<int32_t>(record + 0x00, damage);
  m.put<int32_t>(record + 0x04, max_damage);
  m.put<int32_t>(record + 0x1C, x);
  m.put<int32_t>(record + 0x5C, weapon);
}

FakeMemory a_fight() {
  FakeMemory m;
  put_rider(m, 0xa60c98, 10, 250, 100, 6);
  put_rider(m, 0xa61d00, 20, 900, 240, 0);
  m.put<int32_t>(0xa61fe0, 8);
  m.put<int32_t>(addr::kRoom, 13);
  m.put<int32_t>(addr::kRoadScene, 13);
  return m;
}
}  // namespace

TEST_CASE("the current room is read") {
  FakeMemory m;
  m.put<int32_t>(0xb148e0, 28);
  CHECK(GameState(m).room() == 28);
}

TEST_CASE("what the game asks on the screen is read until it is answered") {
  FakeMemory m;
  GameState gs(m);
  CHECK(gs.asked().empty());
  const std::string question = "Are you sure you want to win the derby? (Y/N)";
  for (uint32_t i = 0; i < 200; i++) m.put<char>(0xaf9e98 + i, i < question.size() ? question[i] : 0);
  CHECK(gs.asked() == question);
  m.put<char>(0xaf9e98, 0);  // the game only empties its beginning
  CHECK(gs.asked().empty());
  for (uint32_t i = 0; i < 200; i++) m.put<char>(0xaf9e98 + i, 'x');
  CHECK(gs.asked().size() == 199);
}

TEST_CASE("unreadable memory gives nothing") {
  FakeMemory m;
  GameState gs(m);
  CHECK_FALSE(gs.room());
  CHECK_FALSE(gs.var(404));
  CHECK_FALSE(gs.actor(1));
  CHECK_FALSE(gs.fight());
}

TEST_CASE("script variables are signed 16-bit") {
  FakeMemory m;
  m.put<uint32_t>(0xb14214, 0x01000000);  // a run-time pointer
  m.put<uint16_t>(0x01000000 + 404 * 2, 0xFFFF);
  CHECK(GameState(m).var(404) == -1);
}

TEST_CASE("a negative script variable number is refused") {
  FakeMemory m;
  m.put<uint32_t>(0xb14214, 0x01000000);
  m.put<uint16_t>(0x01000000 - 2, 5);
  CHECK_FALSE(GameState(m).var(-1));
}

TEST_CASE("an actor's room and place are read") {
  FakeMemory m;
  m.put<uint8_t>(0xb13ca0 + 3, 54);
  m.put<int16_t>(0xb13c20 + 6, 320);
  m.put<int16_t>(0xb13be0 + 6, -5);
  auto a = GameState(m).actor(3);
  REQUIRE(a);
  CHECK(a->id == 3);
  CHECK(a->room == 54);
  CHECK(a->x == 320);
  CHECK(a->y == -5);
}

TEST_CASE("both riders of a fight are read") {
  auto m = a_fight();
  auto f = GameState(m).fight();
  REQUIRE(f);
  CHECK(f->rider == 8);
  CHECK(f->ben.damage == 10);
  CHECK(f->ben.x == 100);
  CHECK(f->ben.weapon == 6);
  CHECK(f->foe.max_damage == 900);
  CHECK(f->foe.x == 240);
}

TEST_CASE("only the fighting parts of a ride are a fight") {
  auto m = a_fight();
  for (int scene : {3, 13, 21}) {
    m.put<int32_t>(addr::kRoadScene, scene);
    CHECK(GameState(m).fight());
  }
  for (int scene : {0, 1, 17, 8}) {  // a rider may already be in sight
    m.put<int32_t>(addr::kRoadScene, scene);
    CHECK_FALSE(GameState(m).fight());
  }
}

TEST_CASE("away from the road there is no fight, whatever is left in memory") {
  auto m = a_fight();
  m.put<int32_t>(addr::kRoom, 91);
  CHECK_FALSE(GameState(m).fight());
}

TEST_CASE("no opponent means no fight") {
  auto m = a_fight();
  m.put<int32_t>(0xa61d04, 0);
  CHECK_FALSE(GameState(m).fight());
}

TEST_CASE("a rider number outside 0 to 8 means no fight") {
  auto m = a_fight();
  m.put<int32_t>(0xa61fe0, 9);
  CHECK_FALSE(GameState(m).fight());
  m.put<int32_t>(0xa61fe0, -1);
  CHECK_FALSE(GameState(m).fight());
}

TEST_CASE("only the known build is supported") {
  CHECK(is_supported_build(0x59827c66, 0x7c7000));
  CHECK_FALSE(is_supported_build(0x59827c67, 0x7c7000));
  CHECK_FALSE(is_supported_build(0x59827c66, 0x7c8000));
}

namespace {
// Script table 470 as the game stores it: the variable holds a table number,
// a directory holds the pointer, and the values follow a 20-byte header.
FakeMemory with_table(int type, int row_length, int rows) {
  FakeMemory m;
  m.put<uint32_t>(0xb14214, 0x01000000);
  m.put<int16_t>(0x01000000 + 470 * 2, 9);
  m.put<uint32_t>(0xb149c0 + 7 * 4, 0x02000000);
  m.put<uint32_t>(0x02000000 + 9 * 4, 0x03000000);
  m.put<int32_t>(0x03000008, type);
  m.put<int32_t>(0x0300000C, row_length);
  m.put<int32_t>(0x03000010, rows);
  return m;
}
}  // namespace

TEST_CASE("a value in a script table is read") {
  auto m = with_table(5, 11, 1);
  m.put<int16_t>(0x03000014 + 6 * 2, -20);
  CHECK(GameState(m).table(470, 6) == -20);
}

TEST_CASE("a two-way script table is read by row and column") {
  auto m = with_table(5, 4, 3);
  m.put<int16_t>(0x03000014 + (2 * 4 + 1) * 2, 77);
  CHECK(GameState(m).table(470, 2, 1) == 77);
}

TEST_CASE("a table of bytes is read") {
  auto m = with_table(4, 11, 1);
  m.put<uint8_t>(0x03000014 + 3, 200);
  CHECK(GameState(m).table(470, 3) == 200);
}

TEST_CASE("reading past the end of a script table gives nothing") {
  auto m = with_table(5, 4, 1);
  m.put<int16_t>(0x03000014 + 4 * 2, 1);
  CHECK_FALSE(GameState(m).table(470, 4));
  CHECK_FALSE(GameState(m).table(470, 1, 0));
  CHECK_FALSE(GameState(m).table(470, -1));
}

TEST_CASE("a table the game has not made yet gives nothing") {
  auto m = with_table(5, 11, 1);
  m.put<int16_t>(0x01000000 + 470 * 2, 0);
  CHECK_FALSE(GameState(m).table(470, 1));
}

TEST_CASE("script flags are read") {
  FakeMemory m;
  m.put<uint32_t>(0xb14210, 0x01000000);
  m.put<uint8_t>(0x01000000 + 198 / 8, 1 << (198 % 8));
  CHECK(GameState(m).flag(198) == true);
  CHECK(GameState(m).flag(197) == false);
  CHECK_FALSE(GameState(m).flag(500));
}

TEST_CASE("an object's class is read, counted from 1") {
  FakeMemory m;
  m.put<uint32_t>(0xb14224, 0x01000000);
  m.put<uint32_t>(0x01000000 + 6 * 4, 1u << 18);
  CHECK(GameState(m).has_class(6, 19) == true);
  CHECK(GameState(m).has_class(6, 18) == false);
  CHECK_FALSE(GameState(m).has_class(6, 33));
}

namespace {
constexpr uint32_t kShot = 0x5000000, kList = 0x5100000, kClasses = 0x5200000, kCarried = 0x5300000, kOwnersAt = 0x5400000, kVars = 0x5500000;

struct FakeRoom : FakeMemory {
  int spots = 0;
  FakeRoom() {
    put<uint32_t>(addr::kSnapshotFresh, 1);
    put<uint32_t>(addr::kSnapshotNew, kShot);
    put<uint32_t>(addr::kSnapshotOld, 0);
    put<uint32_t>(kShot + addr::kHotspots, kList);
    put<uint32_t>(kShot + addr::kHotspotCount, 0);
    put<uint8_t>(kShot + addr::kInControl, 1);
    put<uint32_t>(addr::kClassesPointer, kClasses);
    put<uint32_t>(addr::kVarsPointer, kVars);
    put<int16_t>(kVars + 2 * 55, 20);
    put<int16_t>(kVars + 2 * 314, 1);
  }
  void put_table(int var, std::initializer_list<int> values) {
    const uint32_t directory = 0x5600000, at = 0x5700000;
    put<uint32_t>(addr::kTableDirectory, directory);
    put<int16_t>(kVars + 2 * var, 9);
    put<uint32_t>(directory + 4 * 9, at);
    const int head[] = {5, (int)values.size(), 1};
    uint32_t to = at + addr::kTableHeader;
    for (int h : head) put<int32_t>(to, h), to += 4;
    for (int v : values) put<int16_t>(to, (int16_t)v), to += 2;
  }
  void spot(int id, int x, int y, int w, int h, bool touch, std::string name, uint32_t classes = 0) {
    const uint32_t at = kList + spots++ * addr::kHotspotSize;
    for (uint32_t i = 0; i < addr::kHotspotSize; i++) put<uint8_t>(at + i, 0);
    put<int16_t>(at, (int16_t)id);
    const int place[] = {x, y, w, h};
    for (int i = 0; i < 4; i++) put<int16_t>(at + 6 + 2 * i, (int16_t)place[i]);
    put<uint8_t>(at + 0x13, touch);
    put<uint8_t>(at + addr::kHotspotHidden, 255);
    for (size_t i = 0; i < name.size(); i++) put<char>(at + 0x14 + (uint32_t)i, name[i]);
    put<uint32_t>(kClasses + 4 * id, classes);
    put<uint32_t>(kShot + addr::kHotspotCount, spots);
  }
};
}  // namespace

TEST_CASE("the way to the turnstile ends inside it, where the toy car goes through") {
  FakeRoom m;
  m.spot(297, 48, 32, 64, 136, true, "Turnstile");
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].middle() == 80);
  CHECK(all[0].y + all[0].height == 135);
}

TEST_CASE("a thing's look is the state it is drawn in") {
  FakeRoom m;
  m.spot(364, 248, 96, 24, 64, true, "Lamp lever");
  m.put<uint8_t>(kList + addr::kHotspotHidden, 2);
  m.spot(339, 96, 128, 16, 8, true, "Floor safe");
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 2);
  CHECK(all[0].look == 2);
  CHECK_FALSE(all[1].look);
}

TEST_CASE("a thing without a place in the picture is not told") {
  FakeRoom m;
  m.spot(344, 0, 0, 0, 0, true, "Key card");
  m.spot(339, 96, 128, 16, 8, true, "Floor safe");
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].id == 339);
}

TEST_CASE("a thing is drawn unless its state says it is hidden") {
  FakeRoom m;
  m.spot(554, 80, 48, 128, 96, false, "");
  m.spot(545, 128, 48, 144, 80, false, "Truck");
  m.put<uint8_t>(kList + addr::kHotspotHidden, 1);
  CHECK(GameState(m).drawn() == std::vector{554});
}

TEST_CASE("the things of the room are those that can be touched") {
  FakeRoom m;
  m.spot(183, 0, 8, 120, 40, true, "Sign");
  m.spot(189, 0, 0, 24, 24, false, "Forks");
  m.spot(185, 296, 0, 24, 200, true, "", 1u << 27);
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 2);
  CHECK(all[0] == Thing{183, 0, 8, 120, 40, "Sign"});
  CHECK(all[1] == Thing{185, 296, 0, 24, 200, "", true, ExitWay::Right});
}

TEST_CASE("two exits that are one and the same way are one thing, and an exit that leads nowhere is none") {
  FakeRoom m;
  m.spot(131, 216, 16, 40, 32, true, "melnweed-gas-gate-door", 1u << 27);
  m.spot(132, 256, 16, 40, 32, true, "melnweed-gas-gate-door-2", 1u << 27);
  m.spot(543, 144, 176, 336, 24, true, "", 1u << 27);
  auto all = GameState(m).things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].id == 131);
}

TEST_CASE("the two roads out of the town are ways out: the room's own script answers for them") {
  FakeRoom m;
  m.spot(129, 80, 8, 80, 40, true, "", 1u << 27);
  m.spot(136, 296, 24, 24, 56, true, "", 1u << 27);
  m.spot(511, 280, 0, 40, 56, true, "", 1u << 27);
  CHECK(GameState(m).things().size() == 3);
}

TEST_CASE("the second of two like exits is there when the first is not") {
  FakeRoom m;
  m.spot(131, 216, 16, 40, 32, false, "melnweed-gas-gate-door", 1u << 27);
  m.spot(132, 256, 16, 40, 32, true, "melnweed-gas-gate-door-2", 1u << 27);
  REQUIRE(GameState(m).things().size() == 1);
  CHECK(GameState(m).things()[0].id == 132);
}

TEST_CASE("the motorcycle in the workshop is one thing, though the game cuts it in three") {
  FakeRoom m;
  m.spot(110, 80, 64, 48, 40, true, "Bike");
  m.spot(112, 104, 88, 56, 48, true, "Bike");
  m.spot(113, 160, 88, 32, 48, true, "Bike");
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].id == 110);
}

TEST_CASE("the overturned trailer is one thing, though the game cuts it in two") {
  FakeRoom m;
  m.spot(549, 184, 88, 72, 32, true, "Semitrailer");
  m.spot(550, 136, 48, 136, 48, true, "Semitrailer");
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].id == 550);
}

TEST_CASE("the ramp at the curve is there to be used") {
  FakeRoom m;
  m.spot(258, 120, 120, 48, 32, true, "Ramp");
  m.spot(262, 72, 120, 96, 24, true, "Bike");
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 2);
  CHECK(all[0].hands_first);
  CHECK_FALSE(all[1].hands_first);
}

TEST_CASE("the older snapshot serves while there is no new one") {
  FakeRoom m;
  m.spot(183, 0, 8, 120, 40, true, "Sign");
  m.put<uint32_t>(addr::kSnapshotFresh, 0);
  m.put<uint32_t>(addr::kSnapshotNew, 0);
  m.put<uint32_t>(addr::kSnapshotOld, kShot);
  CHECK(GameState(m).things().size() == 1);
}

TEST_CASE("a list that cannot be read has no things") {
  FakeRoom m;
  m.put<uint32_t>(kShot + addr::kHotspotCount, 3);
  CHECK(GameState(m).things().empty());
  CHECK(GameState(FakeMemory{}).things().empty());
}

TEST_CASE("Ben carries what is his") {
  FakeMemory m;
  m.put<uint32_t>(addr::kCarriedList, kCarried);
  m.put<uint32_t>(addr::kCarriedLength, 4);
  m.put<uint32_t>(addr::kOwners, kOwnersAt);
  const int objects[] = {179, 0, 153, 99};
  for (int i = 0; i < 4; i++) m.put<int16_t>(kCarried + 2 * i, (int16_t)objects[i]);
  m.put<uint8_t>(kOwnersAt + 179, 1);
  m.put<uint8_t>(kOwnersAt + 153, 1);
  m.put<uint8_t>(kOwnersAt + 99, 5);
  CHECK(GameState(m).carried() == std::vector{179, 153});
  CHECK(GameState(FakeMemory{}).carried().empty());
}

TEST_CASE("the usual controls need the usual click script, no dial open and the player in control") {
  FakeRoom m;
  CHECK(GameState(m).usual_controls());
  SUBCASE("a conversation") { m.put<int16_t>(kVars + 2 * 55, 12); }
  SUBCASE("the dial or the inventory is open") { m.put<int16_t>(kVars + 2 * 314, 2); }
  SUBCASE("a cutscene") { m.put<uint8_t>(kShot + addr::kInControl, 0); }
  CHECK_FALSE(GameState(m).usual_controls());
}

TEST_CASE("what a click means depends on the room's click script") {
  FakeRoom m;
  auto now = [&](int room, int script) {
    m.put<int32_t>(addr::kRoom, room);
    m.put<int16_t>(kVars + 2 * 55, (int16_t)script);
    return GameState(m).controls();
  };
  CHECK(now(27, 20) == Controls::Usual);
  CHECK(now(54, 152) == Controls::Usual);
  CHECK(now(55, 154) == Controls::Usual);
  CHECK(now(61, 2002) == Controls::Usual);
  CHECK(now(7, 12) == Controls::Conversation);
  CHECK(now(97, 274) == Controls::Conversation);
  CHECK(now(63, 2003) == Controls::CloseUp);
  CHECK(now(10, 2002) == Controls::CloseUp);
  CHECK(now(13, 20) == Controls::Unknown);     // on the road, before and between fights
  CHECK(now(12, 77) == Controls::Conversation);  // Father Torque, at the side of the road
  CHECK(now(142, 2001) == Controls::Unknown);  // the derby
  CHECK(now(28, 2009) == Controls::CloseUp);   // the crane
  CHECK(now(28, 20) == Controls::Usual);       // the ground below it
  CHECK(now(69, 2002) == Controls::Unknown);
}

TEST_CASE("the safe shows its six numbers") {
  FakeRoom m;
  m.put<int32_t>(addr::kRoom, 63);
  m.put<int16_t>(kVars + 2 * 55, 2003);
  m.put_table(458, {0, 6, 7, 15, 6, 6, 8});
  const auto all = GameState(m).close_up();
  REQUIRE(all.size() == 8);
  CHECK(all[0].id == 63001);
  CHECK(all[0].value == 0);
  CHECK(all[2].value == 9);
  CHECK(all[0].click == Thing::Click::Place);
  CHECK(all[0].turn_down == std::pair(79, 48));
  CHECK_FALSE(all[6].value);
}

TEST_CASE("a monitor's words can be clicked") {
  FakeRoom m;
  m.put<int32_t>(addr::kRoom, 169);
  m.put<int16_t>(kVars + 2 * 55, 2007);
  const uint32_t verbs = 0x5800000, words = 0x5900000;
  m.put<uint32_t>(addr::kVerbs, verbs);
  m.put<uint32_t>(addr::kVerbCount, 4);
  m.put<uint32_t>(addr::kVerbWords, words);
  const char* texts[] = {"", "TAKEOFF", " ", "gone"};
  for (uint32_t i = 0; i < 4; i++) {
    for (uint32_t b = 0; b < addr::kVerbSize; b++) m.put<uint8_t>(verbs + i * addr::kVerbSize + b, 0);
    m.put<int32_t>(verbs + i * addr::kVerbSize, int(48 + i));
    m.put<uint8_t>(verbs + i * addr::kVerbSize + addr::kVerbActive, i < 3);
    const uint32_t at = words + 0x100 * (i + 1);
    m.put<uint32_t>(words + 4 * i, at);
    for (uint32_t c = 0; c <= strlen(texts[i]); c++) m.put<char>(at + addr::kVerbWordsHeader + c, texts[i][c]);
  }
  const auto all = GameState(m).close_up();
  REQUIRE(all.size() == 2);  // empty lines and those turned off are left out; the way back comes last
  CHECK(all[0].id == 169049);
  CHECK(all[0].english == "TAKEOFF");
  CHECK(all[0].click == Thing::Click::Line);
  CHECK(all[1].id == 169656);
}

namespace {
FakeMemory a_ride() {
  auto m = a_fight();
  m.put<int32_t>(addr::kRoadScene, 3);
  for (int i = 0; i < 8; i++) m.put<int32_t>(0xa60cf8 + 4 * i, i == 0 || i == 6);
  m.put<int32_t>(0xa60cf4, 0);
  m.put<int32_t>(0xa609dc, 7);
  m.put<int32_t>(0xa60cb4, 87);
  m.put<int32_t>(0xa61dbc, 0x5a);
  return m;
}
}  // namespace

TEST_CASE("a ride tells the weapon in hand and what Ben carries") {
  const auto m = a_ride();
  const auto r = GameState(m).ride();
  REQUIRE(r);
  CHECK(r->part == 3);
  CHECK(r->weapon == 0);
  CHECK(r->carried == std::array<bool, 8>{true, false, false, false, false, false, true, false});
  CHECK(r->chosen == 7);
  CHECK(r->ben_x == 87);
  CHECK(r->foe_action == 0x5a);
  REQUIRE(r->fight);
  CHECK(r->fight->rider == 8);
}

TEST_CASE("a ride without an opponent has no fight") {
  auto m = a_ride();
  m.put<int32_t>(addr::kRoadScene, 1);
  const auto r = GameState(m).ride();
  REQUIRE(r);
  CHECK_FALSE(r->fight);
}

TEST_CASE("outside room 13 there is no ride") {
  auto m = a_ride();
  m.put<int32_t>(addr::kRoom, 7);
  CHECK_FALSE(GameState(m).ride());
}

TEST_CASE("a ride with unreadable memory is no ride") {
  FakeMemory m;
  m.put<int32_t>(addr::kRoom, 13);
  m.put<int32_t>(addr::kRoadScene, 3);
  CHECK_FALSE(GameState(m).ride());
}

TEST_CASE("a weapon number outside 0 to 7 is the hand") {
  for (int number : {-1, 8, 500}) {
    auto m = a_ride();
    m.put<int32_t>(0xa60cf4, number);
    const auto r = GameState(m).ride();
    REQUIRE(r);
    CHECK(r->weapon == 6);
  }
}

namespace {
// The crane's cab as the game sets it up, with the cars that matter here.
struct FakeCrane : FakeRoom {
  static constexpr uint32_t kFlags = 0x5a00000, kTables = 0x5b00000, kGrids = 0x5c00000;
  FakeCrane() {
    put<int32_t>(addr::kRoom, 28);
    put<int16_t>(kVars + 2 * 55, 2009);
    put<uint32_t>(addr::kFlagsPointer, kFlags);
    for (uint32_t i = 0; i < 64; i++) put<uint8_t>(kFlags + i, 0);
    const int start[][2] = {{404, 1}, {405, 2}, {408, 30}, {409, 0}, {392, 0}};
    for (auto [var, value] : start) put<int16_t>(kVars + 2 * var, (int16_t)value);
    put<uint32_t>(addr::kTableDirectory, kTables);
    for (int var = 415; var <= 420; var++) {
      const uint32_t number = var - 400, at = kGrids + 0x100 * number;
      put<int16_t>(kVars + 2 * var, (int16_t)number);
      put<uint32_t>(kTables + 4 * number, at);
      const int head[] = {5, 4, 4};
      for (int i = 0; i < 3; i++) put<int32_t>(at + addr::kTableHeader + 4 * i, head[i]);
      for (int i = 0; i < 16; i++) put<int16_t>(at + addr::kTableHeader + 12 + 2 * i, 0);
    }
    const int x[4][4] = {{40, 25, 0, 0}, {120, 94, 79, 0}, {193, 172, 155, 148}, {273, 250, 236, 220}}, y[] = {52, 86, 120, 154};
    for (int c = 0; c < 4; c++)
      for (int r = 0; r < 4; r++)
        if (x[c][r]) cell(415, c, r, x[c][r]), cell(416, c, r, y[r]);
    cell(417, 1, 2, 13), cell(417, 0, 1, 11);
    dog(170, 90);
  }
  void var(int number, int value) { put<int16_t>(kVars + 2 * number, (int16_t)value); }
  void flag(int number, bool on = true) {
    uint8_t& byte = bytes[kFlags + number / 8];
    byte = uint8_t(on ? byte | 1 << number % 8 : byte & ~(1 << number % 8));
  }
  void cell(int var, int column, int row, int value) { put<int16_t>(kGrids + 0x100 * (var - 400) + addr::kTableHeader + 12 + 2 * (4 * column + row), (int16_t)value); }
  void dog(int x, int y) { an_actor(9, x, y); }
  void an_actor(int id, int x, int y) {
    put<uint8_t>(addr::kActorRoom + id, 28);
    put<int16_t>(addr::kActorX + 2 * id, (int16_t)x);
    put<int16_t>(addr::kActorY + 2 * id, (int16_t)y);
  }
};
}  // namespace

TEST_CASE("the crane tells column, row, height, power and what is held") {
  FakeCrane m;
  auto c = GameState(m).crane();
  REQUIRE(c);
  CHECK(c->magnet == Cell{1, 2});
  CHECK(c->height == 3);
  CHECK_FALSE(c->power);
  CHECK(c->held == 0);
  CHECK(c->below == 13);
  CHECK_FALSE(c->touching);
  CHECK(c->settled);
  m.var(404, 2), m.var(405, 1), m.var(408, 10), m.var(409, 13), m.flag(103), m.cell(417, 1, 2, 0);
  m.put<uint8_t>(kShot + addr::kInControl, 0);
  c = GameState(m).crane();
  REQUIRE(c);
  CHECK(c->magnet == Cell{2, 1});
  CHECK(c->height == 1);
  CHECK(c->power);
  CHECK(c->held == 13);
  CHECK(c->below == 0);
  CHECK_FALSE(c->settled);
}

TEST_CASE("the magnet touches a car when it is as low as the car lies high") {
  FakeCrane m;
  m.var(408, 0);
  CHECK(GameState(m).crane()->touching);
  m.cell(418, 1, 2, 12);
  CHECK_FALSE(GameState(m).crane()->touching);
  m.var(408, 10);
  CHECK(GameState(m).crane()->touching);
  CHECK(GameState(m).crane()->below == 12);
}

TEST_CASE("the car with the meat is found on the ground, and on top of another car") {
  FakeCrane m;
  m.flag(99), m.var(392, 13);
  CHECK(GameState(m).crane()->meat == Cell{1, 2});
  CHECK(GameState(m).crane()->meat_car == 13);
  m.cell(417, 1, 2, 0), m.cell(418, 0, 1, 13);
  const auto c = GameState(m).crane();
  CHECK(c->meat == Cell{0, 1});
  CHECK_FALSE(c->meat_held);
}

TEST_CASE("the car with the meat is where the magnet is while held") {
  FakeCrane m;
  m.flag(99), m.var(392, 13), m.var(409, 13), m.cell(417, 1, 2, 0), m.var(404, 3), m.var(405, 0);
  const auto c = GameState(m).crane();
  CHECK(c->meat == Cell{3, 0});
  CHECK(c->meat_held);
}

TEST_CASE("without the meat given there is no such car") {
  FakeCrane m;
  m.var(392, 13);
  const auto c = GameState(m).crane();
  CHECK_FALSE(c->meat);
  CHECK(c->meat_car == 0);
  CHECK_FALSE(c->meat_held);
}

TEST_CASE("the dog is told until it has the meat") {
  FakeCrane m;
  CHECK(GameState(m).crane()->dog == Cell{2, 1});
  m.flag(99), m.var(392, 13);
  CHECK_FALSE(GameState(m).crane()->dog);
}

TEST_CASE("on the ground there is no crane") {
  FakeCrane m;
  m.flag(95);
  CHECK_FALSE(GameState(m).crane());
}

TEST_CASE("the cab has eight controls in the order of their numbers") {
  FakeCrane m;
  const auto all = GameState(m).close_up();
  REQUIRE(all.size() == 8);
  for (int i = 0; i < 8; i++) CHECK(all[i].id == 28001 + i);
  CHECK(all[6].x == 108);
  CHECK(all[7].x == 8);
}

TEST_CASE("a crane with unreadable memory is no crane, and other rooms have none") {
  FakeCrane m;
  m.put<int32_t>(addr::kRoom, 91);
  CHECK_FALSE(GameState(m).crane());
  m.put<int32_t>(addr::kRoom, 28);
  m.put<int16_t>(kVars + 2 * 418, 0);
  CHECK_FALSE(GameState(m).crane());
  FakeMemory empty;
  empty.put<int32_t>(addr::kRoom, 28);
  CHECK_FALSE(GameState(empty).crane());
}

namespace {
// Ben on the ground below the crane, with three cars and the dog.
struct FakeYard : FakeCrane {
  FakeYard() {
    flag(95);
    put<int16_t>(kVars + 2 * 55, 20);
    for (int i = 9; i < addr::kActorCount; i++) put<uint8_t>(addr::kActorRoom + i, 0), put<uint32_t>(kClasses + 4 * i, 0);
    an_actor(9, 170, 90), an_actor(11, 25, 86), an_actor(13, 79, 120), an_actor(16, 155, 120);
    spot(195, 0, 112, 40, 80, true, "", 1u << 27);
  }
  std::vector<int> ids() const {
    std::vector<int> all;
    for (const Thing& t : GameState(*this).things()) all.push_back(t.id);
    return all;
  }
};
}  // namespace

TEST_CASE("on the ground the cars and the dog are in the list") {
  FakeYard m;
  CHECK(m.ids() == std::vector{195, 28109, 28111, 28113, 28116});
  const auto all = GameState(m).things();
  CHECK(all[2].middle() == 25);
  CHECK(all[2].y + all[2].height == 86);
}

TEST_CASE("a car held by the magnet, or by the game, is not in the list") {
  FakeYard m;
  m.put<uint32_t>(kClasses + 4 * 13, 1u << 31);
  CHECK(m.ids() == std::vector{195, 28109, 28111, 28116});
}

TEST_CASE("the car with the dog has another name, and the dog is gone") {
  FakeYard m;
  m.flag(99), m.var(392, 13);
  CHECK(m.ids() == std::vector{195, 28111, 28213, 28116});
}

TEST_CASE("in the cab, and in other rooms, there are no cars in the list") {
  FakeYard m;
  m.flag(95, false);
  CHECK(m.ids() == std::vector{195});
  m.flag(95), m.put<int32_t>(addr::kRoom, 91);
  CHECK(m.ids() == std::vector{195});
}

TEST_CASE("the game gets its own number for a car") {
  CHECK(number_for_game(28113) == 13);
  CHECK(number_for_game(28213) == 13);
  CHECK(number_for_game(28109) == 9);
  CHECK(number_for_game(155) == 155);
  CHECK(number_for_game(28001) == 28001);
}

TEST_CASE("the ramp's state is read, and Ben pushing it at the curve") {
  FakeCrane m;
  m.put<int32_t>(addr::kRoom, 49);
  m.var(439, 1), m.flag(239), m.flag(276, false);
  m.put<int16_t>(0xb13c60 + 2, 176);
  auto r = GameState(m).ramp();
  CHECK(r.room == 49);
  CHECK(r.brought_down);
  CHECK(r.tied);
  CHECK(r.clearing);
  CHECK_FALSE(r.won);
  m.put<int32_t>(addr::kRoom, 50);
  m.flag(276);
  r = GameState(m).ramp();
  CHECK_FALSE(r.clearing);
  CHECK(r.won);
}

namespace {
// The arena as the game sets it up.
struct FakeArena : FakeCrane {
  FakeArena() {
    put<int32_t>(addr::kRoom, 142);
    for (int i = 0; i < addr::kActorCount; i++) put<uint8_t>(addr::kActorRoom + i, 0), put<uint32_t>(kClasses + 4 * i, 0);
    int number = 40;
    for (int table : {467, 469, 474, 488}) {
      const uint32_t at = kGrids + 0x100 * ++number;
      var(table, number);
      put<uint32_t>(kTables + 4 * number, at);
      const int head[] = {5, 12, 1};
      for (int i = 0; i < 3; i++) put<int32_t>(at + addr::kTableHeader + 4 * i, head[i]);
      for (int i = 0; i < 12; i++) value(table, i, 0);
    }
    var(489, 0), flag(198, false), flag(253, false);
    car(1, 512, 151, 30), car(3, 850, 75, 0), car(5, 650, 100, 90), car(6, 520, 270, 180), car(7, 100, 300, 270);
    value(469, 1, 20);
  }
  void value(int table, int index, int v) {
    const uint32_t number = 41 + (table == 469 ? 1 : table == 474 ? 2 : table == 488 ? 3 : 0);
    put<int16_t>(kGrids + 0x100 * number + addr::kTableHeader + 12 + 2 * index, (int16_t)v);
  }
  void car(int id, int x, int y, int heading) {
    an_actor(id, x, y);
    put<uint8_t>(addr::kActorRoom + id, 142);
    value(467, id, heading);
  }
};
}  // namespace

TEST_CASE("the five cars are read with place, heading and speed") {
  FakeArena m;
  const auto d = GameState(m).derby();
  REQUIRE(d);
  REQUIRE(d->cars.size() == 5);
  const CarNow& ben = d->cars.at(Car::Ben);
  CHECK(ben.x == 512);
  CHECK(ben.y == 151);
  CHECK(ben.heading == 30);
  CHECK(ben.speed == 20);
  CHECK(d->cars.at(Car::Green).heading == 270);
  CHECK_FALSE(d->landed);
}

TEST_CASE("a car on a ramp says which one, and one in the air is on none") {
  FakeArena m;
  m.put<uint32_t>(kClasses + 4 * 1, 1u << 18);
  m.car(1, 300, 230, 0);
  CHECK(GameState(m).derby()->cars.at(Car::Ben).ramp == RampPart::Left);
  m.car(1, 926, 260, 90);
  CHECK(GameState(m).derby()->cars.at(Car::Ben).ramp == RampPart::Right);
  m.value(488, 1, 3);
  CHECK(GameState(m).derby()->cars.at(Car::Ben).ramp == RampPart::None);
  CHECK(GameState(m).derby()->cars.at(Car::Ben).air == 3);
}

TEST_CASE("a car knocked off a ramp's side is on none, though the game still marks it") {
  FakeArena m;
  m.put<uint32_t>(kClasses + 4 * 1, 1u << 18);
  for (auto [x, y] : {std::pair{300, 199}, {300, 273}, {257, 230}, {386, 230}, {926, 314}, {926, 222}, {870, 260}}) {
    m.car(1, x, y, 0);
    CHECK_MESSAGE(GameState(m).derby()->cars.at(Car::Ben).ramp == RampPart::None, x, " ", y);
  }
}

TEST_CASE("the orange car is stalled while its flag is on, and the one that landed is known") {
  FakeArena m;
  CHECK_FALSE(GameState(m).derby()->orange_stalled);
  m.flag(253), m.var(489, 1);
  CHECK(GameState(m).derby()->orange_stalled);
  CHECK(GameState(m).derby()->landed == Car::Ben);
}

TEST_CASE("there is no derby elsewhere, at the end, or when something cannot be read") {
  FakeArena m;
  m.put<int32_t>(addr::kRoom, 58);
  CHECK_FALSE(GameState(m).derby());
  m.put<int32_t>(addr::kRoom, 142), m.flag(198);
  CHECK_FALSE(GameState(m).derby());
  m.flag(198, false), m.var(474, 0);
  CHECK_FALSE(GameState(m).derby());
}

namespace {
struct FakeStadium : FakeArena {
  FakeStadium() {
    put<int32_t>(addr::kRoom, 56);
    for (int i = 0; i < addr::kActorCount; i++) put<uint8_t>(addr::kActorRoom + i, 0);
    const uint32_t at = kGrids + 0x100 * 50;
    var(374, 50), put<uint32_t>(kTables + 4 * 50, at);
    const int head[] = {5, 12, 1};
    for (int i = 0; i < 3; i++) put<int32_t>(at + addr::kTableHeader + 4 * i, head[i]);
    for (int i = 0; i < 12; i++) burn(i, false);
    an_actor(1, 121, 80), put<uint8_t>(addr::kActorRoom + 1, 56);
    var(376, 0), flag(299, false);
  }
  void burn(int part, bool yes) { put<int16_t>(kGrids + 0x100 * 50 + addr::kTableHeader + 12 + 2 * part, yes); }
  std::vector<Thing> things() {
    auto all = GameState(*this).things();
    std::erase_if(all, [](const Thing& t) { return t.id != 56100 && t.id != 56002; });
    return all;
  }
};
}  // namespace

TEST_CASE("the platform in the trailer is among the things while it works") {
  FakeCrane m;
  m.put<int32_t>(addr::kRoom, addr::kTrailer);
  CHECK(GameState(m).things().empty());
  m.flag(addr::kPlatformWorks);
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].id == addr::kPlatform);
  CHECK(all[0].step_on);
}

TEST_CASE("the corner in the yard of the tower where standing matters is among the things") {
  FakeCrane m;
  m.put<int32_t>(addr::kRoom, 76);
  const auto all = GameState(m).things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].id == 76013);
  CHECK(all[0].step_on);
  CHECK(std::pair{all[0].middle(), all[0].y + all[0].height} == std::pair{37, 273});
}

TEST_CASE("the wall is among the things until all of it burns, at the nearest place that does not") {
  FakeStadium m;
  auto all = m.things();
  REQUIRE(all.size() == 1);
  CHECK(all[0].id == 56100);
  CHECK(std::pair{all[0].middle(), all[0].y + all[0].height} == std::pair{114, 57});
  m.burn(6, true), m.burn(5, true);
  CHECK(m.things()[0].middle() == 98);
  for (int i = 1; i <= 10; i++) m.burn(i, true);
  CHECK(m.things().empty());
}

TEST_CASE("the blue car is among the things while it is there, where it is now") {
  FakeStadium m;
  for (int i = 1; i <= 10; i++) m.burn(i, true);
  m.an_actor(2, 215, 95), m.put<uint8_t>(addr::kActorRoom + 2, 56);
  CHECK(m.things().empty());  // only parked far away: the panic has not begun
  m.flag(204);
  REQUIRE(m.things().size() == 1);
  CHECK(m.things()[0].id == 56002);
  CHECK(std::pair{m.things()[0].middle(), m.things()[0].y + m.things()[0].height} == std::pair{215, 95});
  m.put<int32_t>(addr::kRoom, 57);
  CHECK(m.things().empty());
}

TEST_CASE("the fireball is among the things, and the wreck once Ben hides there") {
  FakeStadium m;
  const auto place = [&](int id) -> std::pair<int, int> {
    for (const Thing& t : GameState(m).things())
      if (t.id == id) return {t.middle(), t.y + t.height};
    return {};
  };
  CHECK(place(56101) == std::pair{252, 160});
  CHECK(place(56102) == std::pair{0, 0});
  m.flag(204);
  CHECK(place(56102) == std::pair{288, 37});
  m.put<int32_t>(addr::kRoom, 57);
  CHECK(place(56101) == std::pair{0, 0});
}

TEST_CASE("the signs of the stadium's floor") {
  FakeStadium m;
  m.var(376, 4), m.flag(299), m.flag(204);
  m.an_actor(2, 215, 95), m.put<uint8_t>(addr::kActorRoom + 2, 56);
  CHECK(GameState(m).stadium() == StadiumSigns{.room = 56, .burning = 4, .on_roof = true, .car = std::pair{215, 95}, .ben = std::pair{121, 80}});
  m.put<uint8_t>(addr::kActorRoom + 2, 0);
  CHECK_FALSE(GameState(m).stadium().car);
}

namespace {
struct FakeMinefield : FakeStadium {
  static constexpr uint32_t kAt = kGrids + 0x8000;
  FakeMinefield() {
    put<int32_t>(addr::kRoom, 95);
    put<uint8_t>(addr::kActorRoom + 1, 95);
    var(447, 60), put<uint32_t>(kTables + 4 * 60, kAt);
    const int head[] = {5, 13, 26};
    for (int i = 0; i < 3; i++) put<int32_t>(kAt + addr::kTableHeader + 4 * i, head[i]);
    for (int c = 0; c < 26; c++)
      for (int r = 0; r < 13; r++) square(c, r, 0);
    flag(316, false);
    for (int i = 5; i <= 22; i++) put<uint32_t>(kClasses + 4 * i, 1u << 31);
    put<uint32_t>(kClasses + 4 * 482, 1u << 31);
  }
  void square(int c, int r, int v) { put<int16_t>(kAt + addr::kTableHeader + 12 + 2 * (c * 13 + r), (int16_t)v); }
  void bunny(int id, int x, int y) { an_actor(id, x, y), put<uint8_t>(addr::kActorRoom + id, 95), put<uint32_t>(kClasses + 4 * id, 0); }
};
}  // namespace

TEST_CASE("the minefield shows tracks and craters, and never whether there is a mine") {
  FakeMinefield m;
  const auto empty = GameState(m).field();
  REQUIRE(empty);
  m.square(5, 5, 1), m.square(24, 11, 4);
  CHECK(GameState(m).field() == empty);
  m.square(3, 7, 2), m.square(4, 6, 3);
  CHECK(GameState(m).field()->ground[3][7] == Ground::Tracks);
  CHECK(GameState(m).field()->ground[4][6] == Ground::Crater);
  CHECK(GameState(m).field()->ben == std::pair{121, 80});
  m.put<int32_t>(addr::kRoom, 61);
  CHECK_FALSE(GameState(m).field());
}

TEST_CASE("bunnies that walk are among the things, but not those that blow up or are gone") {
  FakeMinefield m;
  m.bunny(5, 152, 150), m.bunny(6, 100, 120), m.bunny(7, 90, 0), m.bunny(8, 80, 110);
  m.put<uint32_t>(kClasses + 4 * 6, 1u << 31);
  m.put<uint8_t>(addr::kActorRoom + 8, 0);
  CHECK(GameState(m).field()->bunnies == std::vector<std::pair<int, int>>{{152, 150}});
  std::vector<Thing> bunnies;
  for (const Thing& t : GameState(m).things())
    if (t.in_squares) bunnies.push_back(t);
  REQUIRE(bunnies.size() == 1);
  CHECK(number_for_game(bunnies[0].id) == 5);
  CHECK(std::pair{bunnies[0].middle(), bunnies[0].y + bunnies[0].height} == std::pair{152, 150});
}

TEST_CASE("the meters by the factory wall") {
  FakeMinefield m;
  for (int i = 0; i < 4; i++) m.var(499 + i, i + 1);
  CHECK_FALSE(GameState(m).meters());
  m.put<int32_t>(addr::kRoom, 61);
  m.flag(17, false);
  CHECK(GameState(m).meters()->value == std::array{1, 2, 3, 4});
  CHECK_FALSE(GameState(m).meters()->open);
  m.flag(17);
  CHECK(GameState(m).meters()->open);
}

TEST_CASE("the cane is among the things while it is seen, and the holds of the abyss always") {
  FakeMinefield m;
  const auto ids = [&] {
    std::vector<int> all;
    for (const Thing& t : GameState(m).things())
      if (t.id == 378 || (t.id >= 668 && t.id <= 671)) all.push_back(t.id);
    std::ranges::sort(all);
    return all;
  };
  m.put<int32_t>(addr::kRoom, 70);
  m.flag(243, false), m.flag(245, false), m.flag(265, false), m.var(234, 2);
  CHECK(ids().empty());
  CHECK(GameState(m).truck()->hold == 0);
  m.flag(265);
  CHECK(ids() == std::vector{378});
  CHECK(GameState(m).truck()->cane_out);
  m.put<uint32_t>(kClasses + 4 * 372, 1u << 27);
  CHECK(GameState(m).truck()->fan_seen);
  m.put<int32_t>(addr::kRoom, 174);
  CHECK(ids() == std::vector{668, 669, 670, 671});
  CHECK(GameState(m).truck()->hold == 2);
  CHECK_FALSE(GameState(m).truck()->cane_out);
  m.put<int32_t>(addr::kRoom, 95);
  CHECK_FALSE(GameState(m).truck());
}

TEST_CASE("an order about the factory wall comes with a place on it, as a click would") {
  FakeMinefield m;
  m.put<int32_t>(addr::kRoom, 61);
  m.put<uint8_t>(addr::kActorRoom + 1, 61);
  m.spot(323, 56, 104, 48, 16, true, "Wall");
  m.spot(321, 104, 120, 96, 64, true, "Hatch");
  CHECK(GameState(m).clicked_place(323) == std::pair{80, 112});
  CHECK_FALSE(GameState(m).clicked_place(321));  // only the wall asks
  m.put<int32_t>(addr::kRoom, 95);
  CHECK_FALSE(GameState(m).clicked_place(323));
}

TEST_CASE("the cane can be ordered about only while a click would reach it") {
  FakeMinefield m;
  m.put<int32_t>(addr::kRoom, 70);
  m.flag(245, false);
  m.put<uint32_t>(kClasses + 4 * 378, 1u << 31);
  CHECK(GameState(m).out_of_reach({Action::Hands, 378}));
  CHECK(GameState(m).out_of_reach({Action::Look, 378}));
  CHECK_FALSE(GameState(m).out_of_reach({Action::Hands, 375}));
  CHECK_FALSE(GameState(m).out_of_reach({Action::WalkToPoint, 378, 100}));
  m.put<uint32_t>(kClasses + 4 * 378, 0);
  CHECK_FALSE(GameState(m).out_of_reach({Action::Hands, 378}));
  m.put<uint32_t>(kClasses + 4 * 378, 1u << 31);
  m.flag(245);  // Ben has it
  CHECK_FALSE(GameState(m).out_of_reach({Action::Use, 378, 373}));
  CHECK_FALSE(GameState(m).out_of_reach({Action::Look, 378}));
}
