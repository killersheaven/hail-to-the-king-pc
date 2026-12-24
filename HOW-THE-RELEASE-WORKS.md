# How the release works

This page explains what you download, what `build.bat` does with your disc, and what ends up on
your computer. The short version: **the download contains no part of the game. Your computer
builds the game from your own disc, and the result stays with you.**

## Why there's no ready-made .exe

A recompilation turns the game's own program into C code and compiles that into a Windows
program. Code made that way still belongs to the game's publisher, so it can't be shared. What
can be shared is everything around it: the recompiler that does the translating, and the runtime
that plays the part of the Dreamcast hardware. So the release is a kit, and the last step,
turning your copy of the game into a PC program, happens on your machine.

The one-click program (`build-oneclick.bat`) is the exception that keeps to the rule: it's an .exe,
but it holds only this project's code and a small compiler. It translates and compiles the game
from your disc, in memory, each time it starts.

## What's in the download

| Folder or file | What it is |
|---|---|
| `build.bat`, `build.ps1` | The one-click Windows build (`build.ps1` does the work, `build.bat` starts it) |
| `build.sh` | The same for Linux |
| `games/hail-to-the-king/tools/` | The recompiler (`recomp.py` and friends) and the disc reader |
| `games/hail-to-the-king/runtime/` | The stand-in Dreamcast: graphics, sound, controller, memory card, disc drive, BIOS, plus the game's half of the launcher (`options_ui.c`); the screens are the shared `kh-launcher/` module at the top of the repo |
| `games/hail-to-the-king/notes/` | Names and hints for the recompiler (no game code) |
| `games/hail-to-the-king/textures/` | The redrawn HD legal screen and the button-prompt icons (made by this project, no game art) |
| `games/hail-to-the-king/dist/README.txt` | The player's guide that ends up next to the game |

## What `build.bat` does, step by step

1. **Finds your disc.** It looks for a `.cue` with "Hail to the King" in its name next to the
   project folder, or one level up. If it can't find one, it asks you to pick it.
2. **Gets the build tools, once.** It downloads these from their official release pages into a
   hidden `.tools` folder inside the project (about 400 MB unpacked). Nothing is installed on
   your system, and deleting the folder removes them.
   - llvm-mingw: the C compiler
   - CMake and Ninja: they run the compile
   - Python: it runs the recompiler
   - SDL2: windows, sound and controllers
3. **Reads the program from your disc.** `extract_disc.py` copies `1ST_READ.BIN` (the game's
   program) out of your disc image into `games/hail-to-the-king/orig/`.
4. **Translates it to C.** `recomp.py` finds the roughly 6,000 functions in the program and
   writes each one out as C in `games/hail-to-the-king/build/gen/`.
5. **Compiles and packages.** The C code and the runtime are compiled into
   `hail-to-the-king.exe`, which goes into a new `pc-build` folder with the files below.

| In `pc-build` | |
|---|---|
| `launcher.bat` | Start here: Play, Options, Extras |
| `play.bat` | Straight into the game |
| `options.bat` | The launcher, opened straight on Options |
| `hail-to-the-king.exe`, `SDL2.dll` | The game |
| `textures/` | HD legal screen and button-prompt icons |
| `README.txt`, `LICENSE.txt` | Player's guide and licence |
| `settings.ini`, `vmu_a1.bin`, `vmu_a2.bin`, `log.txt` | Created when you play: settings, your save slots (one file per slot, made on its first save), a log for bug reports |

The first build takes 15–30 minutes, mostly compiling. Running `build.bat` again later
reuses the tools.

## The Android app

`build-android.bat` (Windows) or `build-android.sh` (Linux, macOS) runs the same first four steps, then:

1. downloads Java (Temurin 17), SDL2's source and Google's Android command-line tools, which
   fetch the Android platform library, build tools and the NDK (about 3 GB in all, once, into `.tools`);
2. compiles the game and SDL2 for 64-bit ARM, so they match the PC build bit for bit;
3. packages them with a small Java start-up class into `android-build/hail-to-the-king.apk`,
   signed with a key made on your PC (kept in `.tools`, so updates install over the old app).

On the phone, the app looks for your disc in its own folder
(`Android/data/com.killersheaven.hailtotheking/files`), which you fill from a PC over USB.
With "All files access" allowed (asked once, on the first start) it also finds the disc in a
ROMs folder or on an SD card. Saves, settings and `log.txt` live in the app's folder.
Details: `games/hail-to-the-king/dist/README-android.txt`.

`build-android-oneclick.bat` (Windows) or `build-android.sh --self-building` makes the
**self-building app** instead: it skips the disc steps and compiles the engine with the
one-click compiler built in (TinyCC), so the app holds no game code. On the device it
translates and compiles the program from your disc at every launch (a few seconds, while the
launcher is open), as the PC one-click build does. It has its own app id
(`com.killersheaven.hailtotheking.oneclick`), so it installs next to the PC-built app.

## While you play

The game still reads your disc image while it runs: models, sounds, music, movies and text all
come from it, just as on a Dreamcast. The `.bat` files hold the path to your `.cue`. If you move
the disc image, run `build.bat` again (or edit the path in the `.bat` files).

## Keeping things private

- Nothing is uploaded anywhere. The only network use is downloading the build tools in step 2.
- Please don't share your `pc-build` folder or the files in `orig/` and `build/`. They contain
  the game's code, translated or not.

## Updating to a new version

Download the new release, unzip it over the old project folder (or into a new folder), and run
`build.bat`. Copy `settings.ini` and your `vmu_a*.bin` saves from the old `pc-build` if you
used a new folder.

## What works in this version

| Feature | State |
|---|---|
| The game: playing, saving and loading (save slots 1–6) | Works |
| Display options: fullscreen, monitor, window size, render resolution, aspect | Works |
| Texture filtering, menu sharpening | Works |
| Keyboard controls (rebind in Options) and game controllers | Works |
| Button prompts for Dreamcast / Xbox / PlayStation / Switch | Works |
| Testing cheats | Works |
| Save anywhere cheats, with a Save Tape or free (off by default, at your own risk) | Works; new in 0.18.0, saved and loaded back on PC |
| Stay Dead: no endless enemy waves (off by default, `stay_dead` in `settings.ini`) | Works; new in 0.18.0, checked against the game's scripts, not yet played through |
| Documents viewer | Works |
| F8 model capture, F12 screenshots | Works |
| HD art: HD font and legal screen | Works (the title screen keeps its original art) |
| Cutscene viewer (all 56 movies) | Works |
| Room viewer (62 banks of pre-rendered backgrounds) | Works |
| Model viewer (35 characters, with animations) | Works |
| One-click Windows program (`build-oneclick.bat`) | Works; new, tested on one PC |
| Android app (`build-android.bat` / `build-android.sh`, controller only) | Works (tested on a Retroid Pocket NOVA handheld) |
| Self-building Android app (`build-android-oneclick.bat`) | Experimental: runs, but several times slower than the PC-built app |
| Save slots 7–8 | Won't work: the game never checks the fourth controller port |
| Sound chip on its own CPU core (`sound_thread` in `settings.ini`) | Works, on by default |
| Sound reverb (the chip's effect processor) | Emulated; the game hasn't used it in the areas tested so far |
| Touch controls (Android, PC touch screens): d-pad, A B X Y, L / R, Start, and a layout editor | New in 0.18.0; PC touch regression passed, and the project owner reported positive Android touch/button testing. Device layout persistence and broader coverage remain to be verified. |

The options window shows the same thing: hover over an option or an Extras item and its status
appears under the description, and unfinished ones carry a **PARTIAL** or **NOT YET** tag.
