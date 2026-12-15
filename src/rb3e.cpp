// rb3dx - ReXGlue Recompiled Project
//
// See src/rb3e.h.

#include "rb3e.h"

#include "generated/default/rb3dx_funcs.h"

#include <rex/filesystem/file_system.h>
#include <rex/kernel/module.h>
#include <rex/kernel/runtime_settings.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>

namespace rb3e {
namespace {

constexpr const char* kModule = "RB3Enhanced.dll";

constexpr u32 kNop = 0x60000000;
constexpr u32 kReturn = 0x4E800020;

// Guest memory, null until the sites have their original instructions.
u8* g_base = nullptr;

u32 Read(u8* base, u32 address) { return REX_LOAD_U32(address); }

// b and bl, with a relative target.
bool IsBranch(u32 code) { return (code & 0xFC000002) == 0x48000000; }
bool IsCall(u32 code) { return IsBranch(code) && (code & 1) != 0; }

u32 GetBranchTarget(u32 code, u32 address) {
  const i32 offset = static_cast<i32>((code & 0x03FFFFFC) << 6) >> 6;
  return address + static_cast<u32>(offset);
}

// Runs "li rD, value". Returns false for any other instruction.
bool RunLoadImmediate(PPCContext& ctx, u32 code) {
  if ((code & 0xFC1F0000) != 0x38000000) {
    return false;
  }
  const i64 value = static_cast<i16>(code & 0xFFFF);
  switch ((code >> 21) & 31) {
    case 3: ctx.r3.s64 = value; return true;
    case 7: ctx.r7.s64 = value; return true;
    case 11: ctx.r11.s64 = value; return true;
    case 29: ctx.r29.s64 = value; return true;
    default: return false;
  }
}

// The mod looks for each file on three USB drives too. Without a drive there, the SDK logs an error each
// time, which made 90,000 lines in half a minute. Empty drives answer "not found" quietly.
void MountEmptyDrives(rex::kernel::TitleRuntime& runtime) {
  for (const char* path : {"\\Device\\Mass0", "\\Device\\Mass1", "\\Device\\Mass2"}) {
    rex::filesystem::MountEntry entry;
    entry.path = path;
    entry.type = rex::filesystem::ProviderType::kMemory;
    if (auto result = runtime.GetFileSystem().Mount(entry); !result) {
      REXLOG_WARN("rb3e: could not add an empty drive at {}: {}", path,
                  result.error().GetDescription());
    }
  }
}

void ReportUnknown(u32 address, u32 code) {
  REXLOG_ERROR("rb3e: the mod wrote {:08X} at {:08X}, which no hook here understands", code,
               address);
}

}  // namespace

void Call(PPCContext& ctx, u8* base, u32 target) { REX_CALL_INDIRECT_FUNC(target); }

bool Enter(PPCContext& ctx, u8* base, const Site& site) {
  if (!g_base) {
    return false;
  }
  const u32 code = Read(base, site.address);
  if (code == site.original) [[likely]] {
    return false;
  }
  if (code == kReturn) {
    return true;
  }
  if (IsBranch(code) && !IsCall(code)) {
    Call(ctx, base, GetBranchTarget(code, site.address));
    return true;
  }
  // "li r3, value" and a return.
  if (Read(base, site.address + 4) == kReturn && RunLoadImmediate(ctx, code)) {
    return true;
  }
  ReportUnknown(site.address, code);
  return false;
}

bool Step(PPCContext& ctx, const Site& site) {
  if (!g_base) {
    return false;
  }
  const u32 code = Read(g_base, site.address);
  if (code == site.original) [[likely]] {
    return false;
  }
  if (code == kNop || RunLoadImmediate(ctx, code)) {
    return true;
  }
  if (IsCall(code)) {
    ctx.lr = site.address + 4;
    Call(ctx, g_base, GetBranchTarget(code, site.address));
    return true;
  }
  ReportUnknown(site.address, code);
  return false;
}

bool Changed(PPCContext&, const Site& site) {
  return g_base && Read(g_base, site.address) != site.original;
}

void CallBeforeReturn(PPCContext& ctx, const Site& site) {
  if (Changed(ctx, site)) {
    Call(ctx, g_base, GetBranchTarget(Read(g_base, site.address), site.address));
  }
}

u32 GetCallTarget(u8* base, u32 address) {
  const u32 code = Read(base, address);
  return IsCall(code) ? GetBranchTarget(code, address) : 0;
}

void Load(u8* base) {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  if (!runtime || GetSites().empty()) {
    return;
  }
  if (!runtime->GetRuntimeSettings().writable_code_segments.Get()) {
    REXLOG_WARN("rb3e: not loaded, it needs --runtime.writable_code_segments=true");
    return;
  }
  for (Site& site : GetSites()) {
    site.original = Read(base, site.address);
  }
  g_base = base;
  MountEmptyDrives(*runtime);

  const auto module = runtime->GetModuleRegistry().LoadUserModule(kModule);
  if (!module) {
    REXLOG_WARN("rb3e: {} not loaded, the game runs without it: {}", kModule,
                module.error().GetDescription());
    return;
  }
  REXLOG_INFO("rb3e: {} loaded", kModule);
}

}  // namespace rb3e

// The recompiled DLL finds this by name. It returns the game's own function at an address, without
// the hook that would lead back into the mod. The DLL does not build on Linux yet.
extern "C"
#ifdef _WIN32
__declspec(dllexport)
#endif
::PPCFunc* rb3e_FindOriginal(u32 address) {
  return rb3e::FindOriginal(address);
}
