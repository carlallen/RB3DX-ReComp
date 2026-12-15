// rb3dx - ReXGlue Recompiled Project

#include <rex/app/title_app.h>
#include <rex/path_settings.h>

#include "dlc_folder.h"
#include "generated/default/rb3dx_init.h"
#include "controller_setup.h"
#include "profiles.h"
#include "xam_users.h"

class Rb3dxApp : public rex::app::TitleApp {
 public:
  Rb3dxApp() : TitleApp("rb3dx", GetRecompiledModule()) {}

 protected:
  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    // Song packs dropped into dlc\ in the project folder. The path is relative to the working
    // directory, like title.game_root, and run_game.bat starts the game in the project folder.
    rb3dx::SyncDlcFolder(title, "dlc");
    rb3dx::AttachUsers(title);
    return TitleApp::OnTitleLaunch(title);
  }
};

// Like REX_TITLE_APP, with the controller setup overlay shown while the game runs. The launcher
// (src/launcher.cpp, RunLauncher) is set aside for now: the game starts with no players, and each
// controller joins through the overlay when it presses A.
static int Rb3dxMain(Rb3dxApp& app, const rex::CLIArgList& args) {
  if (app.Init(args) && !rex::app::IsShutdownRequested()) {
    const std::filesystem::path user_root = REX_PATHS().user_root.Get();
    rb3dx::ProfileStore profiles(user_root / "profiles.txt");
    profiles.Load();
    rb3dx::ControllerSetup setup(app, profiles, user_root / "controller_types.txt");
    if (app.LaunchTitle()) {
      app.Run();
    }
  }
  return app.Shutdown();
}

REX_TITLE_APP_MAIN(Rb3dxApp, Rb3dxMain)
