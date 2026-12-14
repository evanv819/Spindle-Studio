#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
lib="$PWD/.pio/libdeps/spindle"
if [[ ! -f "$lib/lvgl/lvgl.h" ]]; then
  echo 'Build the PlatformIO project first to install the pinned libraries.'
  exit 1
fi
dest="${OUT:-$PWD/.pio/host}"
mkdir -p "$dest"
dest="$(cd "$dest" && pwd)"
base=$PWD
cd "$dest"
# Build the same LVGL C sources as the firmware, against the Mac SDK.
flags=(-O2 -DLV_CONF_INCLUDE_SIMPLE "-I$base/include" "-I$lib/lvgl" "-I$lib/ArduinoJson/src")
if [[ "${SANITIZE:-0}" = 1 ]]; then flags+=(-fsanitize=address,undefined -g); fi
sources=()
while IFS= read -r f; do sources+=("$f"); done < <(find "$lib/lvgl/src" -name '*.c')
clang -std=c11 "${flags[@]}" -c "${sources[@]}" "$base"/src/ui/fonts/*.c
clang++ -std=c++17 "${flags[@]}" -I"$base/src" "$base/tests/host.cpp" "$base/src/ui/screen.cpp" \
  "$base/src/media/images.cpp" ./*.o -o check
./check "$@"
