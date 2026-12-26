# Evil Dead: Hail to the King — unofficial recompilation

An unofficial native Windows, Linux and Android version of **Evil Dead: Hail to the King** (Dreamcast, 2000), made by
*static recompilation*: the game's own SH-4 program is translated to C ahead of time and runs on
a reimplementation of the Dreamcast's graphics, sound and controller hardware.

**No game data is included.** You build the game on your own computer from your own disc image,
and it reads everything (models, sound, movies) from that disc while it runs.

**Private release candidate: 0.18.2-rc1.** This candidate is not a public release until explicitly approved. The restored HD legal layout is generated from licensed type at runtime, with the original disc as input. The exact original title/menu picture is enhanced at runtime from that disc; no old game-art PNG is distributed. Earlier Windows and Linux builds were exercised and the one-click in-game overlay was confirmed on Retroid Nova. The full settings menu received positive feedback, but individual in-game setting effects and Reset Game still need gameplay validation.

Official builds must leave `KH_DEVELOPER_TESTS=OFF` (the CMake default). Internal no-window tests may use `DC_HIDDEN`; only a separately compiled developer test build can suppress the splash in that genuinely hidden mode or use internal code generation overrides. These are not player options. The supported USA executable size and CRC32 are checked as a compatibility gate, not an authenticity guarantee. Keep the reviewed offset-only recipe pinned when building.

## Quick start

Use your own USA Dreamcast disc in Redump-style CUE/BIN format. Keep the track files alongside the CUE. Back up existing saves before updating.

| Platform | Build | Start |
|---|---|---|
| Windows | Run `build.bat` and select the CUE | Open `pc-build/launcher.bat` |
| Linux | Run `./build-linux-oneclick.sh` (disc-free), or `./build.sh "/path/to/game.cue"` (AOT) | Open `oneclick-build-linux/run.sh` or `pc-build-linux/launcher.sh` |
| Android ARM64 | Run `build-android.bat` on Windows | Install `android-build/hail-to-the-king.apk` and follow the [disc setup guide](games/hail-to-the-king/dist/README-android.txt) |

### Android one-click review

1. Install the self-building APK and open **Hail to the King (one-click review)**, not the separate regular app.
2. Keep your own USA Dreamcast CUE and every referenced BIN track together. Either permit the app to find them in your device's existing ROMs folder, or copy the set to **Android/data/com.killersheaven.hailtotheking.oneclick/files/** (a disc subfolder is fine).
3. Open the app, wait for the required program to be prepared from your disc, and select **Play**. A 64-bit device running Android 7 or newer is required; Android 12+ recommended. Back up the app's save files and settings before updating. Use the existing signing identity; do not uninstall to bypass a signature mismatch.

The project currently supports the USA Dreamcast release only; PAL, Japanese and other disc revisions are not supported by this preview. BIOS functions are handled by the runtime; a separate BIOS file is not required. Keep your disc image and locally generated game builds private. The self-building program can be built without a disc, but needs your own game files at launch.

## In-game settings and Reset Game

Press **L + R + Start** using the physical controller or the on-screen buttons to open the pause overlay. Use the D-pad to move through rows, left/right to change values, A to select, L/R to change pages and B/Back to resume or cancel. Touch users can tap a row or the page and Resume buttons; tapping the row's left edge steps backward. A fresh physical L + R + Start chord closes the overlay after the opening chord has been released.

**Warning:** newly exposed options have not been fully tested during gameplay. Changes marked **[NEXT]** are saved for the next launch and do not change the running game. Risky options require explicit confirmation; keep a normal save.

| Page | Settings |
|---|---|
| Display | Fullscreen/window/monitor (PC only; next launch), internal resolution and aspect ratio |
| Display detail | Filtering, HD artwork, menu sharpening (next launch) |
| Controls | Button prompts (next launch), touch controls, touch layout, keyboard bindings and keyboard reset |
| Game / audio | Save slots 2/6, Stay Dead, sound worker (next launch), Reset Game |
| Cheats | Immortality, unlimited ammo/fuel, Damascene blade (next launch) |
| Save anywhere | Tape or free, mutually exclusive (next launch; experimental, loads at room entrance) |

Save slots 3–6 remain stored if you choose two slots; reducing the active slot count never deletes them. The original legal notices and Killers' Heaven credit are retained. The in-game legal screen includes the fixed red Killers' Heaven credit, independently generated in the previous EB Garamond style; the player's original legal notice is never replaced. If the original blank strip cannot be confirmed, the credit is displayed in a separate footer. This is independent of graphics options.

### Reset Game

Select **Reset Game** in the Game / audio page, then explicitly confirm. **Unsaved progress will be lost. Do not reset while saving.** A recent or in-progress memory-card write blocks the reset: resume the game, wait for saving to finish, then try again.

Reset exits the running game normally and requests a fresh launch. It does **not** clear existing save slots, settings, your imported disc, or app data. Windows/Linux attempt to relaunch with the existing inputs; on Android an internal restart screen waits for the previous game process to finish before it opens a fresh one-click or regular instance. If automatic restart cannot complete, reopen the same app manually. You may land at the launcher and need to select Play. Restart behavior is experimental and has not yet been tested in actual gameplay.

## What you get

