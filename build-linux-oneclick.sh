#!/bin/sh
# Disc-free Linux one-click candidate. Build out of fresh, separate directories.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
G="$ROOT/games/hail-to-the-king"
BUILD="$G/build/linux-oneclick"
OUT="$ROOT/oneclick-build-linux"
if [ "$#" -ge 1 ]; then BUILD="$1"; fi
if [ "$#" -ge 2 ]; then OUT="$2"; fi
if [ -e "$BUILD" ] || [ -e "$OUT" ]; then
  echo "Choose fresh build and output directories; existing files and saves are preserved." >&2; exit 1
fi
GEN=Ninja
command -v ninja >/dev/null 2>&1 || GEN="Unix Makefiles"
SDLI=$( (sdl2-config --cflags 2>/dev/null || echo) | tr ' ' '\n' | sed -n 's/^-I\(.*\)\/SDL2$/\1/p' | head -1)
if [ -n "$SDLI" ]; then
  cmake -S "$G" -B "$BUILD" -G "$GEN" -DCMAKE_BUILD_TYPE=Release -DPLATFORM=sdl -DJIT=ON -DKH_DEVELOPER_TESTS=OFF -DSDL2_LIB=SDL2 -DEXT_INC="$SDLI"
else
  cmake -S "$G" -B "$BUILD" -G "$GEN" -DCMAKE_BUILD_TYPE=Release -DPLATFORM=sdl -DJIT=ON -DKH_DEVELOPER_TESTS=OFF -DSDL2_LIB=SDL2
fi
cmake --build "$BUILD" --parallel 4
mkdir -p "$OUT/textures" "$OUT/licenses"
cp "$BUILD/hail-to-the-king" "$OUT/"
cp -R "$G/textures/prompts" "$OUT/textures/"
cp -R "$ROOT/licenses/common" "$OUT/licenses/"
cp "$G/dist/README-linux-oneclick.txt" "$OUT/README.txt"
cp "$ROOT/README.md" "$ROOT/REBUILD-AND-NOTICES.md" "$ROOT/THIRD_PARTY.md" "$ROOT/STB-MIT-NOTICES.txt" "$OUT/"
cp "$ROOT/LICENSE" "$OUT/LICENSE.txt"
cp "$G/third_party/tinycc/COPYING" "$OUT/LICENSE-TinyCC.txt"
cp "$G/third_party/tinycc/UPSTREAM.txt" "$OUT/TinyCC-UPSTREAM.txt"
cat > "$OUT/run.sh" <<'EOF'
#!/bin/sh
cd -- "$(dirname -- "$0")"
exec ./hail-to-the-king "$@"
EOF
chmod +x "$OUT/run.sh" "$OUT/hail-to-the-king"
printf 'Disc-free Linux one-click candidate: %s\n' "$OUT"
