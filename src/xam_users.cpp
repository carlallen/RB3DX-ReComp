// rb3dx - ReXGlue Recompiled Project
//
// Answers the game's sign-in questions from the table in src/profiles.h, where every controller
// slot starts signed out.
//
// The SDK (0.15.0) has one profile and signs it in on user 0 at boot: its XamUser* exports
// always report user 0 as signed in. This file replaces the exports the game imports:
//
// - The sign-in questions (XUID, name, state, sign-in info) are answered here from the table.
// - The others call the SDK's own export, which rexkernel.dll still exports by name, after
//   changing what the SDK would get wrong for a signed out user, or for users 1 to 3.
//
// The input exports hide a controller from the game until its player has picked what kind of
// controller it is (src/controller_setup.cpp), then report that type in its capabilities.
//
// Adapted from the launcher branch. Saves still use the SDK's profile for every user.

#include <algorithm>
#include <cstring>
#include <optional>
#include <string>

#include <windows.h>

#include <rex/kernel/types/status.h>
#include <rex/logging/log_category.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#include "controller_types.h"
#include "profiles.h"

namespace rb3dx {
namespace {

namespace k = rex::kernel;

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

void ReturnHResult(PPCContext& ctx, u32 value) {
  ctx.r3.u64 = static_cast<u64>(static_cast<i64>(static_cast<i32>(value)));
}

void ReturnU32(PPCContext& ctx, u32 value) { ctx.r3.u64 = value; }

// The slot an input export reads. User 0xFF and the any-user flag (bit 30) mean user 0, as in the
// SDK.
u32 InputUser(u32 user, u32 flags) {
  return ((user & 0xFF) == 0xFF || (flags & (1u << 30))) ? 0 : user;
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
}  // namespace rb3dx

#define RB3DX_ORIGINAL(name)                                       \
  [] {                                                             \
    static PPCFunc* const function = ::rb3dx::FindOriginal(#name); \
    return function;                                               \
  }()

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
  ctx.r4.u64 = 0;  // The SDK's profile is the only one with settings.
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamUserReadProfileSettings), ctx, base);
  const u32 result = ctx.r3.u32;
  if (user != 0 && buffer_ptr &&
      (result == k::X_ERROR_SUCCESS || result == k::X_ERROR_IO_PENDING)) {
    // The SDK wrote user 0 into each X_USER_PROFILE_SETTING (40 bytes, user index at +8).
    const u32 count = *rb3dx::Guest<rex::be_u32>(base, buffer_ptr);
    const u32 settings = *rb3dx::Guest<rex::be_u32>(base, buffer_ptr + 4);
    for (u32 i = 0; settings && i < count; ++i) {
      *rb3dx::Guest<rex::be_u32>(base, settings + i * 40 + 8) = user;
    }
  }
}

// The input exports. A controller whose player has not picked its type yet is not connected, as
// far as the game knows.

// u32 XamInputGetState(u32 user, u32 flags, X_INPUT_STATE* state)
REX_DETAIL_EXPORT_DEFINE(__imp__XamInputGetState) {
  if (!rb3dx::IsSlotReady(rb3dx::InputUser(ctx.r3.u32, ctx.r4.u32))) {
    return rb3dx::ReturnU32(ctx, k::X_ERROR_DEVICE_NOT_CONNECTED);
  }
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamInputGetState), ctx, base);
}

// u32 XamInputSetState(u32 user, u32 unknown, X_INPUT_VIBRATION* vibration)
REX_DETAIL_EXPORT_DEFINE(__imp__XamInputSetState) {
  if (!rb3dx::IsSlotReady(rb3dx::InputUser(ctx.r3.u32, 0))) {
    return rb3dx::ReturnU32(ctx, k::X_ERROR_DEVICE_NOT_CONNECTED);
  }
  rb3dx::CallOriginal(RB3DX_ORIGINAL(__imp__XamInputSetState), ctx, base);
}

// u32 XamInputGetCapabilities(u32 user, u32 flags, X_INPUT_CAPABILITIES* caps). The game tells
// instruments apart by these capabilities, so the type the player picked replaces the driver's.
REX_DETAIL_EXPORT_DEFINE(__imp__XamInputGetCapabilities) {
  const u32 slot = rb3dx::InputUser(ctx.r3.u32, ctx.r4.u32);
  const u32 caps_ptr = ctx.r5.u32;
  if (!rb3dx::IsSlotReady(slot)) {
    return rb3dx::ReturnU32(ctx, k::X_ERROR_DEVICE_NOT_CONNECTED);
  }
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