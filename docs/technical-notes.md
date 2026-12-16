# Technical notes

## Project layout

| Path | Contents |
|---|---|
| `assets/` | Our own art, such as the icon |
| `cmake/` | Build helpers, including the SDK download script |
| `config/` | Codegen settings, split by purpose, and the parts of the manifest, which CMake writes to `rb3dx_manifest.toml` |
| `dlc/` | Song packs: CON and LIVE files, loaded at each start (not committed, see [dlc/README.md](../dlc/README.md)) |
| `docs/` | Notes on the executable and on fixes |
| `game_files/` | Your game files (not committed) |
| `generated/` | Recompiled C++ (build output, never edit) |
| `rb3e_dll/` | Hooks built into the recompiled RB3Enhanced.dll |
| `rexglue/` | The SDK (not committed) |
| `saves/` | Your saves and profiles (not committed, see [saves/README.md](../saves/README.md)) |
| `settings/` | Runtime settings |
| `src/` | Our code: the app, hooks and game fixes |
| `tools/` | Helper scripts |

## Launch options

`run_game.bat` (Windows) and `run_game.sh` (Linux) start the game with `--gpu.xenos.readback_resolve=full`. Without it, the band members' textures are black or multicoloured, because the game reads back textures it draws on the GPU. `fast` fixes the band members too, but it copies a frame late, and solid blue frames then flash between the shots of the song intro.

It also passes `--title.game_writable=true`, because Deluxe saves its settings as `dx_*.dta` files in the game folder. Without it, the SDK opens `game_files` read-only and Deluxe reports that it could not save its settings.

`--runtime.writable_code_segments=true` is for RB3Enhanced, which patches the game's code in memory.

`--app.user_root=saves` keeps the saves in the project folder, so they survive deleting `out/`. `--app.cache_root` keeps the shader cache out of it.

`--hid.sdl.mappings_file` names `config/gamecontrollerdb.txt`, the button layouts of controllers that SDL does not know, such as Santroller instruments with XInput turned off. Linux has two lines for them, because the kernel numbers the buttons differently for HID devices and for Xbox 360 controllers. SDL ignores a controller without a layout, and the log says it "has no gamepad mapping". The path is a full one because the SDK starts relative ones at the game's `.exe`.

SDL calls such an instrument a gamepad, so `src/instrument_detect.cpp` asks Santroller controllers for their type when they connect. The controller window then shows it, as in "Automatic (Drums)".

On Linux it reads the type from the USB descriptors. A Santroller controller that acts as an Xbox 360 controller always has it there, and one that acts as a HID device has since 10.8.53. Older firmware in HID mode has to be asked through `/dev/hidraw*`, which only root can open by default. Update the firmware, pick the type by hand, or add a udev rule such as `/etc/udev/rules.d/70-santroller.rules`:

```
KERNEL=="hidraw*", ATTRS{idVendor}=="1209", ATTRS{idProduct}=="2883", TAG+="uaccess"
```

## Game fixes

A startup freeze in the SDK is worked around in `src/rb3dx_hooks.cpp`: when the game resets its GPU command ring, the SDK keeps the old write pointer and can replay the old commands. Before the workaround, 9 of 14 launches froze within about 15 seconds, with `ExecutePacketType0 overflow` errors in the log. With it, 14 of 14 test launches kept drawing frames for 25 seconds.

Codegen reports `bcl at 0x82272E90` and `0x82516324 from 0x8275D6E0`. Both are expected, and `src/rb3dx_hooks.cpp` replaces those functions.

The SDK's `XNetRandom` always returns the same bytes, which gave every player the same ID. `src/xnet_random.cpp` returns real random bytes.

## Profile menu

The game's "Choose Profile" menu lists the profiles of `saves/profiles.txt`, with the one used last first. `src/profile_menu.cpp` fills a list that the game has for swapping to another signed in profile. "New Profile" is the game's "Sign In" row, and opens a window of `src/controller_setup.cpp` that asks for a name. Other sign-in prompts in the game open the sign-in window of that file, which lists the profiles too.

## Exit Game

Deluxe has an Exit Game button for PC, inside `#ifdef MHX_PC` in its scripts. `src/exit_button.cpp` defines that macro when the game starts. Deluxe also uses it to stop forcing vsync on, and to hide its own vsync setting.

The button runs the script command `exit`, and `src/main.cpp` then closes the program. Deluxe's own reboots, such as after a theme change, still show the SDK's box with Restart and Exit.

## Linux

The SDK draws with Vulkan on Linux. Its package was built with libstdc++ 13, and configure stops when the compiler uses another release and GCC 13 is not installed.

The recompiled RB3Enhanced.dll finds `rb3e_FindOriginal` in the executable by name, which a linker option in `CMakeLists.txt` exports. Don't turn on `ENABLE_EXPORTS` instead: the game's functions would then replace the DLL's functions of the same name.

## RB3Enhanced

`src/rb3e.h` explains how the mod's patches reach the recompiled game. `cmake/write-manifest.cmake` adds the mod to the build when `game_files/RB3Enhanced.dll` exists.

The hooks fit one build of the mod, so configure writes them for the DLL that is there, to `generated/rb3e/`. `cmake/rb3enhanced.cmake` reads the commit from the DLL, downloads its source from the [RB3Enhanced repository](https://github.com/RBEnhanced/RB3Enhanced), and runs `tools/rb3e_gen.pl`. GitHub serves the commits of public forks at that address too. To use a local copy of the source, configure with `-DRB3E_SOURCE_DIR=<folder>`.

The mod's sign-in patches are not connected, because `src/xam_users.cpp` answers those questions for the profiles here.
