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
| Khronos EGL / OpenGL ES headers | `games/hail-to-the-king/third_party/khronos/` | Apache 2.0 / MIT (see file headers) |

The app icon (`games/hail-to-the-king/assets/`, `android/res/mipmap-*/`, `runtime/icon_png.h`) is
cropped from the game's original magazine advertisement, with the title painted out. That artwork
belongs to its owners and isn't covered by this project's license.

Downloaded by the build scripts, not stored here: SDL2 (zlib license), llvm-mingw (Apache 2.0
with LLVM exception and others), CMake (BSD 3-clause), Ninja (Apache 2.0), Python (PSF license).
SDL2.dll is copied next to the game.

Cheat addresses come from the published Dreamcast CodeBreaker codes for the game.
