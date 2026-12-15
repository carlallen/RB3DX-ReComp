// rb3dx - ReXGlue Recompiled Project
//
// Stands in for generated/rb3e/rb3e_sites.cpp in a build without RB3Enhanced: nothing to patch.

#include "generated/default/rb3dx_funcs.h"

#include <rex/ppc/hook.h>

#include "rb3e.h"

std::span<rb3e::Site> rb3e::GetSites() { return {}; }
::PPCFunc* rb3e::FindOriginal(u32) { return nullptr; }

// A fix of this project, see src/rb3dx_hooks.cpp. With the mod, its own hook calls the fix.
REX_EXTERN(rb3dx_DataSetOriginal);
REX_HOOK_RAW(sub_8275D670) { rb3dx_DataSetOriginal(ctx, base); }
