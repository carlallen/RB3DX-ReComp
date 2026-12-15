# game_files

Your own copy of the game goes here. Git ignores everything in this folder except this file.

1. Copy the extracted contents of your Rock Band 3 (Xbox 360) disc into this folder, so that `default.xex` is directly inside `game_files/`.
2. Apply Rock Band 3 Deluxe over the top, following the instructions that come with Rock Band 3 Deluxe. Let it replace existing files, including `default.xex`.

Afterwards the folder should contain at least:

    default.xex                 replaced by the Deluxe (Title Update 5) version
    AvatarAwards
    nxeart
    charnames.zbm
    gen/main_xbox.hdr
    gen/main_xbox_0.ark ... main_xbox_9.ark
    gen/patch_xbox.hdr          added by Deluxe
    gen/patch_xbox_0.ark        added by Deluxe

If the `patch_xbox` files are missing, Deluxe has not been applied.

## RB3Enhanced (optional)

Copy these from the RB3Enhanced download. The last four files are in its `rb3` folder: copy the contents of that folder, not the folder itself. `RB3ELoader.xex` is not needed.

| File | Needed for |
|---|---|
| `RB3Enhanced.dll` | The mod itself, required for everything below |
| `rb3.ini` | The mod's settings. Without it, the mod uses its defaults |
| `rb3e_index.html` | The web page to browse and pick songs, at http://localhost:21070/. Set `EnableHTTPServer = true` in `rb3.ini` |
| `config/gen/preload_subdirs.dtb` | Game origin icons in the song list. Set `GameOriginIcons = true` in `rb3.ini` |
| `ui/resource/fonts/gen/game_origins.milo_xbox` | Game origin icons |
| `ui/resource/list/gen/list_song_select_browser.milo_xbox` | Game origin icons |

The build reads the commit from the DLL and downloads the matching source from GitHub, so the first build with a DLL needs an internet connection. After you add, replace or remove the DLL, run both commands of the build step in the [main README](../README.md) again. The other files are read when the game runs.
