// rb3dx - ReXGlue Recompiled Project
//
// Signs in the launcher's profiles on users 0 to 3 and gives each its own saves.
//
// The SDK (0.15.0) has one profile and signs it in on user 0 only: its XamUser* exports answer
// "no such user" for users 1 to 3, and its XamContent* exports ignore the user and always use that
// profile's XUID. This file replaces the exports the game imports:
//
// - The sign-in questions (XUID, name, state, sign-in info) are answered here from the table the
//   launcher fills (src/profiles.h).
// - The others call the SDK's own export, which rexkernel.dll still exports by name, after
//   changing what the SDK would get wrong for users 1 to 3.
// - The save exports run with the SDK profile's XUID set to the calling user's profile. The SDK
//   keeps saves in user/<XUID>/, so each profile gets its own folder. The XUID is changed under a
//   lock and put back before the export returns. An export that completes later (overlapped) has
//   already taken the XUID by then.

#include "xam_users.h"

#include <atomic>
#include <cstring>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <windows.h>

#include <rex/hid/input_system.h>
#include <rex/kernel/object/notification_broadcaster.h>
#include <rex/kernel/title_runtime.h>
#include <rex/kernel/types/status.h>
#include <rex/logging/log_category.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>
#include <rex/xam/content_manager.h>

#include "controller_types.h"
#include "profiles.h"

