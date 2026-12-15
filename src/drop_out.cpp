// rb3dx - ReXGlue Recompiled Project
//
// The game's "Drop out" signs the player out and disconnects their controller, so it asks for its
// type again on its next A press.
//
// Addresses are for the Rock Band 3 Deluxe default.xex (title 45410914, v0.0.5.1). Found by
// logging the handlers of the game's user messages while players dropped out:
//
// - sub_825DF898 handles "attempt_remove_user", which the drop-out menu sends.
// - sub_825DF840 handles "remove_user", which removes the player. The game also sends it on its
//   own, so a removal counts as a drop-out only inside attempt_remove_user.
//
// The message does not say which pad the player is on in a form found so far. Each player drops
// out from their own menu, so it is the pad that last pressed a button, as the game read it
// (see NotePadPress).

#include "generated/default/rb3dx_funcs.h"

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>

#include "controller_setup.h"

namespace {

// Set while the drop-out menu's attempt_remove_user runs. Guest code runs on host threads, so a
// thread_local follows the guest thread.
thread_local bool t_in_attempt = false;

}  // namespace

// __imp__<name> is the recompiled function itself, which a hook on <name> replaces.
REX_EXTERN(__imp__sub_825DF898);
REX_EXTERN(__imp__sub_825DF840);

// attempt_remove_user
REX_HOOK_RAW(sub_825DF898) {
  const bool outer = t_in_attempt;
  t_in_attempt = true;
  __imp__sub_825DF898(ctx, base);
  t_in_attempt = outer;
}

// remove_user
REX_HOOK_RAW(sub_825DF840) {
  __imp__sub_825DF840(ctx, base);
  if (t_in_attempt) {
    rb3dx::DropOutLastPad();
  }
}
