Evil Dead: Hail to the King - unofficial recompilation, v0.18.1
(c) 2026 Killers' Heaven - free software under the GNU GPL v3 (LICENSE.txt)

This folder was built on your computer from your own disc. Start:
  launcher.bat   Play, Options and Extras (documents, cutscenes, rooms, models)
  play.bat       straight into the game
  options.bat    the launcher, opened straight on Options
The disc image you built from must stay where it is: the game reads it while
it runs (the paths are in the .bat files; rebuild if you move it).

CONTROLS
  Keyboard: arrows = D-pad, Enter = Start, Z = A, X = B, A = X, S = Y,
  Q / W = left / right trigger (change any of them in Options > Keyboard
  controls). A game controller works too (plug it in before starting). In the game, A attacks and B examines / picks up.
  F11 fullscreen / window, F10 render resolution, F9 4:3 / stretch,
  F12 screenshot, F8 save the 3D models on screen (captures folder), Esc quit.

LEGAL SCREEN
  The original THQ legal screen is read from your own disc. Fixed Killers' Heaven
  credit is shown on the launcher, startup splash and game window.

OPTIONS (options.bat, or settings.ini)
  Four pages: Display, Controls, Game and Cheats (Tab, or LB / RB on a controller,
  switches page). Hover over an option to see what it does and whether it
  works yet; unfinished ones are tagged PARTIAL or NOT YET. Defaults puts
  everything back (press Save to keep it).
  Works: display mode and monitor, window size, render resolution, 4:3 or
  stretch, texture filtering (smooth / sharp), menu sharpening, button
  prompts (Dreamcast, Xbox, PlayStation, Switch), keyboard controls, testing
  cheats (immortality, unlimited ammo, unlimited chainsaw
  fuel, Damascene blade - all off by default), HD art (an HD font drawn
  while the game runs and generated button prompts).
  Game > Save slots: 2 (default) or 6, with eight saves in each.
  Game > Stay Dead (stay_dead in settings.ini): Off (default) is the game as
  it was made: on the forest paths enemies keep coming for as long as you
  stay. On stops those endless waves after a few enemies.
  Cheats > Save anywhere: save from the inventory wherever you are. "tape"
  uses up a Save Tape you carry, "free" needs none. Use at your own risk, and
  keep a normal save too: the game wasn't made to be saved mid-fight. Loading
  puts you at the entrance you came in by.
  settings.ini only: sound_thread = on (default) runs the emulated sound chip
  on its own CPU core; set it to off if you hear stutter or crackling.

SAVING
  The memory cards are emulated. Save Slot 1 and Save Slot 2 are files in
  this folder, vmu_a1.bin and vmu_a2.bin (each appears on its first save),
  and each holds up to eight saves. Want more? Set Options > Game >
  Save slots to 6 for Slots 3-6 (vmu_b1.bin ... vmu_c2.bin). Slots 7-8 stay
  greyed out: the game itself never checks the fourth controller port. Pick up the Save Tape from the tape recorder in
  the cabin, then use it at a save box.

EXTRAS (launcher.bat)
  Documents: all 17 notes, journals and Necronomicon pages, read from the disc.
  Cutscenes: the game's 56 movies, picture and sound.
  Rooms: the pre-rendered backgrounds of 62 areas and menus, one camera at a
  time (Left / Right for the next one).
  Models: 35 characters and creatures with their animations (Tab, or LB / RB
  on a controller, picks one); turn with the arrows / mouse / right stick,
  zoom with +/- / wheel / triggers.

KNOWN GAPS
  Save slots 7-8 stay greyed out. The
  title screen keeps its original art. See HOW-THE-RELEASE-WORKS.md in the project folder for
  the full list.

If the screen stays black or the game closes at once, send log.txt from this
folder when you report it.

Evil Dead and its related characters are trademarks of their respective
owners. Evil Dead: Hail to the King (c) 2000 THQ Inc. This project is not
affiliated with or endorsed by THQ, Heavy Iron Studios or the rights holders,
and it contains no game data.
