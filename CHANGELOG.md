# Changelog

## v0.18.2-rc2 — private release candidate (2026-12-26)

- Everything in rc1, plus: the HD font sheet is kept once it is drawn, which removes pauses of about 0.2 seconds when the game loaded its font again.
- Android versionCode 21, so it installs over rc1. Candidate only; no publication or tag.

## v0.18.2-rc1 — private release candidate (2026-12-26)

- Based on the tested Windows runtime checkpoint with frame selection, sound thread fairness, Android batching, speed diagnostics and EGL-surface pacing corrections. Final gameplay and device checks remain required.
- Restore the earlier redrawn legal notice layout using independent EB Garamond text glyph masks on the exact recognized disc texture, not a shipped game-art image. Retain the original notice with permanent credit when HD is off. The static USA title-screen artwork is enhanced from the disc using the existing edge-directed upscaler (2x, or 4x at higher desktop render size); no pre-rendered game-art replacement is shipped. Credit: RECOMPILED BY KILLERS' HEAVEN, 2026.
- Keep the runtime HD font, Stay Dead, cheats, render resolution and overlay behavior. Add a disc-free Linux one-click build/package script, fresh offline Windows and Android build directories, and matching third-party notices and source/relink guide.
- VersionCode 20 for Android upgrade compatibility with the established signer. Candidate only; no publication or tag.


## v0.18.1 - release candidate (unpublished)

- Replace embedded overlay literal rows with a verified offset-only recipe reading the supported player-supplied USA executable. Reject malformed, missing or incompatible recipes; CRC32 is a compatibility check, not authentication.
- Preserve original disc legal notices, omit uncertain advertisement-derived icon and replacement legal texture from current source and packages.
- Keep fixed Killers' Heaven attribution on the launcher, visible startup splash and game window; official builds disable internal developer overrides.
- Reconcile source and package notices, Android versionCode 19, and release documentation. Earlier owner touch and Slot 3 reports do not establish full validation of this candidate.

## 2026-12-24 - 0.18 release checks
- Android touch/button controls and Slot 3 save/load reported working by the project owner; exact tested APK revision not recorded.
- Optional save-anywhere patch now skips on a failed context sector re-read instead of overwriting valid RAM. Synthetic read-failure test, source syntax check and offline touch unit regression passed.
- Forest Stay Dead and wider device testing remain open. A new in-game options overlay shortcut is not included in this source revision.


Version numbers: `0.<build>.<fix>` until the game runs stably on Windows, Linux and Android
and is fully polished, which will be 1.0.0. The test builds before the first public release
were numbered 1–14, so the first release is 0.14.0.

## v0.18.0 - prior source-only prerelease

- **Six save slots, now in the launcher**: Options > Game > Save slots switches between 2 (default) and 6.
  Each holds eight saves, so up to 48. It used to need a line in `settings.ini`.
- New in Extras: **Rooms**, the game's pre-rendered backgrounds, one camera at a time. They come
  from the disc's 62 `.AVI` files (Duck TrueMotion 2X), which earlier notes listed as movies that
  didn't play. They aren't movies, so Cutscenes was already complete with its 56.
- Models play their animations: Tab, or LB / RB on a controller, picks one.
- New `build-oneclick.bat`: a Windows program with no game code inside that prepares the game
  from your own disc each time it starts.
- `build.bat` no longer updates a folder that is a git checkout, which could overwrite commits
  that weren't on GitHub yet.
- The log now says when a run ended because its window was closed or Escape was pressed.
- L and R on controllers with on/off triggers: LB / RB, and on Android L2 / R2 sent as buttons
  (handhelds such as the NOVA with analog triggers turned off), now count as fully pressed L / R.
  Analog triggers work as before.
- **Touch controls** (Android, and touch screens on PC): a see-through Dreamcast pad over the
  picture, laid out like the real controller and mostly in the black bars beside the 4:3 image:
  analog stick upper left, d-pad below it (a finger that lands on either keeps it until lifted),
  A B X Y on the right in Dreamcast colours, the L and R triggers, and Start. `touch_controls` in `settings.ini`, or Options > Controls: auto (default: shown
  when you touch the screen, hidden when you use a controller or the keyboard; on Android it
  starts shown if no controller is connected), on or off. Tested on PC with simulated touches
  and a self-test (`tests/touch_test.c`); not yet tried on a phone.
