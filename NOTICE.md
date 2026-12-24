# Twinpak engine: licences and source

`src/app/engine/core/twinpak-core.wasm` is built by `engine/build.sh` from:

| Part | Licence | Source |
| --- | --- | --- |
| mGBA 0.11.0 (commit `d93e444`), unmodified | Mozilla Public License 2.0 | https://github.com/mgba-emu/mgba (tag `0.11.0`) |
| inih (inside mGBA) | BSD 3-Clause | `src/third-party/inih` in mGBA |
| LakeSnes (dinkc64 fork, commit `048a0d7`), with `patches/lakesnes.patch` | MIT (© 2021-2023 angelo_wf and contributors; Cx4 © 2023 dink) | https://github.com/dinkc64/LakeSnes |
| tetanes-core (commit `5c86762`), with `patches/tetanes.patch` and our own `palette.pal` | MIT or Apache 2.0, at our choice: MIT (© Luke Petherbridge and contributors) | https://github.com/lukexor/tetanes |
| Rust crates tetanes-core depends on (see `nes/Cargo.lock`) | MIT, Apache 2.0, MPL 2.0, 0BSD, Zlib, Unicode 3.0 (no GPL; checked with `cargo metadata`) | crates.io |
| `engine/twinpak_*.c`, `engine/twinpak.h`, `engine/nes/`, `engine/build.sh` | Mozilla Public License 2.0 | this folder |

What the licences ask of a shipped app, and how Twinpak meets it:

- **MPL 2.0 (mGBA):** keep the notices and tell users where the source of the MPL-covered files is. mGBA is used unmodified, so the source is the upstream tag. If a file inside mGBA is ever changed, that changed file must be published.
- **No LGPL or GPL code.** mGBA 0.11 no longer contains blip_buf (LGPL), which 0.10 did; this is why the engine moved to 0.11 on 24 Dec 2026.
- **MIT (LakeSnes, tetanes-core):** keep the copyright and permission notice; the app shows them in Settings › Terms and licences. The patches are small: LakeSnes keeps per-game state out of shared variables (so two games can run at once) and can skip drawing a frame; tetanes-core uses the standard library's clock and files when built with Emscripten.
- **Left out on purpose (legal audit, 24 Dec 2026):**
  - LakeSnes carries the 16-bit console's 64-byte sound start-up program in encoded form. Twinpak's patch replaces the whole sound-unit file with one that starts the sound unit with our own routine written to the published upload protocol, so no console maker's code is in the build. `build.sh` deletes the upstream file before patching, so the patch does not quote it.
  - tetanes-core's mapper 176 is described upstream as ported from Mesen2 (GPL 3). The patch deletes it.
  - tetanes-core's NTSC filter table is a translation of code published without a licence. The patch removes the generator and the table (Twinpak never used that filter).
  - tetanes-core's palette file has no stated origin. `make_palette.py` makes our own from the published signal levels; `build.sh` copies it in.
  - tetanes-core's game table (`game_db.dat`) holds checksums and cartridge hardware numbers only, no titles.
- **Checked and refused** (20 Dec 2026): QuickNES (its repository is GPL 2), snes9x, Genesis Plus GX and PicoDrive (non-commercial), bsnes, higan, Mesen, jgenesis, Gearsystem, Geargrafx (GPL 3), clownmdemu (AGPL).
- The app's screens, skins and artwork are Twinpak's own and are not covered by these licences.

**Published:** this folder is public at https://github.com/Gila-Dynamics/twinpak-engine (the address shown in Settings › Terms and licences). After every engine change that ships, commit and run `bash engine/publish.sh` so the two stay in step.

To rebuild (macOS): `brew install emscripten cmake rustup`, `rustup default stable`, `rustup target add wasm32-unknown-emscripten`, then `npm run engine`.

The build removes the build machine's folder names from the result. Tool versions used for the shipped file: Emscripten 7.0.5, rustc 1.100.1, cmake version 4.5.2. SHA-256 of the shipped `twinpak-core.wasm`: `ed41db16c4bfe7dd08fe1582c612e3dbae6119a5e4995fc8c7e9e0d9c6fe80ca`.
