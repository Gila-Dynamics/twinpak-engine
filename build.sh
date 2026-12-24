#!/usr/bin/env bash
# Builds the Twinpak engine -> WebAssembly: unmodified mGBA 0.11 (MPL 2.0), LakeSnes (MIT) with
# engine/patches/lakesnes.patch, tetanes-core (MIT OR Apache-2.0) with
# engine/patches/tetanes.patch, and the glue in this folder.
#   Needs Emscripten (emcc, emcmake), CMake, and Rust with the wasm32-unknown-emscripten target
#   (macOS: brew install emscripten cmake rustup && rustup target add wasm32-unknown-emscripten).
#   EMSDK must be active (source emsdk_env.sh). Output: src/app/engine/core/twinpak-core.{mjs,wasm}
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
TAG="${MGBA_TAG:-0.11.0}"
WORK="${TWINPAK_ENGINE_WORK:-$HERE/.work}"
OUT="${TWINPAK_ENGINE_OUT:-$HERE/../src/app/engine/core}"
mkdir -p "$WORK" "$OUT"
# Keep the build machine's folder names out of the result.
MAP="-ffile-prefix-map=$HOME=/build"
export RUSTFLAGS="${RUSTFLAGS:-} --remap-path-prefix=$HOME=/build"
JOBS="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
LAKESNES_REV="${LAKESNES_REV:-048a0d72568668f74e0cdf371dcd9e8efd614965}"
if [ ! -d "$WORK/lakesnes" ]; then
  git clone https://github.com/dinkc64/LakeSnes.git "$WORK/lakesnes"
  git -C "$WORK/lakesnes" checkout -q "$LAKESNES_REV"
  # The patch brings its own sound-unit file (our start-up routine in place of the console's
  # boot ROM), so the upstream one is removed first and none of it is quoted in the patch.
  rm "$WORK/lakesnes/snes/apu.c"
  git -C "$WORK/lakesnes" apply "$HERE/patches/lakesnes.patch"
fi
TETANES_REV="${TETANES_REV:-5c8676249495fbcacd169ac6ecdbc8486118b0d4}"
if [ ! -d "$WORK/tetanes" ]; then
  git clone https://github.com/lukexor/tetanes.git "$WORK/tetanes"
  git -C "$WORK/tetanes" checkout -q "$TETANES_REV"
  git -C "$WORK/tetanes" apply "$HERE/patches/tetanes.patch"
  # Our own colour table (make_palette.py) in place of the upstream palette file.
  cp "$HERE/palette.pal" "$WORK/tetanes/tetanes-core/ntscpalette.pal"
fi
(cd "$HERE/nes" && cargo build --locked --release --target wasm32-unknown-emscripten)
NES_LIB="$HERE/nes/target/wasm32-unknown-emscripten/release/libtwinpak_nes.a"
[ -d "$WORK/mgba" ] || git clone --depth 1 --branch "$TAG" https://github.com/mgba-emu/mgba.git "$WORK/mgba"
emcmake cmake -S "$WORK/mgba" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release \
  -DLIBMGBA_ONLY=ON -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DM_CORE_GBA=ON -DM_CORE_GB=ON \
  -DUSE_ZLIB=OFF -DUSE_PNG=OFF -DUSE_LIBZIP=OFF -DUSE_MINIZIP=OFF -DUSE_SQLITE3=OFF -DUSE_ELF=OFF \
  -DUSE_LZMA=OFF -DUSE_FFMPEG=OFF -DUSE_EDITLINE=OFF -DUSE_GDB_STUB=OFF -DUSE_DISCORD_RPC=OFF \
  -DUSE_LUA=OFF -DUSE_EPOXY=OFF -DUSE_DEBUGGERS=OFF -DENABLE_SCRIPTING=OFF -DBUILD_GL=OFF -DBUILD_GLES2=OFF \
  -DBUILD_GLES3=OFF -DBUILD_LTO=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_C_FLAGS="-O3 -DDISABLE_THREADING -D_GNU_SOURCE $MAP"
cmake --build "$WORK/build" -j"$JOBS"
LIB="$(find "$WORK/build" -name 'libmgba.a' | head -1)"
# The glue must see mGBA's structures exactly as the library was built (same feature switches).
DEFS="$(sed -n 's/^C_DEFINES = //p' "$WORK/build/CMakeFiles/mgba.dir/flags.make")"
emcc -O3 $MAP ${TWINPAK_EMCC_FLAGS:-} $DEFS -DDISABLE_THREADING -D_GNU_SOURCE -DMGBA_TAG="\"$TAG\"" \
  -I"$WORK/mgba/include" -I"$WORK/mgba/src" -I"$WORK/build/include" \
  -I"$HERE" -I"$WORK/lakesnes/snes" \
  "$HERE/twinpak_core.c" "$HERE/twinpak_snes.c" "$HERE/twinpak_nes.c" "$WORK"/lakesnes/snes/*.c "$LIB" "$NES_LIB" -o "$OUT/twinpak-core.mjs" \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 \
  -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP16,HEAPU32,stringToNewUTF8
ls -la "$OUT"
