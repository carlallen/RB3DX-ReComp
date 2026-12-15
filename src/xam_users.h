// rb3dx - ReXGlue Recompiled Project

#pragma once

namespace rex::kernel {
class TitleRuntime;
}  // namespace rex::kernel

namespace rb3dx {

/**
 * Finds the SDK's profile in the loaded title, so each user's save calls can use that user's
 * profile. Call from OnTitleLaunch. When the profile is not found, every user shares the saves of
 * the SDK's profile, and the log says so.
 */
void AttachUsers(rex::kernel::TitleRuntime& title);

/**
 * Tells the game that the sign-ins changed (XN_SYS_SIGNINCHANGED), after SetSignIn. Does nothing
 * before the title runs. Any thread.
 */
void NotifySignInChanged();

}  // namespace rb3dx
