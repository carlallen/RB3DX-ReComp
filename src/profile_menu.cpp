// rb3dx - ReXGlue Recompiled Project
//
// Lists the profiles in the game's own "Choose Profile" menu, which a player without a profile
// gets when they join.
//
// The menu has two lists. The lower one, profiles.lst, holds "Swap to <name>" rows for profiles
// that are signed in on controllers nobody plays on, which never happens here. These hooks fill it
// with the profiles of src/profiles.h instead, and picking one signs it in. The upper list holds
// "No Profile" and "Sign In". The latter opens the sign-in window (src/controller_setup.cpp),
// which then only asks for the name of a new profile, so it reads "New Profile" here.
//
// The game's lists scroll by themselves. profiles.lst shows three rows at a time, which these hooks
// raise to five. The menu rises from the bottom of the screen just far enough for the lines of its
// view, so they also set that to fit the profiles.
//
// Addresses are for the Rock Band 3 Deluxe default.xex (title 45410914, v0.0.5.1). The names come
// from the script commands that call the functions, in ui/overshell/slot_states.dta:
//
// - sub_825DA758 shows a view in a player's slot, such as "choose_profile".
// - sub_825DEEC8 is update_profiles_list, which runs after the view shows and on every update.
// - sub_825E05C0 is attempt_swap_user_profile, which picks a row of profiles.lst.
// - sub_826680D0 and sub_82B7B280 give the text and the number of the rows of profiles.lst.
// - sub_82801388 gives the text of a row in lists that scripts fill, such as the upper one.

#include "generated/default/rb3dx_funcs.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>

#include "controller_setup.h"
#include "profile_menu.h"
#include "profiles.h"

REX_EXTERN(__imp__sub_825DA758);
REX_EXTERN(__imp__sub_825DEEC8);
REX_EXTERN(__imp__sub_82B7B280);
REX_EXTERN(__imp__sub_82801388);

namespace {

// The vtable of the class behind profiles.lst. Other classes share its row count function.
constexpr u32 kProfileProviderVtable = 0x820D7954;

// Offsets in a player's slot.
constexpr u32 kSlotUsers = 56;
constexpr u32 kSlotUserId = 64;
constexpr u32 kSlotDir = 92;    // The objects of its menus.
constexpr u32 kSlotView = 100;  // The name of the view it shows.
constexpr u32 kSlotProfileProvider = 176;

// "No Profile" and "New Profile", and the most rows profiles.lst shows at a time.
constexpr size_t kFixedRows = 2;
constexpr size_t kMaxVisibleRows = 5;

// Types of a script value.
constexpr u32 kDataInt = 0;
constexpr u32 kDataObject = 4;
constexpr u32 kDataSymbol = 5;

std::mutex g_mutex;
std::map<u32, std::vector<rb3dx::Profile>> g_rows;  // Per provider, the rows it shows.
std::map<u32, size_t> g_fitted_rows;  // Per slot, the number of rows its menu was sized for.
std::map<u32, u32> g_menu_pads;       // Per slot that shows the menu, its player's game pad.
std::set<u32> g_opening;  // Slots that show the menu but have not been given their rows yet.

// Space on the guest stack for a call into the game. The first 80 bytes belong to the callee.
class GuestFrame {
 public:
  static constexpr u32 kLocals = 80;
  static constexpr u32 kSize = 176;

  GuestFrame(PPCContext& ctx, u8* base) : ctx_(ctx), caller_sp_(ctx.r1.u64) {
    ctx.r1.u64 = ctx.r1.u32 - kSize;
    REX_STORE_U32(ctx.r1.u32, static_cast<u32>(caller_sp_));
  }
  ~GuestFrame() { ctx_.r1.u64 = caller_sp_; }
  GuestFrame(const GuestFrame&) = delete;
  GuestFrame& operator=(const GuestFrame&) = delete;

  u32 Local(u32 offset) const { return ctx_.r1.u32 + kLocals + offset; }

