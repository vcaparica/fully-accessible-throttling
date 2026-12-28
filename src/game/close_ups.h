#pragma once
#include "game/addresses.h"
#include "game/game_state.h"

// Rooms whose clicks have a script of their own, by that script's number.
constexpr struct {
  int room, script;
  Controls meaning;
} kClickScripts[] = {
    {54, 152, Controls::Usual},    {55, 154, Controls::Usual},    {61, 2002, Controls::Usual},   {97, 274, Controls::Conversation},
    {12, 77, Controls::Conversation},
    {addr::kCraneRoom, 2009, Controls::CloseUp},
    {3, 2001, Controls::CloseUp},  {10, 2002, Controls::CloseUp}, {44, 2000, Controls::CloseUp}, {63, 2003, Controls::CloseUp},
    {89, 2000, Controls::CloseUp}, {132, 2008, Controls::CloseUp}, {141, 2004, Controls::CloseUp}, {169, 2007, Controls::CloseUp},
    {170, 2003, Controls::CloseUp}};

// Where to click in them, in the order of the list. The names are in text\\names.*.txt under the same number:
// the room times 1000, plus the object or the area in the game's files.
constexpr struct {
  int id, x, y;
  int down_x = 0, down_y = 0;  // for a number: where it is turned down
} kSpots[] = {
    // the truck's cab
    {3033, 160, 28}, {3034, 168, 110}, {3039, 172, 148}, {3037, 192, 140}, {3038, 200, 152}, {3036, 220, 144}, {3035, 216, 160}, {3040, 292, 124},
    // the crane: the lever that moves the magnet, the one that lifts it, the power and the way out
    {28001, 86, 174}, {28002, 69, 191}, {28003, 64, 178}, {28004, 91, 187}, {28005, 47, 172}, {28006, 31, 190}, {28007, 108, 182}, {28008, 8, 60},
    // inside the dumpster
    {10010, 37, 46}, {10009, 80, 82}, {10008, 119, 41},
    // parts of a motorcycle
    {44224, 92, 30}, {44225, 40, 110}, {44221, 108, 80}, {44226, 148, 150}, {44222, 252, 52}, {44223, 280, 132}, {44230, 160, 192},
    // the lock of the safe
    {63001, 108, 14, 79, 48}, {63002, 139, 18, 108, 56}, {63003, 168, 24, 137, 63}, {63004, 195, 30, 169, 71}, {63005, 227, 35, 201, 79},
    {63006, 261, 42, 235, 86}, {63013, 135, 120}, {63348, 160, 192},
    // a photograph
    {89449, 308, 100},
    // the knife game, from the little finger to the thumb
    {132001, 102, 158}, {132002, 96, 126}, {132003, 106, 93}, {132004, 142, 79}, {132005, 206, 99}, {132006, 255, 122}, {132575, 20, 192},
    // the cockpit
    {141626, 40, 128}, {141628, 92, 165}, {141629, 100, 124}, {141630, 116, 160}, {141627, 120, 28}, {141634, 160, 130}, {141632, 204, 126},
    {141633, 212, 160}, {141631, 216, 32}, {141635, 160, 190},
    // the monitors: the way back
    {169656, 160, 12}, {170664, 160, 190}};
