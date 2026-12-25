Evil Dead: Hail to the King - unofficial Android build, 0.18.1-v2-reset-review (private development preview)
(c) 2026 Killers' Heaven - free software under the GNU GPL v3

There are two versions of the app. They install side by side, so you can keep both:

  hail-to-the-king.apk          "Hail to the King"
      Built on your PC from your disc (build-android.bat / build-android.sh).
      The game's code is compiled ahead of time: the fastest version.
  hail-to-the-king-oneclick.apk "Hail to the King (one-click review)"
      Built without a disc (build-android.sh --self-building). It holds no game
      code: every time it starts, it reads the program from your disc on the
      device and translates and compiles it with its built-in compiler (a few
      seconds, while the launcher is open). Nothing to rebuild on a PC.

Both need:
  - a 64-bit Android phone or handheld, Android 7 or newer (12+ recommended)
  - the on-screen touch controls, or a game controller (Bluetooth or USB: Xbox,
    PlayStation, Switch Pro, or a handheld's built-in controls). The touch pad
    shows when you touch the screen and hides when you use a controller;
    "touch_controls" in settings.ini (or Options > Controls) sets auto, on or off.
    Options > Controls > Touch layout moves and resizes the buttons.
  - (optional) fewer enemies in the woods: Options > Game > Stay Dead
  - about 1 GB free for the disc image

1. INSTALL THE APP
   Copy hail-to-the-king.apk to your phone (USB cable, cloud drive, email...),
   tap it in the Files app, and allow "install unknown apps" for that app when
   Android asks. (Or, with USB debugging on: adb install hail-to-the-king.apk)

2. START IT ONCE
   The first time, Android opens "All files access" for the app. Turn it on if
   your disc image is already somewhere on the device or SD card (for example
   a ROMs folder): the game then finds any .cue with "Hail to the King" in its
   name, in a folder up to six deep (cocoon/roms/dc/... is fine), and you can skip step 3. Leave it off and
   the app only looks in its own folder.
   If no disc is found, it shows a message with its own folder, and closes.
   (This creates the folder.)

3. OR COPY YOUR DISC INTO THE APP'S FOLDER
   Connect the phone to your PC with USB and choose "File transfer". On the PC,
   open the phone's storage, then:
       Android > data > com.killersheaven.hailtotheking > files
   (the one-click app's folder is com.killersheaven.hailtotheking.oneclick)
   and copy in your disc image: the .cue file and every .bin file that belongs
   to it (about 1 GB). Keep them together in that folder (or in a "disc"
   folder inside it).
   (Android's own Files app can't open Android/data on most phones; a PC can.)

4. PLAY
   Start the app. The launcher opens: Play, Options, Extras. Use the
   controller (d-pad / stick to move, A to choose, B to go back). The phone's
   Back button goes back in the launcher and quits from the game, or closes
   the pause overlay if it is open.

5. IN-GAME OPTIONS / RESET
   Hold L + R + Start on a physical or virtual controller. D-pad rows/values,
   A select, L/R pages and B/Back resume; touch rows and page buttons also work.
   Settings in this review are untested during gameplay. [NEXT] means saved for
   the next launch. Risky settings require confirmation and a normal save.
   Reset Game (Game / audio) warns that unsaved progress is lost. It refuses
   while memory-card writes are recent or in progress. It exits normally and
   requests a clean restart; if the helper cannot reopen the app, reopen the
   same app yourself. A reset does not erase existing saves/settings or disc.
   Reset behavior is untested during actual gameplay.

YOUR FILES
   Saves (vmu_a1.bin and vmu_a2.bin, Save Slots 1-2), settings.ini and log.txt live in the
   app's own folder (step 3), wherever the disc is. If something goes wrong, copy log.txt to your PC and
   send it with your report.

UPDATING
   Build the new version on your PC and install the new .apk over the old one.
   Your saves and the disc stay where they are. (The PC build signs the app
   with a key kept in its .tools folder; keep that folder, or Android will
   refuse an update signed by a different key. Back up your saves first;
   do not uninstall to bypass a signing mismatch.)

Please don't share hail-to-the-king.apk: it contains code translated from the game.
The one-click app contains none, only the engine; the game always comes from your disc.
