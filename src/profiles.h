// rb3dx - ReXGlue Recompiled Project
//
// Which player profile is signed in on each controller slot.
//
// The SDK knows one profile and signs it in on user 0 at boot. This project keeps its own table
// instead, and every slot starts signed out. src/xam_users.cpp answers the game's sign-in
// questions from this table. Profiles are signed in later, with SetSignIns.

#pragma once

#include <array>
#include <optional>
#include <string>

#include <rex/types.h>

namespace rb3dx {

/** The four controller slots of the console, which the game calls users. */
inline constexpr u32 kMaxUsers = 4;

/** Longest name the game shows: 15 characters and the terminator. */
inline constexpr size_t kMaxNameLength = 15;

/**
 * The XUID of the SDK's one profile. The profile that has it keeps the saves made before this
 * project had profiles of its own.
 */
inline constexpr u64 kSdkProfileXuid = 0xB13EBABEBABEBABEull;

struct Profile {
  u64 xuid = 0;
  std::string name;
};

/** The profile signed in on each slot, or nothing for a signed out slot. */
using SignIns = std::array<std::optional<Profile>, kMaxUsers>;

/** Sets the sign-ins the game sees. Any thread. */
void SetSignIns(const SignIns& sign_ins);

/** Returns the profile signed in on a slot, or nothing. Any thread. */
std::optional<Profile> GetSignIn(u32 user);

}  // namespace rb3dx
