#!/bin/sh
# Starts the game on Linux. Extra arguments are passed on to it.
cd "$(dirname "$0")" || exit 1
case "$(uname -m)" in
  aarch64|arm64) platform=linux-arm64 ;;
  *) platform=linux-amd64 ;;
esac
game="out/build/$platform/Release/rb3dx"
if [ ! -x "$game" ]; then
  echo "The game has not been built yet. See README.md." >&2
  exit 1
fi
# run_game.bat explains these options. Keep the two files the same.
exec "$game" --title.game_root=game_files --title.game_writable=true \
  --runtime.writable_code_segments=true --gpu.xenos.readback_resolve=full \
  --app.user_root=saves "--app.cache_root={app.root}/cache" \
  "--hid.sdl.mappings_file=$PWD/config/gamecontrollerdb.txt" "$@"
