// rb3dx - ReXGlue Recompiled Project
//
// Player profiles and which of them is signed in on each controller slot.
//
// The SDK knows one profile, signed in on user 0. This project keeps its own list of profiles,
// and the launcher signs one in on each slot whose player joined. src/xam_users.cpp answers the
// game's sign-in questions from that table, and gives each profile its own saves.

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

/** The profiles in <user root>/profiles.txt, one per line: the XUID in hex, a tab, the name. */
class ProfileStore {
 public:
  explicit ProfileStore(std::filesystem::path file);

  /** Reads the file. A missing file gives one profile, "User", with the SDK's XUID. */
  void Load();

  /** Writes the file. Logs and returns false when it cannot. */
  bool Save() const;

  const std::vector<Profile>& List() const { return profiles_; }

  /**
   * Adds a profile with a new XUID.
   *
   * @return The index of the new profile, or nothing when the name is not valid (see CheckName).
   */
  std::optional<size_t> Create(std::string_view name);

  /** Renames a profile. Its XUID, and so its saves, stay. */
  bool Rename(size_t index, std::string_view name);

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

/** The profile signed in on each slot, or nothing for a slot nobody joined. */
using SignIns = std::array<std::optional<Profile>, kMaxUsers>;

/** Sets the sign-ins the game sees. Call before the game launches. Any thread. */
void SetSignIns(const SignIns& sign_ins);

/** Signs a profile in on one user, or signs the user out with nothing. Any thread. */
void SetSignIn(u32 user, const std::optional<Profile>& profile);

/** Returns the profile signed in on a slot, or nothing. Any thread. */
std::optional<Profile> GetSignIn(u32 user);

}  // namespace rb3dx