namespace rb3dx {
namespace {

namespace k = rex::kernel;

// The XUID field of the SDK's UserProfile, null when it was not found.
std::atomic<u64*> g_sdk_xuid{nullptr};

// The running title, for notifications. Set by AttachUsers.
std::atomic<rex::kernel::TitleRuntime*> g_title{nullptr};
std::mutex g_swap_mutex;

bool IsReadable(const void* address, size_t size) {
  MEMORY_BASIC_INFORMATION info{};
  if (!VirtualQuery(address, &info, sizeof(info)) || info.State != MEM_COMMIT ||
      (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
    return false;
  }
  const auto start = reinterpret_cast<uintptr_t>(address);
  const auto region_end = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
  return start + size <= region_end;
}

// The SDK's UserProfile starts with its XUID, then its name as a std::string. A new SDK profile is
// always XUID 0xB13EBABEBABEBABE named "User", and "User" is short enough to sit inside the
// string: the text at +8, the length 4 at +24 and the capacity 15 at +32.
bool IsSdkProfile(uintptr_t candidate) {
  if (candidate < 0x10000 || candidate % 8 != 0 || candidate > 0x7FFF'FFFF'FFFFull) {
    return false;
  }
  const auto* bytes = reinterpret_cast<const u8*>(candidate);
  if (!IsReadable(bytes, 40)) {
    return false;
  }
  u64 xuid = 0, length = 0, capacity = 0;
  std::memcpy(&xuid, bytes, 8);
  std::memcpy(&length, bytes + 24, 8);
  std::memcpy(&capacity, bytes + 32, 8);
  return xuid == kSdkProfileXuid && std::memcmp(bytes + 8, "User", 5) == 0 && length == 4 &&
         capacity == 15;
}

// The SDK's content manager keeps a reference to the profile. The profile is not reachable
// through the public API, so look for that reference in the content manager object.
u64* FindSdkProfileXuid(rex::xam::IContentManager& content) {
  const auto* object = reinterpret_cast<const u8*>(&content);
  constexpr size_t kScanBytes = 512;
  for (size_t offset = 8; offset < kScanBytes; offset += 8) {
    if (!IsReadable(object + offset, 8)) {
      break;
    }
    uintptr_t candidate = 0;
    std::memcpy(&candidate, object + offset, 8);
    if (IsSdkProfile(candidate)) {
      return reinterpret_cast<u64*>(candidate);
    }
  }
  return nullptr;
}

// Runs a save export as the profile signed in on a user. A user nobody signed in on keeps the
// SDK's profile, which is what the SDK did before.
class ScopedProfile {
 public:
  ScopedProfile(u32 user, const char* export_name) : lock_(g_swap_mutex) {
    u64* field = g_sdk_xuid.load();
    if (!field) {
      return;
    }
    const auto profile = GetSignIn(user);
    if (!profile) {
      return;
    }
    LogFirstUse(user, export_name, profile->name);
    field_ = field;
    saved_ = *field;
    *field = profile->xuid;
  }
  ~ScopedProfile() {
    if (field_) {
      *field_ = saved_;
    }
  }
  ScopedProfile(const ScopedProfile&) = delete;
  ScopedProfile& operator=(const ScopedProfile&) = delete;

 private:
  // Once per export and user. Runs with g_swap_mutex held.
  static void LogFirstUse(u32 user, const char* export_name, const std::string& name) {
    static std::set<std::pair<std::string, u32>> logged;
    if (logged.emplace(export_name, user).second) {
      REXLOG_INFO("profiles: {} for user {} uses the saves of '{}'", export_name, user, name);
    }
  }

  std::unique_lock<std::mutex> lock_;
  u64* field_ = nullptr;
  u64 saved_ = 0;
};

// The SDK's own export of the same name. rexkernel.dll exports it even though this program
// defines the symbol, so look it up there.
PPCFunc* FindOriginal(const char* name) {
  HMODULE kernel = GetModuleHandleW(L"rexkernel.dll");
  auto* function = kernel ? reinterpret_cast<PPCFunc*>(GetProcAddress(kernel, name)) : nullptr;
  if (!function) {
    REXLOG_ERROR("profiles: rexkernel.dll does not export {}", name);
  }
  return function;
}

void CallOriginal(PPCFunc* function, PPCContext& ctx, u8* base) {
  if (function) {
    function(ctx, base);
  } else {
    ctx.r3.u64 = k::X_ERROR_FUNCTION_FAILED;
  }
}

#define RB3DX_ORIGINAL(name)                               \
  [] {                                                     \
    static PPCFunc* const function = ::rb3dx::FindOriginal(#name); \
    return function;                                       \
  }()

void ReturnHResult(PPCContext& ctx, u32 value) {
  ctx.r3.u64 = static_cast<u64>(static_cast<i64>(static_cast<i32>(value)));
}

void ReturnU32(PPCContext& ctx, u32 value) { ctx.r3.u64 = value; }

// The slot an input export reads. User 0xFF and the any-user flag (bit 30) mean user 0, as in the
// SDK.
u32 InputUser(u32 user, u32 flags) {
  return ((user & 0xFF) == 0xFF || (flags & (1u << 30))) ? 0 : user;
}

// The controller slot behind a game pad, when the game sees a controller there.
std::optional<u32> PadSlot(u32 pad) {
  rex::hid::IInputSystem* input = REX_INPUT();
  return input ? GamePadSlot(*input, pad) : std::nullopt;
}

// Points an input export at the controller slot behind the game pad it asked for. The any-user
// flag is cleared, since it would send the SDK to slot 0.
bool RedirectPad(PPCContext& ctx, u32 pad, bool has_flags) {
  const std::optional<u32> slot = PadSlot(pad);
  if (!slot) {
    return false;
  }
  ctx.r3.u64 = *slot;
  if (has_flags) {
    ctx.r4.u64 = ctx.r4.u32 & ~(1u << 30);
  }
  return true;
}

template <typename T>
T* Guest(u8* base, u32 address) {
  return rex::memory::GuestMembase(base).TranslateVirtual<T*>(address);
}

void CopyName(u8* base, u32 address, const std::string& name, u32 capacity) {
  if (!address || !capacity) {
    return;
  }
  char* out = Guest<char>(base, address);
  const size_t count = std::min<size_t>(name.size(), capacity - 1);
  std::memcpy(out, name.data(), count);
  out[count] = '\0';
}

}  // namespace

void NotifySignInChanged() {
  rex::kernel::TitleRuntime* title = g_title.load();
  if (!title) {
    return;
  }
  // XN_SYS_SIGNINCHANGED, with a bit for each signed-in user.
  constexpr u32 kSignInChanged = 0x0000000A;
  u32 mask = 0;
  for (u32 user = 0; user < kMaxUsers; ++user) {
    if (GetSignIn(user)) {
      mask |= 1u << user;
    }
  }
  REXLOG_INFO("profiles: telling the game the sign-ins changed (users {:#x})", mask);
  title->GetNotificationBroadcaster().BroadcastNotification(kSignInChanged, mask);
}

void AttachUsers(rex::kernel::TitleRuntime& title) {
  g_title.store(&title);
  u64* field = FindSdkProfileXuid(title.GetContentManager());
  g_sdk_xuid.store(field);
  if (field) {
    REXLOG_INFO("profiles: found the SDK profile, each profile keeps its own saves");
  } else {
    REXLOG_ERROR(
        "profiles: the SDK profile was not found, so all profiles share the saves of 'User'. "
        "This happens when the SDK changes how it stores the profile.");
  }
}

}  // namespace rb3dx

using rb3dx::GetSignIn;
using rb3dx::kMaxUsers;
namespace k = rex::kernel;

// i32 XamUserGetXUID(u32 user, u32 type_mask, u64* xuid)
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserGetXUID) {
  const u32 user = ctx.r3.u32;
  const u32 type_mask = ctx.r4.u32;
  const u32 xuid_ptr = ctx.r5.u32;
  if (!xuid_ptr || user >= kMaxUsers) {
    return rb3dx::ReturnHResult(ctx, k::X_E_INVALIDARG);
  }
  const auto profile = GetSignIn(user);
  // The profile type is 3 (offline and online), as in the SDK.
  const bool found = profile && (type_mask & 3) != 0;
  *rb3dx::Guest<rex::be_u64>(base, xuid_ptr) = found ? profile->xuid : 0;
  rb3dx::ReturnHResult(ctx, found ? k::X_E_SUCCESS : k::X_E_NO_SUCH_USER);
}

// u32 XamUserGetSigninState(u32 user): 0 signed out, 1 signed in locally.
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserGetSigninState) {
  rb3dx::ReturnU32(ctx, GetSignIn(ctx.r3.u32) ? 1 : 0);
}

