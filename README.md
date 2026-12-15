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
| `config/` | Codegen settings, split by purpose and included from the manifest |
| `dlc/` | Song packs: CON and LIVE files, loaded at each start (not committed, see [dlc/README.md](dlc/README.md)) |
| `docs/` | Notes on the executable and on fixes |
| `game_files/` | Your game files (not committed) |
| `generated/` | Recompiled C++ (build output, never edit) |
| `rexglue/` | The SDK (not committed) |
| `settings/` | Runtime settings |
| `src/` | Our code: the app, hooks and game fixes |
| `tools/` | Helper scripts |

The folder layout follows [VivaPinataRecomp](https://github.com/crabinacrabic/VivaPinataRecomp). No code was copied from it.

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

## Players and profiles

**Current setup (the launcher below is set aside for now):** the game starts with no players. When a controller presses A for the first time, an overlay opens to pick a profile (or Guest) and an instrument: d-pad up and down for the profile, left and right for the instrument, A to play, B to cancel. The controller is hidden from the game until then. On Play it gets the lowest free game pad, its profile signs in on that pad, and the game is told the sign-ins changed. Unplugging a controller frees its pad and signs its player out. The one-gamepad and one-drum-kit rules apply in the overlay. The code is in `src/controller_setup.cpp`.

### The launcher (not used at the moment)

The game opens on a launcher. Each player presses A (green) on their controller to join, picks a profile with the d-pad or strum bar, and leaves with B (red). Start or the Play button starts the game once at least one player has joined. New profiles can be added and renamed on the same screen.

Players are numbered in the order they press A: the first is player 1 (the game's pad 0), the next player 2, and so on, whatever slot the SDK put their controller in. The other listed controllers come after the players. Players are chosen before the game starts. A controller that first presses a button during the game gets the lowest free pad and plays as a guest.

Profiles are listed in `user/profiles.txt` next to the executable. Each profile keeps its own saves in `user/<XUID>/`. The first profile, `User` (`B13EBABEBABEBABE`), is the SDK's own profile and keeps the saves made before profiles existed.

The SDK signs in one profile, on user 0, and its save calls always use that profile. `src/xam_users.cpp` replaces the game's sign-in exports and runs each save call as the calling player's profile. To do that it finds the SDK's profile in memory. If an SDK update changes how the profile is stored, the log says `the SDK profile was not found`, and every profile shares the saves of `User`.

### Controller types

The game tells instruments apart by the capabilities each controller reports: the device subtype, and for drums the flags and the button mask. The SDK's SDL driver guesses only the subtype, from the controller's name, so an instrument can show up as a plain controller. The launcher's "Game detects it as" column sets the type per slot: Automatic keeps what the driver reports, and the other choices replace it. The choice belongs to the slot, like the profile, and is kept in `user/controller_types.txt` between launches.

| Type | Subtype | Also set |
|---|---|---|
| Gamepad | `0x01` | |
| Rock Band guitar | `0x06` | force feedback flag |
| Guitar Hero guitar | `0x07` | force feedback flag |
| Drums | `0x08` | force feedback flag, buttons `0xF7FF` (a Rock Band kit) |
| Keys | `0x0F` | force feedback flag |

The values are the ones [Santroller](https://github.com/sanjay900/Santroller) reports for each instrument (`include/protocols/xinput.hpp` and `src/emulation/usb/xinput_device.cpp`).

A controller appears in the launcher, and in the game, only once it has pressed a button. Until then the game is told nothing is connected on its slot. A controller that presses a button during the game appears then, and one that is unplugged is hidden again until it presses a button.

The launcher does not start the game while more than one listed controller is detected as Gamepad, or more than one as Drums. Every listed controller counts, joined or not.

Only the capabilities change. The buttons and sticks stay as the controller sends them.

### Player IDs

The game finds the player on each pad by a 16-byte ID made from `NetDll_XNetRandom`. The SDK's version fills the buffer with `0xBB`, so every player got the same ID: with two players both controllers drove player 1, and a guitar on one pad could crash the game. `src/xnet_random.cpp` replaces it with random bytes from Windows.

## Songs

To add songs, put CON and LIVE files in `dlc/` and start the game again (see [dlc/README.md](dlc/README.md)).
