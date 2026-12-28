#include "game/game_state.h"

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "game/addresses.h"
#include "game/close_ups.h"
#include "game/exits.h"
#include "scenes/ramp_watch.h"
#include "scenes/stadium_watch.h"

namespace {
template <class T>
std::optional<int> get(const Memory& m, uint32_t va) {
  T v;
  if (!m.read(va, &v, sizeof v)) return std::nullopt;
  return static_cast<int>(v);
}

std::optional<Rider> rider(const Memory& m, uint32_t record) {
  auto damage = get<int32_t>(m, record + addr::kRiderDamage);
  auto max_damage = get<int32_t>(m, record + addr::kRiderMaxDamage);
  auto x = get<int32_t>(m, record + addr::kRiderX);
  auto weapon = get<int32_t>(m, record + addr::kRiderWeapon);
  if (!damage || !max_damage || !x || !weapon) return std::nullopt;
  return Rider{*damage, *max_damage, *x, *weapon};
}
}  // namespace

std::optional<int> GameState::room() const { return get<int32_t>(mem_, addr::kRoom); }

std::string GameState::asked() const {
  char text[addr::kAskedLength + 1] = {};
  return mem_.read(addr::kAsked, text, addr::kAskedLength) ? text : "";
}

std::optional<int> GameState::var(int index) const {
  uint32_t vars = 0;
  if (index < 0 || !mem_.read(addr::kVarsPointer, &vars, sizeof vars) || !vars) return std::nullopt;
  int16_t v;
  if (!mem_.read_pointer(vars + 2 * static_cast<uint32_t>(index), &v, sizeof v)) return std::nullopt;
  return v;
}

std::optional<ActorView> GameState::actor(int id) const {
  if (id < 0 || id >= addr::kActorCount) return std::nullopt;
  auto room = get<uint8_t>(mem_, addr::kActorRoom + id);
  auto x = get<int16_t>(mem_, addr::kActorX + 2 * id);
  auto y = get<int16_t>(mem_, addr::kActorY + 2 * id);
  if (!room || !x || !y) return std::nullopt;
  return ActorView{id, *room, *x, *y};
}

std::optional<Fight> GameState::fight() const {
  const auto scene = get<int32_t>(mem_, addr::kRoadScene);
  if (room() != addr::kRoadRoom || !scene || std::ranges::find(addr::kFightScenes, *scene) == std::end(addr::kFightScenes))
    return std::nullopt;
  auto who = get<int32_t>(mem_, addr::kFightRider);
  auto ben = rider(mem_, addr::kFightBen);
  auto foe = rider(mem_, addr::kFightFoe);
  if (!who || *who < 0 || *who > 8 || !ben || !foe || foe->max_damage <= 0) return std::nullopt;
  return Fight{*who, *ben, *foe};
}

std::optional<Ride> GameState::ride() const {
  if (room() != addr::kRoadRoom) return std::nullopt;
  const auto part = get<int32_t>(mem_, addr::kRoadScene), weapon = get<int32_t>(mem_, addr::kBenWeapon),
             x = get<int32_t>(mem_, addr::kBenOnRoad), arm = get<int32_t>(mem_, addr::kFoeArm), chosen = get<int32_t>(mem_, addr::kChosenWeapon);
  if (!part || !weapon || !x || !arm || !chosen) return std::nullopt;
  const auto known = [](int number) { return number < 0 || number > 7 ? addr::kHand : number; };
  Ride ride{.part = *part, .weapon = known(*weapon), .chosen = known(*chosen), .fight = fight(), .foe_action = *arm, .ben_x = *x};
  for (uint32_t i = 0; i < ride.carried.size(); i++) {
    const auto has = get<int32_t>(mem_, addr::kBenCarries + 4 * i);
    if (!has) return std::nullopt;
    ride.carried[i] = *has != 0;
  }
  return ride;
}