// i32 XamUserGetSigninInfo(u32 user, u32 flags, X_USER_SIGNIN_INFO* info)
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserGetSigninInfo) {
  const u32 user = ctx.r3.u32;
  const u32 info_ptr = ctx.r5.u32;
  if (!info_ptr) {
    return rb3dx::ReturnHResult(ctx, k::X_E_INVALIDARG);
  }
  // xuid (8), unknown (4), signin_state (4), unknown (8), name (16).
  u8* info = rb3dx::Guest<u8>(base, info_ptr);
  std::memset(info, 0, 40);
  const auto profile = GetSignIn(user);
  if (!profile) {
    return rb3dx::ReturnHResult(ctx, k::X_E_NO_SUCH_USER);
  }
  *reinterpret_cast<rex::be_u64*>(info) = profile->xuid;
  *reinterpret_cast<rex::be_u32*>(info + 12) = 1;
  rb3dx::CopyName(base, info_ptr + 24, profile->name, 16);
  rb3dx::ReturnHResult(ctx, k::X_E_SUCCESS);
}

// u32 XamUserGetName(u32 user, char* buffer, u32 buffer_length)
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserGetName) {
  const u32 user = ctx.r3.u32;
  if (user >= kMaxUsers) {
    return rb3dx::ReturnU32(ctx, k::X_E_INVALIDARG);
  }
  const auto profile = GetSignIn(user);
  if (!profile) {
    return rb3dx::ReturnU32(ctx, k::X_E_NO_SUCH_USER);
  }
  rb3dx::CopyName(base, ctx.r4.u32, profile->name, std::min(ctx.r5.u32, 16u));
  rb3dx::ReturnU32(ctx, k::X_E_SUCCESS);
}

// u32 XamUserCheckPrivilege(u32 user, u32 mask, u32* out). 0xFF is any user.
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserCheckPrivilege) {
  const u32 user = ctx.r3.u32;
  if (user < kMaxUsers) {
    if (!GetSignIn(user)) {
      return rb3dx::ReturnU32(ctx, k::X_ERROR_NO_SUCH_USER);
    }
    ctx.r3.u64 = 0;  // The SDK grants every privilege to its signed in user.
  }
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamUserCheckPrivilege), ctx, base);
}

// u32 XamUserAreUsersFriends(u32 user, ...). The SDK answers "not friends" for its user 0.
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserAreUsersFriends) {
  const u32 user = ctx.r3.u32;
  if (user < kMaxUsers) {
    // User 1 is never signed in for the SDK, so it gives "no such user" with its own completion.
    ctx.r3.u64 = GetSignIn(user) ? 0 : 1;
  }
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamUserAreUsersFriends), ctx, base);
}

// u32 XamUserReadProfileSettings(u32 title_id, u32 user, u32 xuid_count, u64* xuids,
//     u32 setting_count, u32* setting_ids, u32* buffer_size, void* buffer, XOVERLAPPED*)
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserReadProfileSettings) {
  const u32 user = ctx.r4.u32;
  const bool by_xuid = ctx.r5.u32 != 0 && ctx.r6.u32 != 0;
  const u32 buffer_ptr = ctx.r10.u32;
  if (by_xuid || user >= kMaxUsers) {
    // By XUID the SDK fills in its own profile and leaves the others unset.
    return rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamUserReadProfileSettings), ctx, base);
  }
  if (!GetSignIn(user)) {
    ctx.r4.u64 = 1;  // "No such user", with the SDK's own completion.
    return rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamUserReadProfileSettings), ctx, base);
  }
  {
    rb3dx::ScopedProfile profile(user, "XamUserReadProfileSettings");
    ctx.r4.u64 = 0;
    rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamUserReadProfileSettings), ctx, base);
  }
  const u32 result = ctx.r3.u32;
  if (user != 0 && buffer_ptr && (result == k::X_ERROR_SUCCESS || result == k::X_ERROR_IO_PENDING)) {
    // The SDK wrote user 0 into each X_USER_PROFILE_SETTING (40 bytes, user index at +8).
    const u32 count = *rb3dx::Guest<rex::be_u32>(base, buffer_ptr);
    const u32 settings = *rb3dx::Guest<rex::be_u32>(base, buffer_ptr + 4);
    for (u32 i = 0; settings && i < count; ++i) {
      *rb3dx::Guest<rex::be_u32>(base, settings + i * 40 + 8) = user;
    }
  }
}

