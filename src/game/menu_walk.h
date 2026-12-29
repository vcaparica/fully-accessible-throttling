#pragma once

// The main menu, the pause menu, Help and Options and Bonus are walked as one list: Up and Down move through it, Left and Right do nothing.
// Both are called on the game's own thread, for every key of the game's window that goes down or up; codes are those of Windows.
// True: the game must not see the key.
bool menu_arrow_down(int code, bool repeated);  // repeated: Windows sends it again because the key is held
bool menu_arrow_up(int code);

// True once after a key was pressed at an end of the list: the button there is to be said again.
bool take_menu_repeat();
