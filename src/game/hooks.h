#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "core/explorer.h"
#include "core/line_box.h"
#include "core/loc_table.h"
#include "core/ride_signs.h"

// Installs the hooks, or none of them if the program's code is not what we expect.
bool install_hooks();

// The lines spoken in the game since the last call, as the script engine had them.
// The films between scenes: the name when one begins, nothing when it is over.
struct FilmNews {
  std::string name;
  uint64_t when;
};
std::vector<FilmNews> take_film_news();
bool credits_ended();                                 // the last words have come on the screen
std::optional<std::string> take_credits(bool wanted, Letters letters);  // names that have come on the screen; not wanted: they are forgotten
LineBox::Taken take_spoken_lines();
void spoken_line_skipped(bool scene);  // the player has pressed the key for it

void turn_key_pressed(bool right);  // Left or Right, once for each time it goes down

RideSigns take_ride_signs();
void press_right_button();  // of the mouse, for the game only

// The text language chosen in the game's settings. Nothing until the game has loaded its texts.
std::optional<Lang> current_language();

// Whether the routine that highlights a control is where it was found. If not, the menus keep the game's own arrow keys.
bool can_highlight();

// The menus seen opening or closing, the one that did so last at the end. They may be gone by now.
std::vector<uint32_t> opened_menus();

// The room as it was a moment ago, read on the game's own thread.
struct RoomNow {
  int room = 0;
  bool usual_controls = false;
  bool in_control = false, choosing = false, close_up = false;  // choosing: a conversation
  std::vector<Thing> things;
  std::vector<int> carried;
  int ben_x = 160, ben_y = 200;
};
RoomNow room_now();

// The panel with the choices of a conversation; 0 if none was shown yet. It may be out of date.
uint32_t choice_panel();

// Asks the game to have Ben do something. Forgotten if the player has lost the controls by then.
void give_order(const Order& order);
