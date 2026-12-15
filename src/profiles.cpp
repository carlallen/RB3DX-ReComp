// rb3dx - ReXGlue Recompiled Project

#include "profiles.h"

#include <mutex>
#include <shared_mutex>

#include <rex/logging/log_category.h>

namespace rb3dx {
namespace {

std::shared_mutex g_sign_in_mutex;
SignIns g_sign_ins;  // Every slot starts signed out.

}  // namespace

void SetSignIns(const SignIns& sign_ins) {
  std::unique_lock lock(g_sign_in_mutex);
  g_sign_ins = sign_ins;
  for (u32 user = 0; user < kMaxUsers; ++user) {
    if (g_sign_ins[user]) {
      REXLOG_INFO("profiles: user {} is '{}' ({:016X})", user, g_sign_ins[user]->name,
                  g_sign_ins[user]->xuid);
    } else {
      REXLOG_INFO("profiles: user {} is signed out", user);
    }
  }
}

std::optional<Profile> GetSignIn(u32 user) {
  if (user >= kMaxUsers) {
    return std::nullopt;
  }
  std::shared_lock lock(g_sign_in_mutex);
  return g_sign_ins[user];
}

}  // namespace rb3dx