- Native rendering at your monitor's resolution, in a window or fullscreen
- Keyboard (every key can be rebound) and modern controllers
- Button prompts for Dreamcast, Xbox, PlayStation or Switch controllers
- Memory-card saves as **save slots** (no VMU or block talk): up to **six slots of eight saves each** (two to start with; Options > Game > Save slots)
- A **launcher** with Extras:
  - **Documents**: all 17 notes, journals and Necronomicon pages
  - **Cutscenes**: all 56 of the game's movies, with sound
  - **Rooms**: the pre-rendered backgrounds of 62 areas and menus, one camera at a time
  - **Models**: 35 characters and creatures with their animations, read straight from the disc's data files
- **F8 model capture**: saves the 3D models on screen as OBJ + textures
- An HD font drawn at runtime from Courier Prime, the original legal notice from the player's own disc, and fixed Killers' Heaven attribution on the launcher, startup splash and game window
- Optional testing cheats (immortality, unlimited ammo and fuel, Damascene blade), and two **save anywhere** cheats, with a Save Tape or free (use at your own risk)
- Optional **Stay Dead**: the endless enemy waves in the woods stop after a few enemies

## What you need

- Your own copy of the game as a **Redump-style `.cue` + `.bin` set** (USA release)
- Windows 10 or 11 (64-bit), Linux, or a 64-bit Android device with touch controls or a controller
- About 1.5 GB of free space for the build tools and the build, and 15–30 minutes the first time

New here? [How the release works](HOW-THE-RELEASE-WORKS.md) explains what you download, what the build does and what works so far.

## Building on Windows

1. Download this project (green **Code** button → *Download ZIP*, or from the [latest release](../../releases/latest)) and unzip it.
2. Double-click **`build.bat`**. It looks for your disc's `.cue` next to the project and asks you to pick it if it can't find it.
3. The first run downloads the build tools into a `.tools` folder (llvm-mingw, CMake, Ninja, an embedded Python and SDL2 — about 400 MB, from their official release pages), reads the program from your disc, translates it to C and compiles it.
4. When it says **Done**, open the new `pc-build` folder and start **`launcher.bat`**.

## One-click program (Windows)

**`build-oneclick.bat`** makes a small program (`oneclick-build/`) that needs no disc to build and
holds no game code. It asks for your disc on its first start, then prepares the game from it at
every start, in a couple of seconds. It is slower than the `build.bat` version, but holds full speed
on an ordinary PC in the scenes tested so far.

## Building on Linux

Install `python3`, `cmake`, `ninja` (or `make`), `clang` or `gcc`, and the SDL2 development package, then:

```sh
./build.sh "/path/to/Evil Dead - Hail to the King (USA).cue"
```

The game ends up in `pc-build-linux/` (start `launcher.sh`).

## Android

Double-click **`build-android.bat`** instead. It does the same steps, then compiles for 64-bit
Android phones and packages an app (`android-build/hail-to-the-king.apk`). The first run also
downloads Java and Google's Android tools (about 3 GB). Install the app on your phone, copy your
disc image into the app's folder from your PC, and play with the on-screen touch controls or a
Bluetooth or USB controller. Step by step: [README-android.txt](games/hail-to-the-king/dist/README-android.txt).

On Linux or macOS, run `./build-android.sh "/path/to/your disc.cue"` instead (needs python3,
cmake, ninja, curl and unzip; it fetches Java 17 and the Android tools into `.tools` itself, or
uses an SDK you point `ANDROID_HOME` at).

**Self-building app:** `build-android-oneclick.bat` (or `./build-android.sh --self-building`)
makes "Hail to the King (one-click)", which needs no disc to build and holds no game code. On
the device it reads your disc and compiles the game itself at every launch, so a new version
never has to be built on a PC. It is experimental: compiling on the device makes it several
times slower than the PC-built app, which is the one to use. The two install side by side.

## How it works

`tools/extract_disc.py` copies the game's program (`1ST_READ.BIN`) out of your disc image.
`tools/recomp.py` finds every function in it and translates each SH-4 instruction to C
(about 6,000 functions). The runtime in `runtime/` supplies everything the Dreamcast hardware
did: the PowerVR2 graphics chip (drawn with OpenGL ES 3 / OpenGL 3.3), the AICA sound chip and
its ARM7 CPU, the Maple controller bus and memory card, the GD-ROM drive (reading your `.cue`
directly) and the BIOS calls. See [TECHNICAL_NOTES.md](games/hail-to-the-king/TECHNICAL_NOTES.md)
for the details and for undocumented findings about the game (data formats, RAM addresses).

## Status and known gaps

Earlier builds booted, played, saved and loaded. The project owner reported Android touch/button controls, the shortcut and Slot 3 save/load working; exact tested APK revision was not recorded. A full cross-platform playthrough of this candidate is not yet established. A previous overlay build was confirmed opening on Nova; the new reset route and individual in-game settings effects remain to be tested. The full list is in [How the release works](HOW-THE-RELEASE-WORKS.md#what-works-in-this-version).

## Legal

This is a fan project, not affiliated with or endorsed by THQ, Heavy Iron Studios or the owners
of *Evil Dead*. *Evil Dead* and its related characters are trademarks of their respective
owners; *Evil Dead: Hail to the King* © 2000 THQ Inc. The repository contains only original
code and tools; you need your own legally obtained copy of the game. Do not share your locally generated disc-derived builds. The self-building program is designed to compile the required code from your own disc at launch; it contains no translated game program.

The project's own code is © 2026 Killers' Heaven and licensed under the
[GNU General Public License v3](LICENSE). Third-party components are listed in
[THIRD_PARTY.md](THIRD_PARTY.md) and [REBUILD-AND-NOTICES.md](REBUILD-AND-NOTICES.md). The one-click program statically includes TinyCC, licensed under the GNU LGPL 2.1 or later; its corresponding source and build instructions are included.
