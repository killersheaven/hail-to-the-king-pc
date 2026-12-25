# Third-party components

| Component | Where | License |
|---|---|---|
| pl_mpeg (Dominic Szablewski) | `games/hail-to-the-king/runtime/third_party/pl_mpeg.h` | MIT |
| stb_image, stb_truetype (Sean Barrett) | `games/hail-to-the-king/runtime/third_party/`, `kh-launcher/third_party/` | MIT / public domain |
| Courier Prime (Alan Dague-Greene) | embedded in `runtime/third_party/courierprime_ttf.h` and `kh-launcher/third_party/courierprime_ttf.h`, `tools/fontpack/` | SIL Open Font License 1.1 (`tools/fontpack/OFL.txt`) |
| EB Garamond (Georg Duffner, Octavio Pardo) | `tools/fontpack/EBGaramond.ttf` | SIL Open Font License 1.1 (`tools/fontpack/EBGaramond-OFL.txt`) |
| DejaVu Sans Bold (letters in the button-prompt icons, `tools/fontpack/prompticons.py`) | rendered into `textures/prompts/*/icons.png` | Bitstream Vera / DejaVu font license |
| DejaVu Sans, DejaVu Sans Bold (text on the Killers' Heaven splash, `tools/make_splash.py`) | rendered into `runtime/splash_png.h` | Bitstream Vera / DejaVu font license |
| TinyCC (Fabrice Bellard and contributors), the one-click build's built-in compiler | `games/hail-to-the-king/third_party/tinycc/` (upstream commit in `UPSTREAM.txt`) | LGPL 2.1 or later (`third_party/tinycc/COPYING`) |
| yuv2rgb (Adrien Descamps), hidapi (Signal 11 Software), fdlibm (Sun Microsystems) | inside SDL2.dll / libSDL2.so | BSD 3-clause, BSD, Sun notice (`licenses/common/SDL2-2.30.9-bundled-notices.txt`) |
| Khronos EGL / OpenGL ES headers | `games/hail-to-the-king/third_party/khronos/` | Apache 2.0 / MIT (see file headers) |

Historical releases included an advertisement-derived icon and a redrawn legal texture.
The v0.18.1 candidate excludes those assets, uses an Android typographic launcher icon generated from the existing Killers' Heaven wordmark, plain-text game name and bundled EB Garamond variable (OFL 1.1; other platforms retain their standard icon), and
preserves the original legal notice from the player's own disc. The independently generated EB Garamond red credit is applied only to a verified blank region of the recognized legal texture, or a separate non-overlapping footer if the region is not safe. The original legal notice is not redrawn or bundled. The Killers' Heaven startup splash and fixed attribution remain.

Downloaded by the build scripts, not stored here: SDL2 (zlib license), llvm-mingw (Apache 2.0
with LLVM exception and others), CMake (BSD 3-clause), Ninja (Apache 2.0), Python (PSF license).
SDL2.dll is copied next to the game on Windows. Android packages libSDL2.so. See [REBUILD-AND-NOTICES.md](REBUILD-AND-NOTICES.md) for the disc-free corresponding-source and relinking instructions, TinyCC LGPL notice, and outstanding redistribution verification.

Cheat addresses come from the published Dreamcast CodeBreaker codes for the game.

## Packaged distribution notices
See [licenses/AUDIT.md](licenses/AUDIT.md) for the Windows/Android component inventory, provenance, missing notices corrected by this change and remaining exact upstream verification. Windows README.txt contains the notice appendix; Android packages include assets/licenses/ before signing.
