// rb3dx - ReXGlue Recompiled Project

#pragma once

#include <filesystem>

namespace rex::kernel {
class TitleRuntime;
}

namespace rb3dx {

// Makes the content packages (CON and LIVE files) in a folder available to the game.
//
// - A new package is installed in place: the file stays in the folder and is opened from there.
// - A package installed earlier is skipped, or enabled again if it was disabled.
// - A package installed from the folder whose file is gone is disabled, not deleted.
// - Subfolders are searched too. Files that are not packages for this game are skipped with a log
//   line.
//
// Call it after the title loads and before it launches. A missing folder does nothing.
void SyncDlcFolder(rex::kernel::TitleRuntime& title, const std::filesystem::path& folder);

}  // namespace rb3dx
