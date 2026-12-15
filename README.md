# RB3DX-Recomp

Static recompilation of Rock Band 3 Deluxe (Xbox 360, title ID 45410914) with the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) v0.15.0.

**Status: songs play.** 14 of 14 test launches kept drawing frames for 25 seconds, and the band members draw correctly in a song. Song packs in `dlc/` load and their songs appear in the song list (tested with two packs of about 2.5 and 3.3 GB).

`run_game.bat` starts the game with `--gpu.xenos.readback_resolve=full`. Without it, the band members' textures are black or multicoloured, because the game reads back textures it draws on the GPU. `fast` fixes the band members too, but it copies a frame late, and solid blue frames then flash between the shots of the song intro.

It also passes `--title.game_writable=true`, because Deluxe saves its settings as `dx_*.dta` files in the game folder. Without it, the SDK opens `game_files` read-only and Deluxe reports that it could not save its settings.

A startup freeze in the SDK is worked around in `src/rb3dx_hooks.cpp`: when the game resets its GPU command ring, the SDK keeps the old write pointer and can replay the old commands. Before the workaround, 9 of 14 launches froze within about 15 seconds, with `ExecutePacketType0 overflow` errors in the log.

No game files are included. You need your own copy of the game.

## Layout

| Path | Contents |
|---|---|
| `assets/` | Our own art, such as the icon |
| `cmake/` | Build helpers, including the SDK download script |
| `config/` | Codegen settings, split by purpose, and the parts of the manifest, which CMake writes to `rb3dx_manifest.toml` |
| `dlc/` | Song packs: CON and LIVE files, loaded at each start (not committed, see [dlc/README.md](dlc/README.md)) |
| `docs/` | Notes on the executable and on fixes |
| `game_files/` | Your game files (not committed) |
| `generated/` | Recompiled C++ (build output, never edit) |
| `rb3e_dll/` | Hooks built into the recompiled RB3Enhanced.dll |
| `rexglue/` | The SDK (not committed) |
| `settings/` | Runtime settings |
| `src/` | Our code: the app, hooks and game fixes |
| `tools/` | Helper scripts |

## Setup

Needs Visual Studio 2026 with the C++ workload and Clang 22 or newer. Run these from an x64 Developer PowerShell in the project root.

1. Fetch the SDK:

   ```powershell
   cmake -P cmake/fetch-rexglue-sdk.cmake
   ```

2. Put the game files in `game_files/` (see [game_files/README.md](game_files/README.md)).

3. Build. This also recompiles `default.xex` into `generated/`:

   ```powershell
   cmake --preset win-amd64 -DCMAKE_PREFIX_PATH="$PWD\rexglue\win-amd64"
   cmake --build --preset win-amd64-release
   ```

   Codegen reports `bcl at 0x82272E90` and `0x82516324 from 0x8275D6E0`. Both are expected, and `src/rb3dx_hooks.cpp` replaces those functions.

4. Start the game with `run_game.bat`.

## RB3Enhanced

[RB3Enhanced](https://github.com/RBEnhanced/RB3Enhanced) is optional. When `RB3Enhanced.dll` is next to `default.xex` in `game_files/`, the build recompiles it along with the game. Without it, the build leaves the mod out. After you add, replace or remove the file, run both commands of the build step again. `RB3ELoader.xex` is not needed. The mod reads its settings from `game_files/rb3.ini` and loose files from `game_files/rb3/`. Its defaults are in the mod's source, in `assets/xbox_default_rb3.ini`. With `EnableHTTPServer` on, the mod serves a page at http://localhost:21070/ to browse and pick songs, which needs `assets/rb3e_index.html` from the mod's source in `game_files/`.

`src/rb3e.h` explains how the mod's patches reach the recompiled game. It needs `--runtime.writable_code_segments=true`, which `run_game.bat` passes. Start the game with `run_game.bat`, the executable alone lacks the settings it needs.

The hooks fit one build of the mod, now commit `c486878` of [carlallen/RB3Enhanced](https://github.com/carlallen/RB3Enhanced), the `NoDebug` file. For another build:

1. Replace `game_files/RB3Enhanced.dll`, and check out the mod's source at the commit it was built from.
2. Write the hooks again. `rb3dx_manifest.toml` has to include the mod, so run the `cmake --preset` command from Setup first:

   ```powershell
   rexglue\win-amd64\bin\rexglue.exe -f codegen rb3dx_manifest.toml
   perl tools/rb3e_gen.pl <path to the mod's source>
   ```

3. Build as above.

Not connected: the mod's sign-in patches for online play, because `src/xam_users.cpp` answers those questions for the profiles here. Online play is untested. Keep `EnableGoCentral`, `EnableLiveless`, `EnableNATPMP` and `EnableUPnP` off in `rb3.ini`.

To add songs, put CON and LIVE files in `dlc/` and start the game again (see [dlc/README.md](dlc/README.md)).