- **Touch layout editor**: Options > Controls > Touch layout. Drag a control to move it, tap it to make it
  smaller or bigger, and set how clear they all are; Reset brings the standard layout back. It works with a
  mouse too. Only what you changed is written to `settings.ini` (`touch_a = right 0.2250 bottom 0.2950 1.2`,
  `touch_opacity = 0.7`). The standard buttons are also about a third bigger and further apart, and a finger
  between two buttons presses only the nearer one.
- Android: the launcher and the game stay sideways when the phone is held upright, and the launcher
  fills the screen.
- **Stay Dead** (Options > Game, or `stay_dead = on` in `settings.ini`), off by default. On the forest
  paths the original game sends enemies for as long as you stay, on some paths every 5 seconds. With Stay
  Dead on, those endless waves stop after a few enemies (4 on most paths), and they stay gone when you come
  back. The same goes for the cabin yard, a cellar and the castle courtyard, the only other rooms with
  endless waves. Boss fights, item drops and all other enemies don't change
  ([issue 8](https://github.com/killersheaven/hail-to-the-king-pc/issues/8)). Checked against the
  game's own scripts; not yet played through.
- **Save anywhere**, two new cheats (Options > Cheats), both off by default. The inventory's SAVE button works
  wherever you are, not only at a chest. *Tape* (`cheat_save_anywhere_tape`) needs a Save Tape on you and uses
  it up, as a normal save does; *free* (`cheat_save_anywhere_free`) needs no tape and takes none. **Use at your
  own risk:** the game was never made to be saved mid-fight or mid-scene, so keep a normal save too. A save
  keeps the room and the way you came in, so loading puts you at that entrance. In a room the game has no
  save name for, the save is listed as "Saved anywhere". With both off, saving is exactly as it was.
- Our credit line now reads "RECOMPILED BY KILLERS' HEAVEN, 2026" on the start-up splash and at the
  bottom of the legal screen, the standard line for Killers' Heaven releases. The original notices on the
  legal screen are unchanged.
- Technical notes: the format of the game's room scripts (`.JDC`) and how its enemy waves work.
- Test switches: `DC_RESPAWN=limited|original` overrides Stay Dead, `DC_SAVE_ANYWHERE=0|1|2` (off, tape, free), `DC_HIDDEN=1` runs with no
  window on screen, `DC_WINSHOT=N` saves the picture every Nth frame (`winshot_<field>.png`),
  `DC_TOUCH=on|off|auto` and `DC_TOUCH_SIM=x,y` (one finger held at that spot) for the touch
  controls, `DC_LAYOUT_SHOT=<png>` saves the layout editor's picture and leaves it.

## v0.17.0 — pre-release (2026-12-06)

Hail to the King now runs on Windows, Linux and Android (tested on a Retroid Pocket NOVA
handheld). 1.0 is kept for a fully polished release. Known gaps are unchanged: the AVI movies, model animations in the
viewer, and touch controls on Android.

- Faster on handhelds and phones: the emulated sound chip (its ARM7 CPU, timers, voices and
  effect DSP) now runs on a CPU core of its own instead of sharing the game's. Both sides meet
  under one lock taken per sound sample, the audio buffer between them is lock-free, and the
  sound side stands still whenever the game's loop does (app in the background, long loads).
  `sound_thread = off` in `settings.ini` (or `DC_SOUND_THREAD=0`) goes back to one core.
  Deterministic test runs (`DC_VCLOCK`) and the headless build keep the old stepping.
- Android: the PC-built app (`build-android.bat` / `build-android.sh`) is the one to use. The
  self-building app still builds but is experimental, as compiling on the device makes it
  several times slower.

- `build.bat` can keep a developer's copy up to date: in a folder with a file named
  `.sync-from-github`, each build first downloads the latest code from GitHub. Release
  downloads, which don't have the file, never update on their own.
- Android: the app builds end to end for the first time (tested from the Redump disc). The
  shared launcher didn't compile for Android, because Android's `<limits.h>` already defines
  `LINE_MAX`; kh-launcher 1.1.1 renames its constants (Fistful of Boomstick's copy too).
- New `build-android.sh` builds the Android app on Linux or macOS, like `build-android.bat`.
  It uses Java 17, because build-tools 34's `d8` crashes on classes compiled by Java 21.
- New self-building Android app, "Hail to the King (one-click)": `build-android-oneclick.bat`
  or `build-android.sh --self-building`. It needs no disc to build and holds no game code; on
  the device it translates and compiles the program from your disc at every launch, like the
  PC one-click build. It installs next to the PC-built app.
- Android: the game also finds your disc in a ROMs folder or on an SD card (any `.cue` with
  "Hail to the King" in its name) once you allow "All files access", which the app asks for
  on its first start, in a folder up to six deep (Retroid's `cocoon/roms/dc/<disc folder>`
  is four). If it isn't found, the app names its own folder, where the disc always works.
- Fixed a green line along the bottom of the picture (every version, most visible at higher
  render resolutions). Full-screen pictures are 320x240 images in a 512x256 texture, and
  smoothing read past the picture's last row into the unused, green-decoding part of the
  texture. Picture quads now sample only inside their picture, and the renderer samples pixels
  where the Dreamcast does (pixel corners, not centres), so the picture also reaches the edges.

## v0.16.0 — pre-release (2026-11-22)

- The launcher is now the Evil Dead Collection's shared launcher (`kh-launcher/`, the same
  module as Fistful of Boomstick's), so both games look and work the same. Options are on
  three pages (Display, Controls, Cheats) with a new Defaults button; the button-prompt preview
  sits on the Controls page; Extras keep Documents, Cutscenes and Models. Each game ships its
  own copy of the module, so neither needs the other installed. `options.bat` now opens the
  launcher on its Options screen. Test hooks are `KHL_KEYS` / `KHL_SHOT` (were
  `DC_OPTIONS_KEYS` / `DC_OPTIONS_SHOT`).
- Killers' Heaven splash screen at start-up: about 3 seconds with a fade, skipped by any key,
  button or tap (`DC_NOSPLASH=1` turns it off). It is the same screen as the Evil Dead
  Collection's other ports, made by `tools/make_splash.py` from `assets/killers-heaven-logo.png`
  and embedded in the program, so nothing extra ships.
- Credit lines now read "Unofficial recompilation" (no "PC"), ready for other platforms. The HD
  legal screen in `textures/` is regenerated with the new wording, and our credit line on it is
  red, matching Fistful of Boomstick's legal screen.
- Saving: Save Slots 1 and 2 are the two memory cards (`vmu_a1.bin`, `vmu_a2.bin`), and each
  holds up to eight saves, so sixteen in all. A card's file is made on its first save instead
  of at start-up.
- `save_slots = 6` in `settings.ini` adds Slots 3–6 (cards on emulated controllers B and C,
  `vmu_b1.bin` … `vmu_c2.bin`). Slots 7–8 can't work: the game never checks controller D.
- Moving or copying the game folder no longer breaks it: `build.bat` starts the compile over
  when the folder was built somewhere else, and the `.bat` files find the disc relative to
  their own folder.
- `tools/vmu_import.py` copies a Dreamcast save in VMI/VMS form onto a memory card file.
- Sound: the AICA effect DSP (the chip's reverb/echo processor) is emulated. The game loads an
  84-step effect program, but in the areas tested so far it sends no sound to it, so there's no
  audible change yet; `log.txt` notes the first time it does.
- Android: the display rows that only apply on PC are tagged PC ONLY; 4:3 explained.

## v0.15.0 — pre-release (2026-11-08)

- HD font is back: the game's font sheet is redrawn at 4x with Courier Prime while the game
  runs, keeping every character's place, so no game art is stored. HD art now works.
- With Xbox, PlayStation or Switch prompts, the button icons are HD as well.
- Not in this release: the HD title-screen art from the test builds (it's the game's own art and
  logos), sound reverb, save slots 3–8, AVI movies.

## v0.14.0 — first public release (2026-11-02)

Everything from the 14 test builds, now built from your own disc:

- Native Windows and Linux builds via static recompilation (about 6,000 functions)
- Plays straight from a Redump `.cue`/`.bin` set, movies included
- Fullscreen at your monitor's resolution, render resolution and aspect options, sharp or smooth texture filtering, sharpened menus
- Options window: display, monitor, window size, resolution, aspect, filtering, button prompts (Dreamcast / Xbox / PlayStation / Switch), keyboard controls, testing cheats
- Memory-card saves as save slots (slots 1 and 2)
- Launcher with Play, Options and Extras: document reader (17), cutscene player (56 Sofdec movies), model viewer (35 characters)
- F8 model capture to OBJ, F12 screenshots
- Keyboard controls: every Dreamcast button can be rebound in the options window
- Every option and Extras item shows whether it works, partly works or isn't done yet
- Fixes: freezes from masked interrupts, cut-off menu text and buttons, the legal screen flashing while skipping movies

- The start-up legal screen redrawn in high resolution, with the line "Unofficial PC recompilation © 2026 Killers' Heaven."

Not in this release: the HD font from the test builds, sound reverb, save slots 3–8, AVI movies.