std::optional<Crane> GameState::crane() const {
  if (room() != addr::kCraneRoom || flag(addr::kOnCraneGround).value_or(true)) return std::nullopt;
  const auto column = var(addr::kMagnetColumn), row = var(addr::kMagnetRow), height = var(addr::kMagnetHeight), held = var(addr::kHeldCar), meat_car = var(addr::kMeatCar);
  const auto power = flag(addr::kMagnetPower), meat = flag(addr::kMeatGiven);
  if (!column || !row || !height || !held || !meat_car || !power || !meat) return std::nullopt;
  Crane crane{.magnet = {*column, *row}, .height = *height / 10, .power = *power, .held = *held, .meat_car = *meat ? *meat_car : 0, .settled = in_control().value_or(false)};
  const auto dog = actor(addr::kDog);
  int nearest = INT_MAX;
  for (int c = 0; c < addr::kCellColumns; c++)
    for (int r = 0; r < addr::kCellRows; r++) {
      const Cell cell{c, r};
      for (int level = 0; level < addr::kCarLevels; level++) {
        const auto car = table(addr::kCarsLowest + level, c, r);
        if (!car) return std::nullopt;
        if (!*car) continue;
        if (cell == crane.magnet) crane.below = *car, crane.touching = crane.height == level && *car != crane.held;
        if (*meat && *car == *meat_car) crane.meat = cell;
      }
      const int x = table(addr::kCellX, c, r).value_or(0), y = table(addr::kCellY, c, r).value_or(0);
      if (*meat || !dog || dog->room != addr::kCraneRoom || !x) continue;
      if (const int away = std::abs(dog->x - x) + std::abs(dog->y - y); away < nearest) nearest = away, crane.dog = cell;
    }
  if (*meat && *held && *held == *meat_car) crane.meat = crane.magnet, crane.meat_held = true;
  return crane;
}

bool is_supported_build(uint32_t timestamp, uint32_t image_size) {
  return timestamp == addr::kTimestamp && image_size == addr::kImageSize;
}

std::optional<int> GameState::table(int var_index, int row, int column) const {
  auto number = var(var_index);
  uint32_t directory = 0, at = 0;
  struct {
    int32_t type, row_length, rows;
  } head;
  if (!number || *number <= 0 || !mem_.read(addr::kTableDirectory, &directory, 4) || !directory) return std::nullopt;
  if (!mem_.read_pointer(directory + 4 * static_cast<uint32_t>(*number), &at, 4) || !at) return std::nullopt;
  at += addr::kTableHeader;
  if (!mem_.read_pointer(at, &head, sizeof head)) return std::nullopt;
  if (row < 0 || column < 0 || column >= head.row_length || (row > 0 && row >= head.rows)) return std::nullopt;
  const uint32_t place = static_cast<uint32_t>(row) * head.row_length + column;
  at += sizeof head;
  if (head.type == addr::kTableOfBytes) {
    uint8_t v;
    return mem_.read_pointer(at + place, &v, 1) ? std::optional<int>(v) : std::nullopt;
  }
  int16_t v;
  return mem_.read_pointer(at + 2 * place, &v, 2) ? std::optional<int>(v) : std::nullopt;
}

std::optional<bool> GameState::flag(int index) const {
  uint32_t flags = 0;
  uint8_t byte;
  if (index < 0 || !mem_.read(addr::kFlagsPointer, &flags, 4) || !flags) return std::nullopt;
  if (!mem_.read_pointer(flags + index / 8, &byte, 1)) return std::nullopt;
  return (byte >> (index % 8)) & 1;
}

std::optional<bool> GameState::has_class(int object, int number) const {
  uint32_t classes = 0, bits;
  if (object < 0 || number < 1 || number > 32) return std::nullopt;
  if (!mem_.read(addr::kClassesPointer, &classes, 4) || !classes) return std::nullopt;
  if (!mem_.read_pointer(classes + 4 * static_cast<uint32_t>(object), &bits, 4)) return std::nullopt;
  return (bits >> (number - 1)) & 1;
}

std::optional<uint32_t> GameState::snapshot() const {
  const auto fresh = get<uint32_t>(mem_, addr::kSnapshotFresh);
  const auto at = fresh ? get<uint32_t>(mem_, *fresh ? addr::kSnapshotNew : addr::kSnapshotOld) : std::nullopt;
  return at && *at ? std::optional<uint32_t>(*at) : std::nullopt;
}

RampSigns GameState::ramp() const {
  const int here = room().value_or(0);
  return {.room = here,
          .brought_down = flag(addr::kRampDown).value_or(false),
          .tied = var(addr::kRampTied).value_or(0) != 0,
          .clearing = here == addr::kCurveRoom && get<int16_t>(mem_, addr::kActorCostume + 2 * addr::kBen) == addr::kPushingRamp,
          .won = flag(addr::kRampWon).value_or(false)};
}

