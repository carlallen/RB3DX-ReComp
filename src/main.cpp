// rb3dx - ReXGlue Recompiled Project

#include <rex/app/title_app.h>
#include <rex/logging/log_category.h>

#include "controller_setup.h"
#include "dlc_folder.h"
#include "exit_button.h"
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

  // Closes the program when the player picks Exit Game. For the rest the SDK asks whether to restart
  // the game: after an error, and when Deluxe reboots it to apply a setting.
  void OnTitleExit(rex::kernel::TitleExitReason reason) override {
    if (reason == rex::kernel::TitleExitReason::kNormalExit && rb3dx::HasPlayerExited()) {
      REXLOG_INFO("the game exited, closing");
      RequestShutdown();
      return;
    }
    TitleApp::OnTitleExit(reason);
  }
};

REX_TITLE_APP(Rb3dxApp)