 private:
  PPCContext& ctx_;
  u64 caller_sp_;
};

bool TextIs(u8* base, u32 address, std::string_view text) {
  return address != 0 && text == reinterpret_cast<const char*>(base + address);
}

// Writes a text of up to 63 characters and its terminator to guest memory.
void CopyText(u8* base, u32 address, std::string_view text) {
  const size_t count = std::min<size_t>(text.size(), 63);
  std::memcpy(base + address, text.data(), count);
  REX_STORE_U8(address + static_cast<u32>(count), 0);
}

// The game's interned copy of a text.
u32 MakeSymbol(PPCContext& ctx, u8* base, const char* text) {
  GuestFrame frame(ctx, base);
  CopyText(base, frame.Local(8), text);
  ctx.r3.u64 = frame.Local(0);
  ctx.r4.u64 = frame.Local(8);
  sub_827C0728(ctx, base);
  return REX_LOAD_U32(frame.Local(0));
}

// Calls a virtual function. The caller sets the arguments, with the object in the given register.
void CallVirtual(PPCContext& ctx, u8* base, u32 object, u32 offset) {
  ctx.ctr.u64 = REX_LOAD_U32(REX_LOAD_U32(object) + offset);
  REX_CALL_INDIRECT_FUNC(ctx.ctr.u32);
}

// A virtual base of an object, whose table of base offsets is at +4.
u32 VirtualBase(u8* base, u32 object, u32 table_offset) {
  return object + 4 + REX_LOAD_U32(REX_LOAD_U32(object + 4) + table_offset);
}

// Sends an object a script message with one argument, like {object message argument}.
void Send(PPCContext& ctx, u8* base, u32 object, const char* message, u32 value, u32 type) {
  const u32 symbol = MakeSymbol(ctx, base, message);
  GuestFrame frame(ctx, base);
  const u32 argument = frame.Local(0);
  const u32 packed = frame.Local(8);
  const u32 result = frame.Local(16);

  REX_STORE_U32(argument, value);
  REX_STORE_U32(argument + 4, type);
  ctx.r3.u64 = packed;
  ctx.r4.u64 = symbol;
  ctx.r5.u64 = argument;
  sub_82271C50(ctx, base);
  const u32 array = REX_LOAD_U32(packed + 4);

  ctx.r3.u64 = result;
  ctx.r4.u64 = object;
  ctx.r5.u64 = array;
  ctx.r6.u64 = 0;
  CallVirtual(ctx, base, object, 24);  // Object::Handle

  // Release the result, when it is of a type that counts references, and the message.
  if (REX_LOAD_U32(result + 4) & 0x10) {
    ctx.r3.u64 = REX_LOAD_U32(result);
    sub_82270510(ctx, base);
  }
  ctx.r3.u64 = array;
  sub_82270510(ctx, base);
}

// Sets a row's text. The game copies it.
void SetLabel(PPCContext& ctx, u8* base, u32 label, const std::string& text) {
  // Deluxe's text for "%s".
  const u32 format = MakeSymbol(ctx, base, "stringify");
  GuestFrame frame(ctx, base);
  CopyText(base, frame.Local(0), text);
  ctx.r3.u64 = label;
  ctx.r4.u64 = format;
  ctx.r5.u64 = frame.Local(0);
  sub_82341518(ctx, base);
}

// The game pad of the player in a slot, or nothing for an empty slot or an online player.
std::optional<u32> PadOfSlot(PPCContext& ctx, u8* base, u32 slot) {
  GuestFrame frame(ctx, base);
  ctx.r3.u64 = REX_LOAD_U32(slot + kSlotUsers);
  ctx.r4.u64 = REX_LOAD_U32(slot + kSlotUserId);
  sub_82682B60(ctx, base);
  const u32 user = ctx.r3.u32;
  if (!user) {
    return std::nullopt;
  }
  const u32 any_user = VirtualBase(base, user, 4);
  ctx.r3.u64 = any_user;
  CallVirtual(ctx, base, any_user, 92);  // User::IsLocal
  if ((ctx.r3.u32 & 0xFF) == 0) {
    return std::nullopt;
  }
  ctx.r3.u64 = user;
  CallVirtual(ctx, base, user, 28);  // BandUser::GetLocalBandUser
  const u32 local = ctx.r3.u32;
  if (!local) {
    return std::nullopt;
  }
  const u32 local_user = VirtualBase(base, local, 12);
  ctx.r3.u64 = local_user;
  CallVirtual(ctx, base, local_user, 0);  // LocalUser::GetPadNum
  const u32 pad = ctx.r3.u32;
  return pad < rb3dx::kMaxUsers ? std::optional<u32>(pad) : std::nullopt;
}

// Finds an object of a slot's menus, or returns 0.
u32 FindInMenus(PPCContext& ctx, u8* base, u32 slot, const char* name) {
  const u32 symbol = MakeSymbol(ctx, base, name);
  GuestFrame frame(ctx, base);
  ctx.r3.u64 = REX_LOAD_U32(slot + kSlotDir);
  ctx.r4.u64 = symbol;
  ctx.r5.u64 = 0;
  sub_82750188(ctx, base);  // ObjectDir::FindObject
  if (!ctx.r3.u32) {
    REXLOG_WARN("profiles: the game's menus have no {}", name);
  }
  return ctx.r3.u32;
}

// Highlights the first profile. The menu opens on "No Profile". Each list keeps its own selected row,
// so this also selects "New Profile" in the upper one, where up from the first profile then leads.
void FocusFirstProfile(PPCContext& ctx, u8* base, u32 slot) {
  const u32 list = FindInMenus(ctx, base, slot, "profiles.lst");
  const u32 options = FindInMenus(ctx, base, slot, "profile_options.lst");
  if (list && options) {
    const u32 dir = REX_LOAD_U32(slot + kSlotDir);
    Send(ctx, base, options, "set_selected", 1, kDataInt);
    Send(ctx, base, list, "set_selected", 0, kDataInt);
    Send(ctx, base, VirtualBase(base, dir, 4), "set_focus", list, kDataObject);
  }
}

// Sets a property of an object, like {object set property value}.
void SetProperty(PPCContext& ctx, u8* base, u32 object, const char* name, u32 value, u32 type) {
  const u32 symbol = MakeSymbol(ctx, base, name);
  GuestFrame frame(ctx, base);
  REX_STORE_U32(frame.Local(0), value);
  REX_STORE_U32(frame.Local(4), type);
  ctx.r3.u64 = object;
  ctx.r4.u64 = symbol;
  ctx.r5.u64 = frame.Local(0);
  sub_8275B090(ctx, base);  // Object::SetProperty
}

// Sets how many profiles the menu shows at a time, and how far it rises when the view shows next.
// The game has an animation for each number of lines from 1 to 8.
void FitMenu(PPCContext& ctx, u8* base, u32 slot, size_t rows) {
  const size_t lines = kFixedRows + std::min(rows, kMaxVisibleRows);
  const std::string name = "pos_" + std::to_string(lines) + "_line.anim";
  const u32 animation = FindInMenus(ctx, base, slot, name.c_str());
  const u32 view = FindInMenus(ctx, base, slot, "view_choose_profile.trg");
  const u32 list = FindInMenus(ctx, base, slot, "profiles.lst");
  if (animation && view && list) {
    SetProperty(ctx, base, list, "display_num", kMaxVisibleRows, kDataInt);
    SetProperty(ctx, base, view, "pos_anim", animation, kDataObject);
  }
}

std::vector<rb3dx::Profile> RowsForSlot(PPCContext& ctx, u8* base, u32 slot) {
  const std::optional<u32> pad = PadOfSlot(ctx, base, slot);
  return pad ? rb3dx::FreeProfiles(*pad) : std::vector<rb3dx::Profile>();
}

}  // namespace

