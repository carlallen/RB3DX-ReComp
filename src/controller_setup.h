// rb3dx - ReXGlue Recompiled Project

#pragma once

#include <vector>

#include <rex/types.h>

#include "profiles.h"

namespace rex::kernel {
class TitleRuntime;
}  // namespace rex::kernel

namespace rb3dx {

/**
 * Adds the controller overlay and loads the profiles from <user root>/profiles.txt. Call once,
 * from OnTitleLaunch.
 *
 * The game does not see a controller until it has pressed A and its player has picked what kind
 * of controller it is (see SetSlotReady). A controller that disconnects is hidden again and asks
 * again on its next A press.
 */
void StartControllerSetup(rex::kernel::TitleRuntime& title);

/**
 * Opens the sign-in overlay, where each set up controller picks a profile. The game's sign-in
 * button calls this through XamShowSigninUI. When the players are done, the overlay sets the
 * sign-ins (see SetSignIns) and tells the game with XN_SYS_SIGNINCHANGED. Any thread.
 *
 * @param panes How many players the game asked to sign in, as XamShowSigninUI takes it.
 * @param flags The XamShowSigninUI flags.
 */
void OpenSignIn(u32 panes, u32 flags);

/**
 * The profiles a player can sign in with: all but those signed in on other pads, with the one used
 * last first. Any thread.
 */
std::vector<Profile> FreeProfiles(u32 pad);

/**
 * Signs a profile in on a game pad and tells the game with XN_SYS_SIGNINCHANGED. Does nothing when
 * another player has the profile. Any thread.
 */
void SignInProfile(u32 pad, u64 xuid);

/** Whether the game reads no buttons now, because the sign-in overlay is open. Any thread. */
bool IsGameInputPaused();

/**
 * Notes a game pad whose buttons went down, as the game read them. The player who chose a menu
 * item is the last pad noted. Any thread.
 */
void NotePadPress(u32 pad);

/**
 * Drops out the player on the pad that last pressed a button: signs them out, tells the game, and
 * disconnects their controller, which asks for its type again on its next A press. The game's
 * "Drop out" calls this. Any thread.
 */
void DropOutLastPad();

}  // namespace rb3dx