StadiumSigns GameState::stadium() const {
  const int here = room().value_or(0);
  const auto place = [&](int id) -> std::optional<std::pair<int, int>> {
    const auto a = actor(id);
    return a && a->room == here ? std::optional(std::pair{a->x, a->y}) : std::nullopt;
  };
  return {.room = here, .burning = var(addr::kWallBurning).value_or(0), .on_roof = flag(addr::kOnRoof).value_or(false), .car = flag(addr::kPanic).value_or(false) ? place(addr::kChasingCar) : std::nullopt, .ben = place(addr::kBen)};
}

std::optional<Field> GameState::field() const {
  if (room() != addr::kMinefield) return std::nullopt;
  const auto ben = actor(addr::kBen);
  if (!ben || ben->room != addr::kMinefield) return std::nullopt;
  Field field{.ben = {ben->x, ben->y}, .box_open = flag(addr::kBoxOpen).value_or(false), .battery = !has_class(addr::kBattery, addr::kUntouchableClass).value_or(true)};
  for (int c = 0; c < kFieldColumns; c++)
    for (int r = 0; r < kFieldRows; r++) {
      const auto v = table(addr::kFieldTable, c, r);
      if (!v) return std::nullopt;
      field.ground[c][r] = *v == addr::kFieldTracks ? Ground::Tracks : *v == addr::kFieldCrater ? Ground::Crater : Ground::Untouched;
    }
  for (int id = addr::kFirstBunny; id <= addr::kLastBunny; id++)
    if (const auto a = actor(id); a && a->room == addr::kMinefield && a->y && !has_class(id, addr::kUntouchableClass).value_or(true)) field.bunnies.push_back({a->x, a->y});
  for (int object : carried()) field.carried += (object >= addr::kFirstCarriedBunny && object <= addr::kLastCarriedBunny) || object == addr::kFirstBunnyOfAll;
  return field;
}

// Ben kicks the wall in front of where it was clicked: by key, in front of the middle of the chosen piece.
std::optional<std::pair<int, int>> GameState::clicked_place(int object) const {
  if (room() != addr::kFactoryWall || object < addr::kFirstWall || object > addr::kLastWall) return std::nullopt;
  const auto all = things();
  const auto piece = std::ranges::find(all, object, &Thing::id);
  return piece == all.end() ? std::nullopt : std::optional(std::pair{piece->middle(), piece->y + piece->height / 2});
}

// Ripburger holds the cane out before it can be taken. The game's script would take any earlier order for the cane, one no mouse
// can give, and at times stand still for it.
bool GameState::out_of_reach(const Order& order) const {
  return order.object == addr::kCane && order.action != Action::WalkToPoint && room() == addr::kTruckFront && !truck()->cane_taken &&
         has_class(addr::kCane, addr::kUntouchableClass).value_or(true);
}

std::optional<Meters> GameState::meters() const {
  if (room() != addr::kFactoryWall) return std::nullopt;
  Meters m{.open = flag(addr::kWallOpen).value_or(false)};
  for (int i = 0; i < 4; i++) {
    const auto v = var(addr::kFirstMeter + i);
    if (!v) return std::nullopt;
    m.value[i] = *v;
  }
  return m;
}

std::optional<Truck> GameState::truck() const {
  const int here = room().value_or(0);
  if (here != addr::kTruckFront && here != addr::kTruckBack && here != addr::kAbyss) return std::nullopt;
  const bool front = here == addr::kTruckFront;
  const auto pockets = carried();
  const bool out = flag(addr::kCaneOut).value_or(false);
  return Truck{.room = here,
               .fan_seen = front && has_class(addr::kGrille, addr::kGrilleOpenClass).value_or(false),
               .fan_stopped = flag(addr::kFanStopped).value_or(false),
               .cane_out = front && out,
               .cane_taken = std::ranges::find(pockets, addr::kCane) != pockets.end() || flag(addr::kCaneKept).value_or(false),
               .free = in_control().value_or(false),
               .hold = here == addr::kAbyss ? var(addr::kHold).value_or(0) : 0};
}

