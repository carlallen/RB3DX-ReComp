// rb3dx - ReXGlue Recompiled Project

#include "profiles.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <format>
#include <fstream>
#include <mutex>
#include <random>
#include <shared_mutex>
#include <system_error>

#include <rex/logging/log_category.h>
#include <rex/string/text.h>

namespace rb3dx {
namespace {

namespace fs = std::filesystem;

std::string Trim(std::string_view text) {
  const auto is_space = [](unsigned char c) { return std::isspace(c) != 0; };
  while (!text.empty() && is_space(text.front())) {
    text.remove_prefix(1);
  }
  while (!text.empty() && is_space(text.back())) {
    text.remove_suffix(1);
  }
  return std::string(text);
}

bool SameName(std::string_view a, std::string_view b) {
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) {
    return std::tolower(x) == std::tolower(y);
  });
}

// A title rejects an XUID with bit 54 or 55 set. The SDK's XUID starts with 0xB13E, which has
// both clear, so new XUIDs keep that prefix and take 48 random bits.
u64 NewXuid(const std::vector<Profile>& taken) {
  std::random_device device;
  std::mt19937_64 random(
      (static_cast<u64>(device()) << 32) ^ device() ^
      static_cast<u64>(std::chrono::steady_clock::now().time_since_epoch().count()));
  for (;;) {
    const u64 xuid = 0xB13E'0000'0000'0000ull | (random() & 0x0000'FFFF'FFFF'FFFFull);
    const bool used = xuid == kSdkProfileXuid ||
                      std::any_of(taken.begin(), taken.end(),
                                  [xuid](const Profile& p) { return p.xuid == xuid; });
    if (!used) {
      return xuid;
    }
  }
}

std::shared_mutex g_sign_in_mutex;
SignIns g_sign_ins;  // Every slot starts signed out.

}  // namespace

ProfileStore::ProfileStore(fs::path file) : file_(std::move(file)) {}

void ProfileStore::Load() {
  profiles_.clear();
  std::ifstream in(file_);
  std::string line;
  int line_number = 0;
  while (in && std::getline(in, line)) {
    ++line_number;
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.empty() || line.front() == '#') {
      continue;
    }
    const size_t tab = line.find('\t');
    u64 xuid = 0;
    const char* end = line.data() + (tab == std::string::npos ? line.size() : tab);
    const auto parsed = std::from_chars(line.data(), end, xuid, 16);
    std::string name = tab == std::string::npos ? std::string() : Trim(line.substr(tab + 1));
    if (parsed.ec != std::errc() || parsed.ptr != end || !xuid || name.empty()) {
      REXLOG_WARN("profiles: line {} of '{}' is not 'XUID<tab>name', skipped", line_number,
                  rex::string::PathToUTF8(file_));
      continue;
    }
    if (name.size() > kMaxNameLength) {
      name.resize(kMaxNameLength);
    }
    profiles_.push_back({xuid, std::move(name)});
  }

  if (profiles_.empty()) {
    // The SDK's profile, so the saves made before this file existed stay with it.
    profiles_.push_back({kSdkProfileXuid, "User"});
    REXLOG_INFO("profiles: no profiles in '{}', starting with 'User'",
                rex::string::PathToUTF8(file_));
    Save();
  }
}

bool ProfileStore::Save() const {
  std::error_code error;
  fs::create_directories(file_.parent_path(), error);

  fs::path temp = file_;
  temp += ".new";
  {
    std::ofstream out(temp, std::ios::trunc);
    out << "# rb3dx profiles: the XUID in hex, a tab, then the name. Saves are kept per XUID,\n"
           "# in the folder of the same name next to this file, so keep a profile's XUID when\n"
           "# you edit it.\n";
    for (const Profile& profile : profiles_) {
      out << std::format("{:016X}\t{}\n", profile.xuid, profile.name);
    }
    if (!out) {
      REXLOG_ERROR("profiles: could not write '{}'", rex::string::PathToUTF8(temp));
      return false;
    }
  }
  fs::rename(temp, file_, error);
  if (error) {
    REXLOG_ERROR("profiles: could not replace '{}': {}", rex::string::PathToUTF8(file_),
                 error.message());
    return false;
  }
  return true;
}

std::string ProfileStore::CheckName(std::string_view name,
                                    std::optional<size_t> ignore_index) const {
  const std::string trimmed = Trim(name);
  if (trimmed.empty()) {
    return "Type a name.";
  }
  if (trimmed.size() > kMaxNameLength) {
    return "Names can have at most 15 characters.";
  }
  if (!std::isalpha(static_cast<unsigned char>(trimmed.front()))) {
    return "Names start with a letter.";
  }
  for (unsigned char c : trimmed) {
    if (!std::isalnum(c) && c != ' ') {
      return "Names can only have letters, digits and spaces.";
    }
  }
  for (size_t i = 0; i < profiles_.size(); ++i) {
    if (i != ignore_index && SameName(profiles_[i].name, trimmed)) {
      return "Another profile has that name.";
    }
  }
  return {};
}

std::optional<size_t> ProfileStore::Create(std::string_view name) {
  if (!CheckName(name).empty()) {
    return std::nullopt;
  }
  profiles_.insert(profiles_.begin(), {NewXuid(profiles_), Trim(name)});
  REXLOG_INFO("profiles: created '{}' ({:016X})", profiles_.front().name, profiles_.front().xuid);
  Save();
  return 0;
}

bool ProfileStore::Rename(size_t index, std::string_view name) {
  if (index >= profiles_.size() || !CheckName(name, index).empty()) {
    return false;
  }
  REXLOG_INFO("profiles: renamed '{}' to '{}'", profiles_[index].name, Trim(name));
  profiles_[index].name = Trim(name);
  Save();
  return true;
}

void ProfileStore::MoveToFront(u64 xuid) {
  const auto it = std::find_if(profiles_.begin(), profiles_.end(),
                               [xuid](const Profile& p) { return p.xuid == xuid; });
  if (it == profiles_.end() || it == profiles_.begin()) {
    return;
  }
  std::rotate(profiles_.begin(), it, it + 1);
  Save();
}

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

u32 SignInMask() {
  std::shared_lock lock(g_sign_in_mutex);
  u32 mask = 0;
  for (u32 user = 0; user < kMaxUsers; ++user) {
    if (g_sign_ins[user]) {
      mask |= 1u << user;
    }
  }
  return mask;
}

}  // namespace rb3dx
