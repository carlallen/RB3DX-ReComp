// rb3dx - ReXGlue Recompiled Project
//
// NetDll_XNetRandom with real random bytes.
//
// The SDK (0.15.0) fills the buffer with 0xBB. The game makes each player's 16-byte ID from these
// bytes and finds the player on a pad by that ID, so with the SDK's bytes every player has the
// same ID and every lookup finds the first one. With two players, both controllers then drove
// the first player, and the game could put a player on a pad with no controller and crash
// ("Call to invalid or unregistered function at guest address 0x7017DAE0" in sub_82564698).

#include <windows.h>

#include <bcrypt.h>

#include <rex/logging/log_category.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#pragma comment(lib, "bcrypt.lib")

// u32 NetDll_XNetRandom(u32 caller, u8* buffer, u32 length)
REX_DETAIL_EXPORT_DEFINE(__imp__NetDll_XNetRandom) {
  const u32 buffer = ctx.r4.u32;
  const u32 length = ctx.r5.u32;
  if (buffer && length) {
    u8* bytes = rex::memory::GuestMembase(base).TranslateVirtual<u8*>(buffer);
    if (BCryptGenRandom(nullptr, bytes, length, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
      REXLOG_ERROR("XNetRandom: BCryptGenRandom failed, the bytes are not random");
    }
  }
  ctx.r3.u64 = 0;
}
