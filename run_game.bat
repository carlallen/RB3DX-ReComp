@echo off
setlocal
cd /d "%~dp0"
set "GAME=out\build\win-amd64\Release\rb3dx.exe"
if not exist "%GAME%" (
  echo The game has not been built yet. See README.md.
  pause
  exit /b 1
)
rem readback_resolve: the game reads back textures it draws on the GPU, such as the band members'.
rem   "full" waits for each copy. "fast" copies a frame late, which flashes solid blue frames
rem   between the shots of the song intro.
rem game_writable: Deluxe saves its settings as dx_*.dta files in the game folder.
rem writable_code_segments: the RB3Enhanced mod patches the game's code in memory, see src\rb3e.h.
rem user_root: saves and profiles go in saves\ in the project folder.
rem cache_root: the shader cache stays next to the game. It would be in saves\ otherwise.
rem mappings_file: button layouts for controllers that SDL does not know. A relative path would start
rem   at the .exe, so this is a full one.
start "" "%GAME%" --title.game_root=game_files --title.game_writable=true --runtime.writable_code_segments=true --gpu.xenos.readback_resolve=full --app.user_root=saves "--app.cache_root={app.root}/cache" "--hid.sdl.mappings_file=%CD%\config\gamecontrollerdb.txt"