bool rb3dx::IsProfileMenuOpen(u32 pad) {
  std::lock_guard lock(g_mutex);
  return std::any_of(g_menu_pads.begin(), g_menu_pads.end(),
                     [pad](const auto& entry) { return entry.second == pad; });
}

// Shows a view in a slot. r4 is its name.
REX_HOOK_RAW(sub_825DA758) {
  const u32 slot = ctx.r3.u32;
  const u32 view = ctx.r4.u32;
  const bool opening = TextIs(base, view, "choose_profile");
  size_t rows = 0;
  std::optional<u32> pad;
  if (opening) {
    pad = PadOfSlot(ctx, base, slot);
    rows = pad ? rb3dx::FreeProfiles(*pad).size() : 0;
    FitMenu(ctx, base, slot, rows);
    ctx.r3.u64 = slot;
    ctx.r4.u64 = view;
  }
  __imp__sub_825DA758(ctx, base);
  std::lock_guard lock(g_mutex);
  g_menu_pads.erase(slot);
  if (pad) {
    g_menu_pads[slot] = *pad;
  }
  if (opening) {
    g_opening.insert(slot);
    g_fitted_rows[slot] = rows;
  } else {
    g_opening.erase(slot);
  }
}

// update_profiles_list
REX_HOOK_RAW(sub_825DEEC8) {
  const u32 slot = ctx.r3.u32;
  std::vector<rb3dx::Profile> rows = RowsForSlot(ctx, base, slot);
  const bool has_rows = !rows.empty();
  bool refit = false;
  {
    std::lock_guard lock(g_mutex);
    const auto fitted = g_fitted_rows.find(slot);
    refit = fitted != g_fitted_rows.end() && fitted->second != rows.size();
  }
  const u32 view = REX_LOAD_U32(slot + kSlotView);
  if (refit && TextIs(base, view, "choose_profile")) {
    // A profile was added, or another player took or freed one. Show the view again to resize it.
    ctx.r3.u64 = slot;
    ctx.r4.u64 = view;
    sub_825DA758(ctx, base);
  }
  bool opening = false;
  {
    std::lock_guard lock(g_mutex);
    g_rows[REX_LOAD_U32(slot + kSlotProfileProvider)] = std::move(rows);
    opening = g_opening.erase(slot) != 0;
  }
  ctx.r3.u64 = slot;
  __imp__sub_825DEEC8(ctx, base);  // Draws the rows again, and enables the list when it has any.
  if (opening && has_rows) {
    FocusFirstProfile(ctx, base, slot);
  }
}

