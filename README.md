<div align="center">

# RB3DX Recomp

**Rock Band 3 Deluxe (Xbox 360) running natively on Windows and Linux PCs**

[![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20x64-0078D6)](#what-you-need)
[![Title ID](https://img.shields.io/badge/Title%20ID-45410914-107C10)](#what-you-need)
[![ReXGlue SDK](https://img.shields.io/badge/ReXGlue%20SDK-v0.15.0-8A2BE2)](https://github.com/rexglue/rexglue-sdk)
[![Status](https://img.shields.io/badge/status-songs%20play-2ea44f)](#what-works)

</div>

---

## What is this?

The Xbox 360 version of Rock Band 3 Deluxe, converted into a normal PC program. It is not an emulator: the game's code is translated to C++ with the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) ("static recompilation").

> [!IMPORTANT]
> **No game files are included.** You need your own copy of the game.

## What you need

- A 64-bit Windows or Linux PC. Linux needs a graphics card with a Vulkan driver
- Your own copy of Rock Band 3 for Xbox 360, with Rock Band 3 Deluxe applied

To build on Windows:

- [Visual Studio 2026](https://visualstudio.microsoft.com/) with the **Desktop development with C++** workload
- Clang 22 or newer
- [Git](https://git-scm.com/)

To build on Linux: Clang 20 or newer, lld, CMake 3.25 or newer, Ninja, Git and the GCC 13 C++ library, which the SDK was built with. On Ubuntu:

```sh
sudo apt install git cmake ninja-build clang lld g++-13 libstdc++-13-dev
```

## Setup on Windows

Run the commands in an **x64 Developer PowerShell**.

1. **Download the project:**

   ```powershell
   git clone https://github.com/carlallen/RB3DX-ReComp.git
   cd RB3DX-ReComp
   ```

2. **Download the SDK:**

   ```powershell
   cmake -P cmake/fetch-rexglue-sdk.cmake
   ```

3. **Add your game files** to `game_files/`. See [game_files/README.md](game_files/README.md).

4. **Build:**

   ```powershell
   cmake --preset win-amd64 -DCMAKE_PREFIX_PATH="$PWD\rexglue\win-amd64"
   cmake --build --preset win-amd64-release
   ```

5. **Play:** double-click `run_game.bat`. Don't start the executable directly, it needs the settings in that file.

## Setup on Linux

1. **Download the project and the SDK:**

   ```sh
   git clone https://github.com/carlallen/RB3DX-ReComp.git
   cd RB3DX-ReComp
   cmake -P cmake/fetch-rexglue-sdk.cmake
   ```

2. **Add your game files** to `game_files/`. See [game_files/README.md](game_files/README.md).

3. **Build:**

   ```sh
   cmake --preset linux-amd64 -DCMAKE_PREFIX_PATH="$PWD/rexglue/linux-amd64"
   cmake --build --preset linux-amd64-release
   ```

4. **Play:** run `./run_game.sh`.

## Controllers and profiles

- Press **A** on a controller to join, then pick its type: gamepad, Rock Band guitar, Guitar Hero guitar, drums or keys. Up to four players can join.
- Pick your profile in the game's **Choose Profile** menu when you join, or add one with **New Profile** and a keyboard. Each profile has its own saves.
- **Drop out** in the game's menu signs you out and disconnects your controller. Press **A** to join again.

## DLC

Put CON and LIVE files in `dlc/` and start the game again. See [dlc/README.md](dlc/README.md).

## Saves

Saves and profiles are in `saves/`. See [saves/README.md](saves/README.md) to back them up, or to keep the saves of an older version.

## RB3Enhanced

[RB3Enhanced](https://github.com/RBEnhanced/RB3Enhanced) is optional. To use it, install it like normal into `game_files/`, then repeat the build step. See [game_files/README.md](game_files/README.md#rb3enhanced-optional) for the files.

Not connected: the mod's sign-in patches for online play. Keep `EnableGoCentral`, `EnableLiveless`, `EnableNATPMP` and `EnableUPnP` off in `rb3.ini`.

## What works

| | |
| :-- | :-- |
| ✅ | Menus and playing songs |
| ✅ | Song packs from `dlc/` |
| ✅ | Saving Deluxe settings |
| ⚠️ | Online play is untested |

## If something goes wrong

| Problem | What to do |
| :-- | :-- |
| Band members are black or multicoloured | Start the game with `run_game.bat` |
| Deluxe can't save its settings | Start the game with `run_game.bat` |
| The build reports `bcl at 0x82272E90` and `0x82516324 from 0x8275D6E0` | Both are expected, ignore them |
| The build fails after you remove `RB3Enhanced.dll` | Run both commands of the build step, not only the second |

Logs are in `out/build/win-amd64/Release/logs/`, or `out/build/linux-amd64/Release/logs/` on Linux. On Linux, start the game with `run_game.sh` wherever the table says `run_game.bat`.

## For developers

See [docs/technical-notes.md](docs/technical-notes.md) for the project layout, launch options and game fixes.

## Credits

- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk): recompiler and runtime
- [RB3Enhanced](https://github.com/RBEnhanced/RB3Enhanced): the optional mod
- [Rock Band 3 Deluxe](https://rb3dx.milohax.org): the version of the game this project runs
- [Santroller](https://github.com/sanjay900/Santroller): reference for the instrument types
- Harmonix: the original game

## Legal

This is an unofficial fan project, not affiliated with or endorsed by Harmonix, Microsoft or the makers of the mods above. It contains no game files. You need your own legally obtained copy.
