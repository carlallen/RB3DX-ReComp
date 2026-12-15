// rb3dx - ReXGlue Recompiled Project
//
// Player profiles and which of them is signed in on each controller slot.
//
// The SDK knows one profile and signs it in on user 0 at boot. This project keeps its own list of
// profiles and its own sign-in table, and every slot starts signed out. Players sign in with the
// game's sign-in button (src/controller_setup.cpp). src/xam_users.cpp answers the game's sign-in
// questions from the table, and gives each profile its own saves.
//
// Taken from the launcher branch.

#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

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

/**
 * The profiles in <user root>/profiles.txt, one per line: the XUID in hex, a tab, the name. The one
 * used last comes first.
 */
class ProfileStore {
 public:
  explicit ProfileStore(std::filesystem::path file);

  /** Reads the file. A missing file gives one profile, "User", with the SDK's XUID. */
  void Load();

  /** Writes the file. Logs and returns false when it cannot. */
  bool Save() const;

  const std::vector<Profile>& List() const { return profiles_; }

  /**
   * Adds a profile with a new XUID at the front of the list.
   *
   * @return The index of the new profile, or nothing when the name is not valid (see CheckName).
   */
  std::optional<size_t> Create(std::string_view name);

  /** Renames a profile. Its XUID, and so its saves, stay. */
  bool Rename(size_t index, std::string_view name);

  /** Moves a profile to the front of the list, where the one used last belongs. */
  void MoveToFront(u64 xuid);

  /**
   * Checks a name: 1 to 15 letters, digits or spaces, starting with a letter, and not the name of
   * another profile.
   *
   * @param ignore_index A profile whose own name does not count as taken.
   * @return An empty string when the name is fine, otherwise the reason for the player.
   */
  std::string CheckName(std::string_view name, std::optional<size_t> ignore_index = {}) const;

 private:
  std::filesystem::path file_;
  std::vector<Profile> profiles_;
};

/** The profile signed in on each slot, or nothing for a signed out slot. */
using SignIns = std::array<std::optional<Profile>, kMaxUsers>;

/** Sets the sign-ins the game sees. Any thread. */
void SetSignIns(const SignIns& sign_ins);

/** Returns the profile signed in on a slot, or nothing. Any thread. */
std::optional<Profile> GetSignIn(u32 user);

/** The bit mask of signed in slots, bit 0 for user 0, as XN_SYS_SIGNINCHANGED carries it. */
u32 SignInMask();

}  // namespace rb3dx
