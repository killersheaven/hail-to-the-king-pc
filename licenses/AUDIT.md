# Distribution notice audit — Windows / Android one-click preview

Reviewed the v0.18.1-v2-reset-review Windows x64 ZIP and ARM64 APK, not any player-generated build.

| Shipped component | License/notice source | Previous Windows / Android attachment |
|---|---|---|
| Application (project-owned) | GPLv3 | present / present |
| SDL2 2.30.9 (SDL2.dll / libSDL2.so and Android SDL Java glue in classes.dex) | zlib, tagged upstream LICENSE.txt | present / present |
| TinyCC (statically compiled into application for one-click) | LGPL 2.1 or later, vendored COPYING and exact UPSTREAM.txt | present / present; exact source and relinking instructions accompany release |
| stb_image and stb_truetype | MIT option, exact source notice | present / present |
| pl_mpeg | MIT, author Dominic Szablewski, exact header identifies SPDX | full permission terms absent / absent; supplied here, exact upstream full copyright notice still unverified |
| Courier Prime font embedded in runtime | SIL OFL 1.1 | present / present |
| EB Garamond variable-derived credit mask, Android title icon | SIL OFL 1.1 | present / present; provenance supplied |
| DejaVu Sans/Bold procedural prompt and splash glyphs | Bitstream Vera / DejaVu notices | missing / missing |
| Khronos EGL/GLES header definitions | Apache 2.0 / MIT per exact header; Khrplatform MIT-style full text | missing / missing supplemental notice |
| Windows compiler/runtime (LLVM-MinGW 20241217, MinGW-w64 CRT/imports, winpthreads potentially linked statically) | Apache 2.0 with LLVM exceptions, MinGW-w64 COPYING and winpthreads COPYING | missing / n/a |
| Android NDK 30.0.16248370 native build/link components (Clang runtime/CRT, headers and applicable static components) | NDK vendor NOTICE, NOTICE.toolchain, LLVM NOTICE (multiple licenses) | n/a / missing |

Inspection of existing Windows PE import tables found SDL2.dll and Windows system/UCRT APIs; SDL2.dll itself imports system DLLs. Existing ARM64 ELF dynamic dependencies are SDL2, system GLES/Android/log/C/math/dl libraries for libmain; libSDL2 additionally uses system GLES and OpenSLES libraries. Neither archive contains separate compiler runtime DLLs or libc++_shared.so. System DLLs and Android platform libraries are not redistributed; the broad compiler/NDK notices cover potential statically linked portions, but cannot replace exact per-object link-map provenance. CMake, Ninja, Python, JDK, Android SDK and packaging tools are build dependencies, not shipped executables. The release source includes font and Khronos headers, with applicable source licenses; the original game/disc and generated guest program are deliberately excluded.

## Provenance
- SDL2 official tagged license: https://github.com/libsdl-org/SDL/blob/release-2.30.9/LICENSE.txt (verbatim from installed pinned source).
- DejaVu official tagged license https://github.com/dejavu-fonts/dejavu-fonts/blob/version_2_37/LICENSE — source blob df52c1709bea171104d41bf084313ea434858423; exact earlier installed font version used for rendered glyphs is not independently established.
- LLVM-MinGW official release 20241217 LICENSE.TXT from installed package, default MinGW source pin from https://github.com/mstorsjo/llvm-mingw/blob/20241217/build-mingw-w64.sh: d2ee971046e625c35e8818ac1634b00384342249. MinGW COPYING and winpthreads COPYING from that exact upstream pin. Broad coverage, actual linked-object inventory still to be confirmed.
- Android NDK r30 vendor-supplied top-level NOTICE/NOTICE.toolchain and toolchain LLVM NOTICE from identified installation; retained verbatim as text. Official distribution information https://developer.android.com/ndk/downloads.
- Khronos license header text from exact vendored files; Apache 2.0 terms extracted from full installed LLVM license, MIT permission terms from canonical SPDX text (https://github.com/spdx/license-list-data/blob/main/text/MIT.txt) with existing copyright lines retained.
- PL_MPEG exact upstream header Git blob b42f53f89f868a697435ab1e15742f370819ffbc at https://github.com/phoboslab/pl_mpeg/blob/master/pl_mpeg.h gives author attribution and MIT SPDX, but upstream LICENSE paths unavailable at previous audit; no year or full copyright wording invented. See common/PL-MPEG-NOTICE.txt. This is a supplement, not legal clearance.

## Packaging
Windows build.ps1 already copies either dist/README-oneclick.txt or dist/README.txt verbatim into README.txt. The notice appendix embeds the exact supplemental texts in both so the Windows path works without changing signing-related scripts. One-click additionally copies TinyCC COPYING. Android apk_add.py adds common and Android-specific notices plus project license, TinyCC COPYING/pin and corresponding-source guide under assets/licenses/ in the unsigned APK before zipalign/signing. Existing root assets stay intact. No signing scripts, credentials, public tags or previous immutable release binaries changed.

Before future publication verify exact corresponding source, modified relinking on target platforms, full upstream PL_MPEG copyright notice, compiler-runtime link provenance and final package inventory. No legal clearance or gameplay claim.
