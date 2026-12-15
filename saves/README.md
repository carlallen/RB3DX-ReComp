# saves

Your saves and profiles. Git ignores everything in this folder except this file. To back up your progress, copy the folder while the game is closed.

- `profiles.txt` lists the profiles.
- Each folder with a name like `B13EBABEBABEBABE` has the saves of one profile.
- `0000000000000000` keeps track of the song packs from `dlc/`.

`run_game.bat` and `run_game.sh` tell the game to use this folder.

Older versions kept all this in `out/build/win-amd64/Release/user/`, or `out/build/linux-amd64/Release/user/` on Linux. To keep those saves, move everything in there except `cache` to this folder before you start the game.
