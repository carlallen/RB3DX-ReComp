// rb3dx - ReXGlue Recompiled Project
//
// Addresses are for the Rock Band 3 Deluxe default.xex (title 45410914, v0.0.5.1).
// Codegen still reports the two replaced functions below. These replacements are what runs.

#include "generated/default/rb3dx_funcs.h"

#include <rex/ppc/hook.h>
#include <rex/ppc/midasm.h>
#include <rex/ppc/mmio.h>

#include "rb3e.h"

// Works around a startup freeze in the SDK (seen in 0.14.0 and 0.15.0).
//
// The game creates its graphics device twice while it starts. Each time it calls
// VdInitializeRingBuffer and resets its own write index to 0, but it writes the GPU write
// pointer (CP_RB_WPTR) only with its next submit. The SDK's VdInitializeRingBuffer resets the
// read position to 0 and keeps the old write pointer. If the GPU thread runs before that next
// submit, it executes the whole old ring again, and the picture freezes within seconds with
// "ExecutePacketType0 overflow" errors in the log.
//
// 0xBAADF00D is the write pointer value that the SDK's GPU thread treats as "nothing to do", so
// it waits until the game's next submit sets a real one. The game has waited for the GPU to go
// idle before this point, so nothing unfinished is dropped.
REX_MIDASM_HOOK(rb3dx_ParkRingWritePointer, (u32 device)) {
  (void)device;  // A hook takes at least one register. r31 holds the device here.
  constexpr u32 kCpRbWptr = 0x7FC80714;
  constexpr u32 kGpuIdle = 0xBAADF00D;
  rex::ppc::MMIOStore32(kCpRbWptr, kGpuIdle);
}
REX_MIDASM_AT(rb3dx_ParkRingWritePointer, 0x82867E04, before, r31);

// main(argc, argv). Replaced whole, because the executable calls the main loop
// with "bcl 20,lt" at 0x82272E90. That form always branches, but codegen does
// not translate it.
REX_HOOK_RAW(sub_82272E68) {
  constexpr u32 kFrameSize = 112;
  constexpr u32 kAppOffset = 80;

  const u32 argc = ctx.r3.u32;
  const u32 argv = ctx.r4.u32;
  const u64 caller_sp = ctx.r1.u64;

  ctx.r1.u64 = ctx.r1.u32 - kFrameSize;
  REX_STORE_U32(ctx.r1.u32, static_cast<u32>(caller_sp));
  const u32 app = ctx.r1.u32 + kAppOffset;

  // The mod patches the call below when it loads, to set itself up before the app object exists.
  rb3e::Load(base);

  // Construct the app object.
  ctx.r3.u64 = app;
  ctx.r4.u64 = argc;
  ctx.r5.u64 = argv;
  ctx.lr = 0x82272E8C;
  rb3e::Call(ctx, base, rb3e::GetCallTarget(base, 0x82272E88));

  // Run the main loop. This is the call that codegen misses.
  ctx.r3.u64 = app;
  sub_82270080(ctx, base);

  // Destroy the app object.
  ctx.r3.u64 = app;
  sub_82270000(ctx, base);

  ctx.r3.u64 = 0;
  ctx.r1.u64 = caller_sp;
}

// Evaluates a script node. r3 is the result, r4 points to the node pointer.
// Replaced whole, because 0x8275D6E0 jumps to a type check that was patched into
// spare space at 0x82516324, and that code jumps back into the middle of this
// function. RB3Enhanced patches this function too, so the hook itself is in
// generated/rb3e/rb3e_sites.cpp, or src/rb3e_none.cpp in a build without the mod.
REX_EXTERN(rb3dx_DataSetOriginal) {
  constexpr u32 kFrameSize = 128;

  const u32 result = ctx.r3.u32;
  const u32 node_ptr = ctx.r4.u32;
  const u64 caller_sp = ctx.r1.u64;

  ctx.r1.u64 = ctx.r1.u32 - kFrameSize;
  REX_STORE_U32(ctx.r1.u32, static_cast<u32>(caller_sp));

  ctx.r3.u64 = REX_LOAD_U32(node_ptr) + 16;
  sub_8274AE98(ctx, base);
  ctx.r4.u64 = ctx.r3.u64;
  ctx.r3.u64 = result;
  sub_8274A9D0(ctx, base);

  const u32 node = REX_LOAD_U32(node_ptr);
  if (REX_LOAD_U32(node + 12) == 19) {
    ctx.r3.u64 = REX_LOAD_U32(0x82E05DB4);
    ctx.r4.u64 = REX_LOAD_U32(node + 8);
    ctx.r5.u64 = result;
    sub_8275A650(ctx, base);
  } else if (REX_LOAD_U32(node + 8 + 4) == 2) {
    // The patched check: only type 2 continues here, any other type is skipped.
    ctx.r3.u64 = node + 8;
    ctx.r4.u64 = node_ptr;
    sub_8274A9A8(ctx, base);
    ctx.r4.u64 = result;
    sub_8274ADA8(ctx, base);
  }

  ctx.r3.u64 = result;
  ctx.r1.u64 = caller_sp;
}
