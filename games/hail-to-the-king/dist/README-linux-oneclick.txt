Evil Dead: Hail to the King - unofficial Linux one-click build, 0.18.2-rc2 (prerelease)
RECOMPILED BY KILLERS' HEAVEN, 2026.
This program contains no game data. Bring your own supported USA Dreamcast disc
as a Redump-style CUE/BIN set with all tracks together.

1. Extract the archive into a writable folder. Use a compatible Linux x86_64
   distribution with glibc 2.29 or newer and SDL2 2.0.18 or newer installed.
2. From a terminal in that folder, run:
       ./run.sh
   or supply your own disc explicitly:
       ./run.sh "/path/to/your/game.cue"
   Accept the disc picker if offered. The one-click application compiles the
   game's own program locally, at launch; no developer compiler is required
   for the packaged binary. If building from source, use build-linux-oneclick.sh.
3. Choose Play. Back up settings and VMU files before updating. See README.md
   for keyboard/controller controls, settings, L+R+Start overlay and Reset.

This build uses your system's SDL2 and C library; they are not included.
It has not been tested on a Steam Deck.
Project GPLv3 and embedded TinyCC LGPL notices, exact upstream pin, common
dependency/font notices and rebuild/relink guide accompany the program. Matching
source is supplied separately with the release.
Original game rights and credits remain with their respective holders.