// attempt_swap_user_profile. r4 is the row.
REX_HOOK_RAW(sub_825E05C0) {
  const u32 slot = ctx.r3.u32;
  const u32 row = ctx.r4.u32;
  std::optional<rb3dx::Profile> picked;
  {
    std::lock_guard lock(g_mutex);
    const auto& rows = g_rows[REX_LOAD_U32(slot + kSlotProfileProvider)];
    if (row < rows.size()) {
      picked = rows[row];
    }
  }
  const std::optional<u32> pad = PadOfSlot(ctx, base, slot);
  if (pad && picked) {
    rb3dx::SignInProfile(*pad, picked->xuid);
  }
}

// The number of rows of profiles.lst.
REX_HOOK_RAW(sub_82B7B280) {
  const u32 provider = ctx.r3.u32;
  if (REX_LOAD_U32(provider) != kProfileProviderVtable) {
    return __imp__sub_82B7B280(ctx, base);
  }
  std::lock_guard lock(g_mutex);
  const auto rows = g_rows.find(provider);
  ctx.r3.u64 = rows == g_rows.end() ? 0 : rows->second.size();
}

// The text of a row of profiles.lst. r5 is the row and r7 the label.
REX_HOOK_RAW(sub_826680D0) {
  const u32 provider = ctx.r3.u32;
  const u32 row = ctx.r5.u32;
  const u32 label = ctx.r7.u32;
  std::string name;
  {
    std::lock_guard lock(g_mutex);
    const auto rows = g_rows.find(provider);
    if (rows != g_rows.end() && row < rows->second.size()) {
      name = rows->second[row].name;
    }
  }
  SetLabel(ctx, base, label, name);
}

// The text of a row in a list that a script filled. r5 is the row and r7 the label. The same
// "Sign In" symbol serves other menus, so this looks for the list that starts with "No Profile".
REX_HOOK_RAW(sub_82801388) {
  const u32 array = REX_LOAD_U32(ctx.r3.u32 + 4);
  const u32 row = REX_LOAD_U32(ctx.r3.u32 + 8) + ctx.r5.u32;
  if (row == 1 && array && REX_LOAD_U16(array + 8) == 2) {
    const u32 nodes = REX_LOAD_U32(array);
    if (REX_LOAD_U32(nodes + 4) == kDataSymbol && REX_LOAD_U32(nodes + 12) == kDataSymbol &&
        TextIs(base, REX_LOAD_U32(nodes), "overshell_continue_without_profile") &&
        TextIs(base, REX_LOAD_U32(nodes + 8), "overshell_sign_in")) {
      return SetLabel(ctx, base, ctx.r7.u32, "New Profile");
    }
  }
  __imp__sub_82801388(ctx, base);
}