// i32 XamUserGetDeviceContext(u32 user, u32 unknown, u32* out). The SDK reports a device for
// user 0 only.
REX_DETAIL_EXPORT_DEFINE(__imp__XamUserGetDeviceContext) {
  const u32 user = ctx.r3.u32;
  if (user > 0 && user < kMaxUsers) {
    if (ctx.r5.u32) {
      *rb3dx::Guest<rex::be_u32>(base, ctx.r5.u32) = 0;
    }
    const bool connected = rb3dx::PadSlot(user).has_value();
    return rb3dx::ReturnHResult(ctx, connected ? k::X_E_SUCCESS : k::X_E_DEVICE_NOT_CONNECTED);
  }
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamUserGetDeviceContext), ctx, base);
}

// The input exports take a game pad, which the launcher maps to a controller slot in the order the
// players joined (see SetPadOrder). A pad with no controller that pressed a button is not
// connected, as far as the game knows.

// u32 XamInputGetState(u32 user, u32 flags, X_INPUT_STATE* state)
REX_DETAIL_EXPORT_DEFINE(__imp__XamInputGetState) {
  if (!rb3dx::RedirectPad(ctx, rb3dx::InputUser(ctx.r3.u32, ctx.r4.u32), true)) {
    return rb3dx::ReturnU32(ctx, k::X_ERROR_DEVICE_NOT_CONNECTED);
  }
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamInputGetState), ctx, base);
}

// u32 XamInputSetState(u32 user, u32 unknown, X_INPUT_VIBRATION* vibration)
REX_DETAIL_EXPORT_DEFINE(__imp__XamInputSetState) {
  if (!rb3dx::RedirectPad(ctx, rb3dx::InputUser(ctx.r3.u32, 0), false)) {
    return rb3dx::ReturnU32(ctx, k::X_ERROR_DEVICE_NOT_CONNECTED);
  }
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamInputSetState), ctx, base);
}

// u32 XamInputGetCapabilities(u32 user, u32 flags, X_INPUT_CAPABILITIES* caps). The game tells
// instruments apart by these capabilities. The launcher can choose the type per controller.
REX_DETAIL_EXPORT_DEFINE(__imp__XamInputGetCapabilities) {
  const u32 caps_ptr = ctx.r5.u32;
  if (!rb3dx::RedirectPad(ctx, rb3dx::InputUser(ctx.r3.u32, ctx.r4.u32), true)) {
    return rb3dx::ReturnU32(ctx, k::X_ERROR_DEVICE_NOT_CONNECTED);
  }
  const u32 slot = ctx.r3.u32;
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamInputGetCapabilities), ctx, base);
  const rb3dx::ControllerType* type = rb3dx::GetSlotType(slot);
  if (!type || !caps_ptr || ctx.r3.u32 != k::X_ERROR_SUCCESS) {
    return;
  }
  // X_INPUT_CAPABILITIES: type (1), sub_type (1), flags (2), then the gamepad, which starts with
  // the buttons (2).
  u8* caps = rb3dx::Guest<u8>(base, caps_ptr);
  caps[1] = type->subtype;
  const auto set = [caps](size_t offset, const std::optional<u16>& value) {
    if (value) {
      *reinterpret_cast<rex::be_u16*>(caps + offset) = *value;
    }
  };
  set(2, type->flags);
  set(4, type->buttons);
}

// The save exports. Each takes the user in r3.
#define RB3DX_SAVE_EXPORT(name)                                        \
  REX_DETAIL_EXPORT_DEFINE(__imp__##name) {                            \
    rb3dx::ScopedProfile profile(ctx.r3.u32, #name);                   \
    rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__##name), ctx, base);     \
  }

RB3DX_SAVE_EXPORT(XamContentCreateEnumerator)
RB3DX_SAVE_EXPORT(XamContentCreateEx)
RB3DX_SAVE_EXPORT(XamContentDelete)
RB3DX_SAVE_EXPORT(XamContentGetCreator)
