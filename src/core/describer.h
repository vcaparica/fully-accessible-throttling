#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/mod_text.h"

// Finds the moment to describe what a cutscene shows. Its lines are in text\scenes.*.txt, "event.milliseconds = text":
//   film.NAME       the film NAME begins         voice.NUMBER   the line with this voice begins
//   room.FROM-TO    the picture changes          car.WHO        the inside of a car, and who is at the wheel
//   thing.NUMBER    the room begins to show it   room.0-69      the game's screen saver
//   scene.ROOM      the controls are taken from the player in this room
//   names.end       "The End", after all the names at the end of the game
//   flag.NUMBER     the game sets this flag: something that is only heard, such as the alarm at the gas tower
//   road.PART       a part of a ride begins, by its number in the program: docs/findings/2026-12-road-and-fights.md
// event.short is what is said, at once, when the event was seen before. Without it, a film is told only as far as it was
// not told yet, until a new game begins; everything else is told again, for it answers what the player does.
class Describer {
 public:
  // The lines may change their content with the language, but not their place.
  explicit Describer(const ModText& scenes) : scenes_(scenes) {}

  void event(const std::string& name, int64_t now_ms);
  void film_over(int64_t now_ms);
  void voice(size_t letters, int64_t now_ms);  // a character begins to speak
  void skipped();                              // the player has cut the character short
  void scene_skipped();
  void reset();                                // another game was loaded

  // free: the player can act, so the scene is over.
  std::optional<std::string> update(int64_t now_ms, bool free);
  std::string last() const { return scenes_.get(last_); }

 private:
  struct Line {
    std::string event, key;  // the text is looked up when it is said, for the language can change before
    int64_t due, began, heard;  // heard: when it could be said, after the character who was speaking
    bool film, first, kept = false;  // kept: the scene was too short for it
  };
  void drop_ended(int64_t now_ms, bool films_only);

  const ModText& scenes_;
  std::vector<Line> waiting_;
  std::set<std::string> seen_;  // and told: the events, and the keys of the lines
  int64_t speaking_until_ = 0;
  std::string last_;  // the key of the last one said
};