// The cane is in the list from the moment it is seen; an order comes to the game only when a click would, see out_of_reach.
// The holds have no place in the game's files: a click in a part of the picture stands for each.
void GameState::add_chase(std::vector<Thing>& all) const {
  const auto now = truck();
  if (!now) return;
  if (now->room == addr::kAbyss) {
    all.push_back({.id = 668, .x = 95, .y = 70, .width = 24, .height = 16, .english = ""});
    all.push_back({.id = 669, .x = 126, .y = 72, .width = 24, .height = 16, .english = ""});
    all.push_back({.id = 670, .x = 153, .y = 80, .width = 24, .height = 16, .english = ""});
    all.push_back({.id = 671, .x = 190, .y = 55, .width = 60, .height = 16, .english = ""});
  } else if (now->cane_out && std::ranges::find(all, addr::kCane, &Thing::id) == all.end()) {
    all.push_back({.id = addr::kCane, .x = 64, .y = 88, .width = 40, .height = 16, .english = "Rip's cane", .hands_first = true});
  }
}

void GameState::add_field(std::vector<Thing>& all) const {
  for (int id = addr::kFirstBunny; id <= addr::kLastBunny; id++)
    if (const auto a = actor(id); a && a->room == addr::kMinefield && a->y && !has_class(id, addr::kUntouchableClass).value_or(true))
      all.push_back({.id = addr::kFieldThings + id, .x = a->x - 5, .y = a->y - 10, .width = 10, .height = 10, .english = "Bunny", .in_squares = true});
}

// The game's own list lacks what matters most here: the wall that can catch fire, the car that comes after Ben, the fire of the
// explosion, and the wreck he hides behind.
void GameState::add_stadium(std::vector<Thing>& all) const {
  const StadiumSigns now = stadium();
  all.push_back({.id = addr::kStadiumThings + 101, .x = 208, .y = 120, .width = 88, .height = 40, .english = ""});
  if (flag(addr::kPanic).value_or(false)) all.push_back({.id = addr::kStadiumThings + 102, .x = 268, .y = 21, .width = 40, .height = 16, .english = ""});
  if (now.car) all.push_back({.id = addr::kStadiumThings + addr::kChasingCar, .x = now.car->first - 25, .y = now.car->second - 25, .width = 50, .height = 25, .english = ""});
  std::optional<std::pair<int, int>> nearest;
  int least = 10000;
  for (int i = 0; i < 10; i++) {
    const auto [x, y] = addr::kWallPlaces[i];
    if (table(addr::kWallParts, i + 1).value_or(1) || !now.ben) continue;
    if (const int away = std::abs(now.ben->first - x) + std::abs(now.ben->second - y); away < least) least = away, nearest = {x, y};
  }
  if (nearest) all.push_back({.id = addr::kStadiumThings + 100, .x = nearest->first - 10, .y = nearest->second - 20, .width = 20, .height = 20, .english = ""});
}

std::vector<int> GameState::drawn() const {
  const auto shot = snapshot();
  uint32_t list = 0, count = 0;
  if (!shot || !mem_.read_pointer(*shot + addr::kHotspots, &list, 4) || !mem_.read_pointer(*shot + addr::kHotspotCount, &count, 4) || count > 300) return {};
  std::vector<int> all;
  for (uint32_t i = 0; i < count; i++) {
    uint8_t spot[addr::kHotspotHidden + 1];
    if (!mem_.read_pointer(list + i * addr::kHotspotSize, spot, sizeof spot)) return {};
    int16_t id;
    std::memcpy(&id, spot, 2);
    if (spot[addr::kHotspotHidden] != 255) all.push_back(id);
  }
  return all;
}

