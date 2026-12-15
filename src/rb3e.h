// rb3dx - ReXGlue Recompiled Project
//
// Runs RB3Enhanced (https://github.com/RBEnhanced/RB3Enhanced) with the recompiled game.
//
// The mod is an Xbox 360 DLL that patches the game's code in memory: it overwrites an instruction
// with a jump to its own function, a call, a constant or a nop. The recompiled game never reads
// its code from memory, so by themselves those patches do nothing.
//
// The DLL is recompiled too, and still writes its patches into guest memory. Each place that it
// can patch is a Site with a hook (generated/rb3e/rb3e_sites.cpp). The hook reads the instruction
// there and, when it is no longer the game's own, does what the new one says. So the mod decides
// at run time what is patched, from rb3.ini for example.
//
// The other direction is in rb3e_dll/. The mod calls the game through placeholder functions that
// it also fills in by writing instructions.

#pragma once

#include <span>

#include <rex/ppc/context.h>
#include <rex/ppc/recompiled_code.h>
#include <rex/types.h>

namespace rb3e {

struct Site {
  u32 address;
  u32 original = 0;  // The game's own instruction, read before the mod loads.
};

// Loads the mod and lets it apply its first patches. Call on the game's main thread, before the
// game starts. Without the DLL in the game folder it logs that and the game runs without the mod.
void Load(u8* base);

// For a site at the start of a function. Returns false when the original function should run.
bool Enter(PPCContext& ctx, u8* base, const Site& site);

// For a site inside a function. Runs the new instruction. Returns false when the original
// instruction should run.
bool Step(PPCContext& ctx, const Site& site);

// For a site whose new instruction is a jump inside the same function.
bool Changed(PPCContext& ctx, const Site& site);

// For a site on a function's return, which the mod replaces with a jump to its own function.
void CallBeforeReturn(PPCContext& ctx, const Site& site);

// Returns the function that the mod put at a call in main(), 0 when it put none.
u32 GetCallTarget(u8* base, u32 address);

// Calls the function at a guest address, in the game or in the mod.
void Call(PPCContext& ctx, u8* base, u32 target);

// In generated/rb3e/rb3e_sites.cpp, or src/rb3e_none.cpp in a build without the mod.
std::span<Site> GetSites();
::PPCFunc* FindOriginal(u32 address);

}  // namespace rb3e
