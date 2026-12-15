// rb3dx - ReXGlue Recompiled Project
//
// Turns on Deluxe's "Exit Game" button, below "Play a Show" in the main menu.
//
// Deluxe has the button, its confirmation screen and their texts in its scripts, inside
// "#ifdef MHX_PC". Nothing in the Xbox 360 game defines that macro, so this does, next to the
// game's own HX_XBOX. Deluxe also uses it to leave vsync alone on PC: it stops forcing it on at
// startup and around videos and calibration, and hides its own vsync setting.
//
// Addresses are for the Rock Band 3 Deluxe default.xex (title 45410914, v0.0.5.1).

#include "generated/default/rb3dx_funcs.h"

#include <atomic>
#include <cstring>

#include <rex/ppc/hook.h>

#include "exit_button.h"

namespace rb3dx {
namespace {
std::atomic<bool> g_player_exited{false};
}  // namespace

bool HasPlayerExited() { return g_player_exited; }

}  // namespace rb3dx

REX_EXTERN(__imp__sub_82761728);
REX_EXTERN(__imp__sub_82769200);

// The script command "exit", which ends the game. The SDK reports a normal exit for this and for
// Deluxe's reboots, which relaunch the game instead, so src/main.cpp asks which one it was.
REX_HOOK_RAW(sub_82761728) {
  rb3dx::g_player_exited = true;
  __imp__sub_82761728(ctx, base);
}

// Defines a script macro. r3 is the name, an interned string, and r4 its value, which the macro
// table shares by counting references. The game defines HX_XBOX before it reads any script.
REX_HOOK_RAW(sub_82769200) {
  const u32 name = ctx.r3.u32;
  const u32 value = ctx.r4.u32;
  __imp__sub_82769200(ctx, base);

  if (name == 0 || std::strcmp(reinterpret_cast<const char*>(base + name), "HX_XBOX") != 0) {
    return;
  }

  constexpr char kMacro[] = "MHX_PC";
  constexpr u32 kFrameSize = 112;
  constexpr u32 kSymbolOffset = 80;
  constexpr u32 kTextOffset = 88;

  const u64 caller_sp = ctx.r1.u64;
  ctx.r1.u64 = ctx.r1.u32 - kFrameSize;
  REX_STORE_U32(ctx.r1.u32, static_cast<u32>(caller_sp));
  std::memcpy(base + ctx.r1.u32 + kTextOffset, kMacro, sizeof(kMacro));

  // Symbol::Symbol(const char*), which keeps its own copy of the text.
  ctx.r3.u64 = ctx.r1.u32 + kSymbolOffset;
  ctx.r4.u64 = ctx.r1.u32 + kTextOffset;
  sub_827C0728(ctx, base);

  ctx.r3.u64 = REX_LOAD_U32(ctx.r1.u32 + kSymbolOffset);
  ctx.r4.u64 = value;
  __imp__sub_82769200(ctx, base);

  ctx.r1.u64 = caller_sp;
}
