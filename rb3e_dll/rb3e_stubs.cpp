// rb3dx - ReXGlue Recompiled Project
//
// Built into the recompiled RB3Enhanced.dll, see src/rb3e.h. This folder is outside src/ because
// codegen reads the hooks in src/ as hooks of the game.
//
// The mod calls the game through placeholder functions of two instructions. It fills them in while
// it starts, in one of two ways:
//
//   b <game function>                        the function as the game sees it, patches included
//   <first instruction>, b <function + 4>    the game's own function, which the mod has patched
//                                            to lead to its own (HookFunction in the mod)
//
// Each hook here reads its placeholder and calls that function.

#include "generated/rb3enhanced/rb3dx_funcs.h"

#include <windows.h>

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

namespace {

using FindOriginalFn = ::PPCFunc* (*)(u32 address);

bool IsJump(u32 code) { return (code & 0xFC000003) == 0x48000000; }

u32 GetJumpTarget(u32 code, u32 address) {
  const i32 offset = static_cast<i32>((code & 0x03FFFFFC) << 6) >> 6;
  return address + static_cast<u32>(offset);
}

::PPCFunc* FindOriginal(u32 address) {
  static const auto find = reinterpret_cast<FindOriginalFn>(
      reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(nullptr), "rb3e_FindOriginal")));
  return find ? find(address) : nullptr;
}

void RunStub(PPCContext& ctx, u8* base, u32 address) {
  const u32 first = REX_LOAD_U32(address);
  const u32 second = REX_LOAD_U32(address + 4);
  if (IsJump(second)) {
    const u32 function = GetJumpTarget(second, address + 4) - 4;
    if (::PPCFunc* original = FindOriginal(function)) {
      original(ctx, base);
      return;
    }
    REXLOG_ERROR("rb3e: no original for {:08X}, see tools/rb3e_gen.pl", function);
  } else if (IsJump(first)) {
    REX_CALL_INDIRECT_FUNC(GetJumpTarget(first, address));
    return;
  } else {
    REXLOG_ERROR("rb3e: the mod called its placeholder {:08X} without filling it in", address);
  }
  ctx.r3.u64 = 0;
}

}  // namespace

#define RB3E_STUB(address) \
  REX_HOOK_RAW(sub_##address) { RunStub(ctx, base, 0x##address); }
#include "generated/rb3e/rb3e_stubs.inc"
