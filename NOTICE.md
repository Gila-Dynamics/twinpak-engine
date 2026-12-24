# Twinpak engine: licences and source

`src/app/engine/core/twinpak-core.wasm` is built by `engine/build.sh` from:

| Part | Licence | Source |
| --- | --- | --- |
| mGBA 0.10.5, unmodified | Mozilla Public License 2.0 | https://github.com/mgba-emu/mgba (tag `0.10.5`) |
| blip_buf (inside mGBA) | GNU LGPL 2.1 or later | `src/third-party/blip_buf` in mGBA |
| inih (inside mGBA) | BSD 3-Clause | `src/third-party/inih` in mGBA |
| LakeSnes (dinkc64 fork, commit `048a0d7`), with `patches/lakesnes.patch` | MIT (© 2021-2023 angelo_wf and contributors; Cx4 © 2023 dink) | https://github.com/dinkc64/LakeSnes |
| tetanes-core (commit `5c86762`), with `patches/tetanes-emscripten.patch` | MIT or Apache 2.0, at our choice: MIT (© Luke Petherbridge and contributors) | https://github.com/lukexor/tetanes |
| Rust crates tetanes-core depends on (see `nes/Cargo.lock`) | MIT, Apache 2.0, MPL 2.0, 0BSD, Zlib, Unicode 3.0 (no GPL; checked with `cargo metadata`) | crates.io |
| `engine/twinpak_*.c`, `engine/twinpak.h`, `engine/nes/`, `engine/build.sh` | Mozilla Public License 2.0 | this folder |

What the licences ask of a shipped app, and how Twinpak meets it:

- **MPL 2.0 (mGBA):** keep the notices and tell users where the source of the MPL-covered files is. mGBA is used unmodified, so the source is the upstream tag. If a file inside mGBA is ever changed, that changed file must be published.
- **LGPL 2.1 (blip_buf):** users must be able to get the library's source and rebuild the work that contains it. The whole WebAssembly module is rebuilt from public source with `engine/build.sh`, and this folder is published for that purpose.
- **MIT (LakeSnes, tetanes-core):** keep the copyright and permission notice; the app shows them in Settings › Open-source licences. The patches are small: LakeSnes keeps per-game state out of shared variables (so two games can run at once) and can skip drawing a frame; tetanes-core uses the standard library's clock and files when built with Emscripten.
- **Checked and refused** (20 Dec 2026): QuickNES (its repository is GPL 2), snes9x, Genesis Plus GX and PicoDrive (non-commercial), bsnes, higan, Mesen, jgenesis, Gearsystem, Geargrafx (GPL 3), clownmdemu (AGPL).
- The app's screens, skins and artwork are Twinpak's own and are not covered by these licences.

**Published:** this folder is public at https://github.com/Gila-Dynamics/twinpak-engine (the address shown in Settings › Open-source licences). After every engine change that ships, commit and run `bash engine/publish.sh` so the two stay in step.

To rebuild (macOS): `brew install emscripten cmake rustup`, `rustup default stable`, `rustup target add wasm32-unknown-emscripten`, then `npm run engine`.
