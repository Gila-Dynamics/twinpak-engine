# Twinpak engine

The source of the WebAssembly game engine inside the Twinpak app by Gila Dynamics, LLC, published so
that anyone can see, rebuild and replace it, as the licences of its parts ask.

It contains no games, no console start-up (BIOS) code and no artwork, and no GPL or LGPL code. `NOTICE.md` lists what was deliberately left out of the upstream projects and why.

| Part | Licence |
| --- | --- |
| The files in this repository (glue code, build script, Rust wrapper) | Mozilla Public License 2.0 (`LICENSES/MPL-2.0.txt`) |
| `patches/` | Under the licence of the project each patch applies to (MIT); the new sound start-up routine in `lakesnes.patch` is ours, offered under MIT too |
| `palette.pal`, `make_palette.py` | Mozilla Public License 2.0 |
| mGBA, LakeSnes, tetanes-core (fetched by `build.sh`, not stored here) | See `NOTICE.md` and `LICENSES/` |

## Build

macOS: `brew install emscripten cmake rustup`, `rustup default stable`,
`rustup target add wasm32-unknown-emscripten`, then

```
TWINPAK_ENGINE_OUT=./out bash build.sh
```

The result is `out/twinpak-core.mjs` and `out/twinpak-core.wasm`, the two files the app loads.
`build.sh` pins the exact upstream versions the shipped app was built from.

Twinpak is an independent app. It is not affiliated with, endorsed by or sponsored by any console
maker or game publisher.
