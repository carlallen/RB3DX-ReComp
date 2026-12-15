// rb3dx - ReXGlue Recompiled Project

#include <rex/app/title_app.h>

#include "controller_setup.h"
#include "dlc_folder.h"
#include "generated/default/rb3dx_init.h"
#include "xam_users.h"

class Rb3dxApp : public rex::app::TitleApp {
 public:
  Rb3dxApp() : TitleApp("rb3dx", GetRecompiledModule()) {}

 protected:
  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    // Song packs dropped into dlc/ in the project folder. The path is relative to the working
    // directory, like title.game_root, and run_game.bat and run_game.sh start the game in the
    // project folder.
    rb3dx::SyncDlcFolder(title, "dlc");
    // Each profile keeps its own saves.
    rb3dx::AttachUsers(title);
    // Controllers stay hidden from the game until their player picks what kind they are, and the
    // game's sign-in button opens the profile picker.
    rb3dx::StartControllerSetup(title);
    return TitleApp::OnTitleLaunch(title);
  }
};

REX_TITLE_APP(Rb3dxApp)