std::vector<Thing> GameState::things() const {
  const auto shot = snapshot();
  uint32_t list = 0, count = 0;
  if (!shot || !mem_.read_pointer(*shot + addr::kHotspots, &list, 4) || !mem_.read_pointer(*shot + addr::kHotspotCount, &count, 4) || count > 300)
    return {};
  std::vector<Thing> all;
  std::vector<std::pair<int, int>> doubles;  // a thing, and the one it only repeats
  for (uint32_t i = 0; i < count; i++) {
    uint8_t spot[addr::kHotspotSize];
    if (!mem_.read_pointer(list + i * addr::kHotspotSize, spot, sizeof spot)) return {};
    auto number = [&](size_t at) {
      int16_t v;
      std::memcpy(&v, spot + at, 2);
      return static_cast<int>(v);
    };
    if (!spot[addr::kHotspotTouchable]) continue;
    if (!number(10) || !number(12)) continue;  // nowhere in the picture: the key card before the safe is open
    const auto* name = reinterpret_cast<const char*>(spot + addr::kHotspotName);
    Thing thing{number(0), number(6), number(8), number(10), number(12), {name, strnlen(name, sizeof spot - addr::kHotspotName)}};
    if (spot[addr::kHotspotHidden] != 255) thing.look = spot[addr::kHotspotHidden];
    thing.is_exit = has_class(thing.id, addr::kExitClass).value_or(false);
    const auto exit = std::ranges::find(kExits, thing.id, [](const auto& e) { return static_cast<int>(e.object); });
    if (thing.is_exit && exit != std::end(kExits) && exit->same_as) {
      if (exit->same_as == thing.id) continue;
      doubles.push_back({thing.id, exit->same_as});
    }
    if (const auto piece = std::ranges::find(addr::kPieces, thing.id, [](const auto& e) { return e.id; }); piece != std::end(addr::kPieces))
      doubles.push_back({thing.id, piece->same_as});
    if (thing.is_exit && exit != std::end(kExits))
      thing.way = exit->way == 'l' ? ExitWay::Left : exit->way == 'r' ? ExitWay::Right : exit->way == 'a' ? ExitWay::Away : ExitWay::Near;
    if (thing.id == addr::kTurnstile) thing.height = addr::kInTurnstile - thing.y;
    thing.hands_first = thing.id == addr::kCurveRamp || thing.id == addr::kCane;
    all.push_back(std::move(thing));
  }
  for (const auto& [id, same] : doubles)
    if (std::ranges::find(all, same, &Thing::id) != all.end()) std::erase_if(all, [id](const Thing& t) { return t.id == id; });
  if (room() == addr::kCraneRoom && flag(addr::kOnCraneGround).value_or(false)) add_yard(all);
  for (const auto& p : addr::kStandingPlaces)
    if (room() == p.room && (p.flag < 0 || flag(p.flag).value_or(false)))
      all.push_back({.id = p.id, .x = p.x, .y = p.y, .width = p.width, .height = p.height, .english = "", .step_on = true});
  if (room() == addr::kStadium) add_stadium(all);
  if (room() == addr::kMinefield) add_field(all);
  if (room() == addr::kTruckFront || room() == addr::kAbyss) add_chase(all);
  return all;
}

// The game keeps its cars and its dog apart from the things that never move.
void GameState::add_yard(std::vector<Thing>& all) const {
  const bool meat = flag(addr::kMeatGiven).value_or(false);
  for (int id = addr::kDog; id <= addr::kLastCar; id++) {
    const auto a = actor(id);
    if (!a || a->room != addr::kCraneRoom || has_class(id, addr::kUntouchableClass).value_or(true) || (id == addr::kDog && meat)) continue;
    const int wide = id == addr::kDog ? 16 : 64, high = id == addr::kDog ? 8 : 20;
    const int from = meat && var(addr::kMeatCar) == id ? addr::kYardIdsWithDog : addr::kYardIds;
    all.push_back({.id = from + id, .x = a->x - wide / 2, .y = a->y - high, .width = wide, .height = high, .english = ""});
  }
}

std::vector<int> GameState::carried() const {
  const auto list = get<uint32_t>(mem_, addr::kCarriedList), length = get<uint32_t>(mem_, addr::kCarriedLength), owners = get<uint32_t>(mem_, addr::kOwners);
  if (!list || !length || !owners) return {};
  std::vector<int> all;
  for (int i = 0; i < std::min(*length, 300); i++) {
    uint16_t object = 0;
    uint8_t owner = 0;
    if (mem_.read_pointer(*list + 2 * i, &object, 2) && object && mem_.read_pointer(*owners + object, &owner, 1) && owner == addr::kBen)
      all.push_back(object);
  }
  return all;
}

std::optional<bool> GameState::in_control() const {
  const auto shot = snapshot();
  uint8_t v;
  return shot && mem_.read_pointer(*shot + addr::kInControl, &v, 1) ? std::optional(v != 0) : std::nullopt;
}

