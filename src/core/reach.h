#pragma once

// Weapons: 0 chain, 1 chainsaw, 2 mace, 3 board, 4 wrench, 5 boot, 6 hand, 7 fertilizer.
// The opponent is always on Ben's right. A hit needs reach, but reach does not promise a hit.
bool in_reach(int weapon, int ben_x, int foe_x);
bool too_near(int weapon, int ben_x, int foe_x);  // nearer than the weapon can hit
