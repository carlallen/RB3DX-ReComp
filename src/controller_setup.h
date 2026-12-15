// rb3dx - ReXGlue Recompiled Project

#pragma once

namespace rb3dx {

/**
 * Adds the controller setup overlay. The game does not see a controller until it has pressed A
 * and its player has picked what kind of controller it is (see SetSlotReady). A controller that
 * disconnects is hidden again and asks again on its next A press. Call once, from OnTitleLaunch.
 */
void StartControllerSetup();

}  // namespace rb3dx
