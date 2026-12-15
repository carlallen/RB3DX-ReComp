// rb3dx - ReXGlue Recompiled Project
//
// Controller setup while the game runs. The game starts with no controllers: each one stays hidden
// from it until its player presses A, picks a profile and an instrument in an overlay, and
// confirms. The controller then gets the lowest free game pad, the profile signs in on that pad,
// and the game is told the sign-ins changed. A controller that is unplugged frees its pad and
// signs its profile out.

#pragma once

#include <filesystem>
#include <memory>

namespace rex::app {
class App;
}

namespace rb3dx {

class ProfileStore;

/** The overlay. Keep it alive while the game runs. */
class ControllerSetup {
 public:
  /**
   * Adds the overlay to the app's UI.
   *
   * @param types_file Keeps each slot's last instrument, which the overlay offers first.
   */
  ControllerSetup(rex::app::App& app, ProfileStore& profiles, std::filesystem::path types_file);
  ~ControllerSetup();

  ControllerSetup(const ControllerSetup&) = delete;
  ControllerSetup& operator=(const ControllerSetup&) = delete;

 private:
  class Dialog;
  std::unique_ptr<Dialog> dialog_;
  struct Shown;
  std::unique_ptr<Shown> shown_;
};

}  // namespace rb3dx
