// rb3dx - ReXGlue Recompiled Project
//
// Finds functions by name in the running program, on Windows and Linux.

#pragma once

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace rb3dx {

// A function that the SDK's kernel library exports, also when this program defines the same name.
// Call it from the program itself, not from a recompiled DLL.
inline void* FindKernelSymbol(const char* name) {
#ifdef _WIN32
  HMODULE kernel = GetModuleHandleW(L"rexkernel.dll");
  return kernel ? reinterpret_cast<void*>(GetProcAddress(kernel, name)) : nullptr;
#else
  // RTLD_NEXT skips the program and searches the libraries it links.
  return dlsym(RTLD_NEXT, name);
#endif
}

// A function that the program exports. On Linux, CMakeLists.txt has to list its name too.
inline void* FindProgramSymbol(const char* name) {
#ifdef _WIN32
  return reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(nullptr), name));
#else
  return dlsym(RTLD_DEFAULT, name);
#endif
}

}  // namespace rb3dx