bool GameState::usual_controls() const {
  return in_control().value_or(false) && controls() == Controls::Usual && var(addr::kDialMode) == addr::kDialClosed;
}

Controls GameState::controls() const {
  const int here = room().value_or(0), script = var(addr::kClickScript).value_or(0);
  if (here == addr::kRoadRoom) return Controls::Unknown;  // riding: the keys steer and strike, though the script may be the usual one
  if (script == addr::kUsualClicks) return Controls::Usual;
  if (script == addr::kChoiceClicks) return Controls::Conversation;
  for (const auto& c : kClickScripts)
    if (c.room == here && c.script == script) return c.meaning;
  return Controls::Unknown;
}

std::vector<Thing> GameState::close_up() const {
  const int here = room().value_or(0);
  std::vector<Thing> all;
  // The words on a monitor are what the script engine calls verbs.
  const auto verbs = get<uint32_t>(mem_, addr::kVerbs), words = get<uint32_t>(mem_, addr::kVerbWords), count = get<uint32_t>(mem_, addr::kVerbCount);
  const bool monitor = here == 169 || here == 170;
  const uint32_t lines = monitor && verbs && words ? std::min<uint32_t>(count.value_or(0), 100u) : 0u;
  for (uint32_t i = 0; i < lines; i++) {
    uint8_t verb[addr::kVerbSize];
    if (!mem_.read_pointer(*verbs + i * addr::kVerbSize, verb, sizeof verb)) break;
    int32_t number;
    std::memcpy(&number, verb, 4);
    uint32_t at = 0;
    if (verb[addr::kVerbActive] != 1 || !mem_.read_pointer(*words + 4 * i, &at, 4) || !at) continue;
    std::string text;
    for (char c; text.size() < 100 && mem_.read_pointer(at + addr::kVerbWordsHeader + static_cast<uint32_t>(text.size()), &c, 1) && c;) text += c;
    if (text.find_first_not_of(' ') != std::string::npos)
      all.push_back({.id = here * 1000 + number, .x = 0, .y = 0, .width = 0, .height = 0, .english = text, .click = Thing::Click::Line});
  }
  for (const auto& s : kSpots) {
    if (s.id / 1000 != here) continue;
    Thing thing{.id = s.id, .x = s.x, .y = s.y, .width = 0, .height = 0, .english = "", .click = Thing::Click::Place, .turn_down = {s.down_x, s.down_y}};
    if (s.down_x) thing.value = table(addr::kSafeNumbers, s.id % 1000).value_or(6) - 6;
    all.push_back(thing);
  }
  return all;
}

int number_for_game(int id) {
  for (int from : {addr::kYardIds, addr::kYardIdsWithDog, addr::kFieldThings})
    if (id >= from && id < from + addr::kActorCount) return id - from;
  return id;
}

std::optional<Derby> GameState::derby() const {
  const auto over = flag(addr::kDerbyOver), stalled = flag(addr::kOrangeStalled);
  const auto landed = var(addr::kLandedCar);
  if (room() != addr::kArena || !over || *over || !stalled || !landed) return std::nullopt;
  Derby derby{.orange_stalled = *stalled};
  for (Car car : {Car::Ben, Car::Mo, Car::Blue, Car::Orange, Car::Green}) {
    const int id = static_cast<int>(car);
    const auto place = actor(id);
    const auto heading = table(addr::kCarHeading, id), speed = table(addr::kCarSpeed, id), stun = table(addr::kCarStun, id), air = table(addr::kCarAir, id);
    const auto raised = has_class(id, addr::kOnRampClass);
    if (!place || place->room != addr::kArena || !heading || !speed || !stun || !air || !raised) return std::nullopt;
    CarNow now{place->x, place->y, *heading, *speed, *stun, *air};
    const auto within = [&](const addr::Area& a) { return now.x >= a.left && now.x <= a.right && now.y >= a.top && now.y <= a.bottom; };
    // The mark alone is not enough: a car knocked off a side keeps it.
    if (*raised && !now.air) now.ramp = within(addr::kLeftRamp) ? RampPart::Left : within(addr::kRightRamp) ? RampPart::Right : RampPart::None;
    derby.cars[car] = now;
    if (*landed == id) derby.landed = car;
  }
  return derby;
}
