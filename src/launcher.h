// rb3dx - ReXGlue Recompiled Project

#pragma once

#include <filesystem>

namespace rex::app {
class App;
}  // namespace rex::app

namespace rb3dx {

class ProfileStore;

/**
 * Shows the launcher in the game window until the players press Play, then signs in the profile
 * each player picked on the slot of their controller (see SetSignIns), and sets what the game
 * detects on each slot (see SetSlotTypes).
 *
 * @param types_file The file that keeps the type of each slot between launches.
 * @return False when the window was closed instead.
 */
bool RunLauncher(rex::app::App& app, ProfileStore& profiles,
                 const std::filesystem::path& types_file);

}  // namespace rb3dx
