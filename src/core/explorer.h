#pragma once
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/names.h"

// The game's own numbers for what can be done.
enum class Action { Use = 7, Look = 8, Hands = 9, Kick = 5, Mouth = 10, Walk = 11, WalkToPoint = 12, Click = 1001, ClickLine = 1002 };

struct Order {
  Action action;
  int object, second = 0;  // for WalkToPoint and Click: x and y
  bool operator==(const Order&) const = default;
};

// What the player hears, and what the game is asked to do, if anything.
struct Answer {
  std::string text;
  std::optional<Order> order{};
};

// The things of the room and those Ben carries, gone through from the keyboard.
class Explorer {
 public:
  // The words may change their content with the language, but not their place.
  Explorer(Names names, const ModText& own, const ModText& rooms) : names_(names), own_(own), rooms_(rooms) {}

  // What is there now. Only while the player has the usual controls.
  void update(int room, std::vector<Thing> things, std::vector<int> carried, int ben_x, int ben_y);

  std::string next(int step);         // thing
  Answer next_action(int step);       // or turns a number up or down
  Answer nth(size_t number);          // of a close-up: acts on it at once
  std::string news();                 // what has changed in a close-up by itself
  Answer act();                       // the chosen action on the chosen thing
  Answer act(Action action);          // this one, without changing the choice
  std::string open_or_close();        // the list of carried things
  std::string cancel();               // stops using a thing or closes the list; empty if there was nothing to stop
  void point_at(int id);              // chooses it in silence, unless the player is at the carried things
  bool busy() const { return list_open_ || using_; }  // cancel() has something to do
  std::string description() const;
  std::string arrival() const;        // where Ben is and how much there is

 private:
  struct Entry {
    int id;
    std::string name, place;
    std::string text() const { return place.empty() ? name : name + ", " + place; }
  };
  std::vector<Entry> entries() const;  // of the open list, or of the room
  std::optional<size_t> index() const;  // of the choice, if it is still there
  void choose(std::optional<int> id);
  std::string gone() const;
  std::string action_name(Action action) const;
  std::vector<Action> actions() const;
  Answer do_it(Action action);
  bool close_up() const { return !things_.empty() && things_[0].click != Thing::Click::No; }
  std::string carried_name(int id) const;
  std::string room_name(int room) const;
  std::string how_many() const;

  Names names_;
  const ModText& own_;
  const ModText& rooms_;
  int room_ = -1, ben_x_ = 0, ben_y_ = 0;
  std::vector<Thing> things_;  // from left to right
  std::vector<int> carried_;
  std::optional<int> chosen_;  // of the open list
  std::optional<int> instead_;  // what the player had chosen before point_at chose something
  std::string chosen_name_;
  size_t place_ = 0;           // of the choice, for when it disappears
  size_t action_ = 0;
  bool list_open_ = false;
  std::optional<int> using_;
  struct {
    std::optional<int> id;
    size_t action = 0, place = 0;
    std::string name;
  } in_room_;  // the choice while the list is open
  std::string news_;
  std::optional<int> left_by_;       // the exit Ben was last sent to
  std::map<int, std::pair<int, bool>> leads_to_;  // exit; room, and whether into its close-up
};
