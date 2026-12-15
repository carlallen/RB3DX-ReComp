# dlc

Drop Rock Band 3 song packs and other downloadable content for this game here: CON and LIVE files, in this folder or in subfolders. Git ignores everything in this folder except this file.

Each time the game starts, it checks this folder:

- A new package is installed and stays here. The game opens it from this folder, so do not delete a file you still want to play.
- A package that was installed before is left alone.
- When you remove a file, its package is disabled, not deleted. Put the file back and it is enabled again.
- A file that is not a content package for Rock Band 3 is skipped.

The log, in `out/build/win-amd64/Release/logs/`, has a line for each package, starting with `dlc:`, and a summary line.

The folder is found relative to the folder the game starts in. `run_game.bat` and `run_game.sh` start the game in the project folder.
