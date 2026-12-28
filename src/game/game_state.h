#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "core/explorer.h"
#include "core/field.h"
#include "core/things.h"
#include "scenes/meter_watch.h"
#include "scenes/truck_watch.h"

struct RampSigns;
struct StadiumSigns;

struct Memory {
  virtual ~Memory() = default;
  // An address inside the program, before relocation.
  virtual bool read(uint32_t va, void* out, size_t n) const = 0;
  // A run-time pointer that was itself read from memory.
  virtual bool read_pointer(uint32_t pointer, void* out, size_t n) const = 0;
  // How far the program was moved when it was loaded.
  virtual uint32_t moved_by() const { return 0; }
};

struct ActorView {
  int id, room, x, y;
};

struct Rider {
  int damage, max_damage, x, weapon;
};

struct Fight {
  int rider;
  Rider ben, foe;
};

struct Ride {
  int part = 0;                     // which part of a ride is running
  int weapon = 6;                   // in Ben's hand: chain, chainsaw, mace, board, wrench, boot, hand, fertilizer
  int chosen = 6;                   // in the picture in the corner; the hand follows a moment later
  std::array<bool, 8> carried{};    // the same order
  std::optional<Fight> fight;
  int foe_action = 0;               // what the opponent's arm is doing
  int ben_x = 160;                  // 0 to 320
};

// Where the magnet can be: columns from the left, rows from the back.
struct Cell {
  int column = 0, row = 0;
  bool operator==(const Cell&) const = default;
};

struct Crane {
  Cell magnet;
  int height = 0;            // 0 to 3
  bool power = false;
  int held = 0, below = 0;   // cars, by the number of their actor; below, the highest one
  bool touching = false;     // the magnet is right on the car below
  std::optional<Cell> meat;  // the car in which the dog got the meat
  int meat_car = 0;          // its number, 0 before
  bool meat_held = false;
  std::optional<Cell> dog;   // while it still runs about
  bool settled = true;       // no lever is being pulled
  bool operator==(const Crane&) const = default;
};

// The cars of the derby, by the number of their actor. The Boom-Boom Brothers are in the blue one.
enum class Car { Ben = 1, Mo = 3, Blue = 5, Orange = 6, Green = 7 };
enum class RampPart { None, Left, Right };

struct CarNow {
  int x = 0, y = 0;
  int heading = 0;  // in degrees: 0 right, 90 up, as on the screen
  int speed = 0;
  int stun = 0;     // how long it still cannot drive
  int air = 0;      // steps left above the ground: 4 at the start of a jump, 2 when falling off a side
  RampPart ramp = RampPart::None;
  bool operator==(const CarNow&) const = default;
};

struct Derby {
  std::map<Car, CarNow> cars;
  std::optional<Car> landed;  // came down from a jump just now
  bool orange_stalled = false;
};

enum class Controls { Unknown, Usual, Conversation, CloseUp };

class GameState {
 public:
  explicit GameState(const Memory& memory) : mem_(memory) {}
  std::optional<int> room() const;
  std::string asked() const;  // a question or a message over the picture, in the game's English
  std::optional<int> var(int index) const;
  std::optional<int> table(int var, int row, int column) const;
  std::optional<int> table(int var, int index) const { return table(var, 0, index); }
  std::optional<bool> flag(int index) const;
  std::optional<bool> has_class(int object, int number) const;
  std::optional<ActorView> actor(int id) const;
  std::optional<Fight> fight() const;
  std::optional<Ride> ride() const;        // nothing away from the road
  std::optional<Crane> crane() const;      // nothing outside its cab
  std::optional<Derby> derby() const;      // nothing outside the arena, nor once the fight is over
  StadiumSigns stadium() const;
  std::optional<Field> field() const;      // nothing outside the minefield
  std::optional<std::pair<int, int>> clicked_place(int object) const;  // for orders whose script asks where the click was
  bool out_of_reach(const Order& order) const;  // the thing is seen, but a click would not reach it
  std::optional<Meters> meters() const;    // nothing away from the factory wall
  std::optional<Truck> truck() const;      // nothing outside the last chase
  RampSigns ramp() const;                  // of the Cavefish
  std::vector<int> drawn() const;          // the things the room shows now, touchable or not
  std::vector<Thing> things() const;       // what can be touched in the room now
  std::vector<int> carried() const;        // object numbers
  std::optional<bool> in_control() const;  // the player may give orders
  Controls controls() const;               // what a click means here, also while nobody may click
  bool usual_controls() const;             // the player may give orders, and they are the usual ones
  std::vector<Thing> close_up() const;     // what can be clicked in a close-up

 private:
  void add_yard(std::vector<Thing>& all) const;
  void add_chase(std::vector<Thing>& all) const;
  void add_field(std::vector<Thing>& all) const;
  void add_stadium(std::vector<Thing>& all) const;
  std::optional<uint32_t> snapshot() const;
  const Memory& mem_;
};

// The cars and the dog below the crane have the numbers of actors, which are also those of objects.
// In the lists they are 28100 more, and the car with the dog in it 28200 more; the bunnies of the minefield, 95100 more.
int number_for_game(int id);

bool is_supported_build(uint32_t timestamp, uint32_t image_size);
