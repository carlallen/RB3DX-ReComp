// rb3dx - ReXGlue Recompiled Project
//
// NetDll_XNetRandom with real random bytes.
//
// The SDK (0.15.0) fills the buffer with 0xBB. The game makes each player's 16-byte ID from these
// bytes and finds the player on a pad by that ID, so with the SDK's bytes every player has the
// same ID and every lookup finds the first one. With two players, both controllers then drove
// the first player, and the game could put a player on a pad with no controller and crash
// ("Call to invalid or unregistered function at guest address 0x7017DAE0" in sub_82564698).

#ifdef _WIN32
#include <windows.h>

#include <bcrypt.h>
#else
#include <algorithm>

#include <unistd.h>
#endif

#include <rex/logging/log_category.h>
#include <rex/memory/mapped_ptr.h>
#include <rex/ppc/hook.h>
#include <rex/ppc/recompiled_code.h>

#ifdef _WIN32
#pragma comment(lib, "bcrypt.lib")
#endif

namespace {

bool FillRandom(u8* bytes, u32 length) {
#ifdef _WIN32
  return BCryptGenRandom(nullptr, bytes, length, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#else
  // getentropy gives at most 256 bytes per call.
  for (u32 done = 0; done < length;) {
    const u32 count = std::min<u32>(length - done, 256);
    if (getentropy(bytes + done, count) != 0) {
      return false;
    }
    done += count;
  }
  return true;
#endif
}

}  // namespace

// u32 NetDll_XNetRandom(u32 caller, u8* buffer, u32 length)
REX_DETAIL_EXPORT_DEFINE(__imp__NetDll_XNetRandom) {
  const u32 buffer = ctx.r4.u32;
  const u32 length = ctx.r5.u32;
  if (buffer && length) {
    u8* bytes = rex::memory::GuestMembase(base).TranslateVirtual<u8*>(buffer);
    if (!FillRandom(bytes, length)) {
      REXLOG_ERROR("XNetRandom: the system gave no random bytes, the bytes are not random");
    }
  }
  ctx.r3.u64 = 0;
}
