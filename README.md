# Evil Dead: Hail to the King — unofficial recompilation

An unofficial native Windows, Linux and Android version of **Evil Dead: Hail to the King** (Dreamcast, 2000), made by
*static recompilation*: the game's own SH-4 program is translated to C ahead of time and runs on
a reimplementation of the Dreamcast's graphics, sound and controller hardware.

**No game data is included.** You build the game on your own computer from your own disc image,
and it reads everything (models, sound, movies) from that disc while it runs.

Current version: **v0.18.0** — see [CHANGELOG.md](CHANGELOG.md).

## Quick start

Use your own USA Dreamcast disc in Redump-style CUE/BIN format. Keep the track files alongside the CUE. Back up existing saves before updating.

| Platform | Build | Start |
|---|---|---|
| Windows | Run `build.bat` and select the CUE | Open `pc-build/launcher.bat` |
| Linux | Run `./build.sh "/path/to/game.cue"` | Open `pc-build-linux/launcher.sh` |
| Android ARM64 | Run `build-android.bat` on Windows | Install `android-build/hail-to-the-king.apk` and follow the [disc setup guide](games/hail-to-the-king/dist/README-android.txt) |

Version 0.18 adds Android touch controls and a layout editor. The optional save-anywhere feature skips its patch if a required read fails. Testing continues on saved touch layouts and the forest Stay Dead setting. Keep your disc image and locally generated game builds private.

## What you get

- The full game running natively, at your monitor's resolution, in a window or fullscreen
- Keyboard (every key can be rebound) and modern controllers
- Button prompts for Dreamcast, Xbox, PlayStation or Switch controllers
- Memory-card saves as **save slots** (no VMU or block talk): up to **six slots of eight saves each** (two to start with; Options > Game > Save slots)
- A **launcher** with Extras:
  - **Documents**: all 17 notes, journals and Necronomicon pages
  - **Cutscenes**: all 56 of the game's movies, with sound
  - **Rooms**: the pre-rendered backgrounds of 62 areas and menus, one camera at a time
  - **Models**: 35 characters and creatures with their animations, read straight from the disc's data files
- **F8 model capture**: saves the 3D models on screen as OBJ + textures
- An HD font, drawn while the game runs from Courier Prime (no game art is stored), and the start-up legal screen redrawn in high resolution with the port's credit line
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

The game boots, plays, saves and loads. The touch controls (new in 0.18.0) have not been tried
on a phone yet. The full list is in [How the release works](HOW-THE-RELEASE-WORKS.md#what-works-in-this-version).

## Legal

This is a fan project, not affiliated with or endorsed by THQ, Heavy Iron Studios or the owners
of *Evil Dead*. *Evil Dead* and its related characters are trademarks of their respective
owners; *Evil Dead: Hail to the King* © 2000 THQ Inc. The repository contains only original
code and tools; you need your own legally obtained copy of the game. Please don't share builds:
a build contains code translated from the game.

The project's own code is © 2026 Killers' Heaven and licensed under the
[GNU General Public License v3](LICENSE). Third-party components are listed in
[THIRD_PARTY.md](THIRD_PARTY.md).
