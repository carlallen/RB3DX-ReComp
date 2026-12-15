// rb3dx - ReXGlue Recompiled Project
//
// Tells the player's Exit Game apart from Deluxe's reboots, see src/exit_button.cpp.

#pragma once

namespace rb3dx {

// True once the game has run its "exit" script command, which the Exit Game button uses.
bool HasPlayerExited();

}  // namespace rb3dx
