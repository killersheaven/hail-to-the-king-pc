# Hail to the King — technical notes

Notes on the game and on how this port works. File and RAM addresses are for the USA release (Redump).

## 5. Key facts about the game

- **SDK:** Sega Katana (not Windows CE). `IP.BIN` says `SEGAKATANA`; build stamp "DC build: Dec 11 2000".
- **Compiler (from LNK.TMP):** Hitachi-mode GCC, `-m4-single-only -ml -O2 -ffast-math` → FPU almost always single precision.
- **Libraries linked (LNK.SUB):** Shinobi (system), Kamui2 (graphics), CRI Middleware (Sofdec video, ADX, `sg_mw2k2`, `sg_sd2`), Audio64 (sound), Duck TrueMotion (`.AVI` room backgrounds, section 14), `sh4nlfzz` math.
- **Game source modules:** cross-platform engine `x*.o`, Dreamcast layer `dc*.o`, script interpreter `J*.o` (`JInterpr`, `JThread`, …), `My*.o` (file/DMA/IRQ).
- **Memory:** loads at `0x8C010000`; entry stub sets CCR then jumps to `0x8C05BEF8`. Code ≈ `0x8C010000–0x8C0BE000`; CRI middleware first, game ≈ `0x8C05D000–0x8C0A5000`, Audio64 ≈ `0x8C0A5E00–0x8C0AE...`.
- **BIOS vectors used:** `0x8C0000B0` sysinfo, `B4` font, `B8` flash, `BC` GD-ROM (stubs at `0x8C0AF20C+`, r7 = function, r6 = super), `E0` system (r4=1 → exit to BIOS menu).
- **Disc layout:** HD area track 3 at LBA 45000 (FAD 45150), track 4 audio, track 5 data from LBA 48912 (index 01 at +225). FAD = ISO LBA + 150. Movies (`*.SFD`, ~1 GB) live on track 5.
- **Boot file order observed:** fs metadata → `AUDIO64.DRV` → `FONT5.PVR` → `DBFONT24.PVR` → `ED.INI` → `AA01.AVI` → `LEVELA.JDC` → `AZ01.DC` (3 MB) → `AA01.DC` → `AA01V.DC`.

## 6. How the recompiler works (and its non-obvious rules)

- Each function → `void f_XXXXXXXX(sh4ctx *c)`. Intra-function branches → `goto`; known calls → direct C calls; indirect calls/jumps → `sh4_dispatch()` (binary search in `fntable.c`; unknown targets logged to `missing_entries.txt`).
- **Delay slots:** branch condition / target captured first, slot executed, then branch.
- **Jump tables:** GCC pattern `cmp/hi|cmp/hs` + `mova` + `mov.b|w @(r0,rI)` + `braf`; bound found path-aware; index bias (`add #k`) handled; `braf` with a `mov.w` constant = long branch.
- **Function discovery:** recursive descent + pointer scan (lenient prologue: `sts.l pr,@-r15` or `mov.l r14,@-r15` in first 8 insns, scheduler-interleaved) + gap pass + leaf pass + `notes/extra_entries.txt`.
- **Entry rule:** if a function owns code below its entry address, emit `goto L_entry;` first (bug fixed 2026-10-18; affected 118 functions).
- **Literals are baked as constants** — except those in `notes/live_literals.txt`, which are read from RAM. The runtime checks every RAM write into the code range against `litmap.c` and logs hits to `live_literals.txt` (Shinobi stores its interrupt-stack pointer in a literal; Kamui relocates code near `0x8C03F1E8–0x8C040308`).
- **Overlays:** code the game writes at runtime (exception trampolines at `VBR+0x100/0x400/0x600 = 0x8C00F500/F800/FA00`) is decoded from `notes/overlays/<addr>.bin` snapshots; overlay literals are always read live. Snapshot was taken with `DC_DUMPRAM=<file>`.
- **Interrupts:** `SH4_POLL` at loop back-edges → every 4096 polls check host clock → raise Holly vblank (IRL 6/4/2 → INTEVT 0x320/0x360/0x3A0) or TMU underflow; runtime performs SH-4 acceptance (SSR/SPC/SGR, MD/RB/BL) and calls `VBR+0x600`; `rte` returns to the C caller (SPC sentinel `0xFFFFFFF0`).

Debug aids: `DC_TRAP_ROM=1` (SIGTRAP on BIOS-ROM reads, run under gdb), `DC_DUMPRAM=<file>` (dump 16 MB RAM on exit), exit report lists most-accessed unmodelled registers, disc sector counts, PVR counters.


## 7. Models and data formats
- **F8 capture** (`render_gl.c capture_frame`): un-projects the TA vertices (z = 1/w; focal 566 px on 640x480, measured from Ash's shadow being flat), then back to world with the camera at 0x8C72D388 (view = world*R + t; view X right, Y up, Z depth, left-handed -> OBJ Z negated). Writes captures/capture_NNN.obj/.mtl/_texNN.png. Headless test: `DC_CAPTURE_FIELD=N`.
- **.DC container**: 0x14: data size, 0x14: count at +20, chunk table at 0x18 of {u32 type, u32 flag (1 = VRAM texture block), u32 offset, u32 size}. type = (kind<<23) | (object<<12) | extra. Ash = object 0x24 in AZ00/AZ01/BZ01: kind 0 = mesh, 1 = skeleton, 2 = ?, 3 = animations (58).
- **Mesh chunk**: u32 nparts, nparts u32 offsets; part = {0, nv, nv, ntri} + nv*(x,y,z,u,v f32) + nv*normal(3 f32) + nv*u16 bone + ntri*3 u16 indices. Vertices are bone-local. Part 0 = body; Ash's parts 1-13 are alternate hands (bones 6/7, 9/10).
- **Skeleton chunk**: u32 type, u32 nbones, u32 ?, then per bone 4x4 local matrix (16 f32) + translation (3 f32) + i32 parent. Bind world = L (with row 3 = translation) * world[parent]. Rebuilds Ash in T-pose correctly (tools/models/dcmodel.py).
- Open: which flag-1 texture chunk / TCW each mesh uses. Animations: section 15.
- **Textures** (flag-1 chunks): 16-byte prefix (first word = table type) + PVRT block (pixel fmt byte 8: 0 1555, 1 565, 2 4444, 3 YUV422; data fmt byte 9: 1 twiddled, 9 rectangle, 13 twiddled rectangle). A character's texture = the flag-1 chunk with the same object number. Formats seen: YUV rect (109), YUV twiddled (26), 1555 tw-rect (21), 4444 tw-rect (2).
- **Character rule** (models.c `models_scan`): mesh chunk with kind even and extra = 0, skeleton at type + (1<<23), and a texture with the same object -> 35 characters across the disc (most in AZ00.DC). Kind 22 meshes (0xB...) are small multi-quad things (HUD/effects?), not characters.
- **Build 14**: launcher Extras > Models (models.c + options_ui.c, SDL_RenderGeometry, painter-sorted, UVs shifted into 0..1 per triangle since SDL can't repeat). Names are descriptions by look (mnames table). Alternate parts (Ash's 13 hands) hidden except the first per bone set; Enter shows all.


## 8. Controllers and memory cards

- The game polls controller ports **A, B and C only**: its Maple command list ends at port C
  (end-of-list bit on the third entry), and it never sends anything to port D. So of the eight
  save slots its Load/Save screens list (two memory-card slots per port), only six can ever be
  present; "Save Slot 7/8" (port D) are always greyed.
- By default only port A answers (two cards: Slots 1-2, eight 23-block saves each). With
  `save_slots = 6` (or `DC_SAVE_SLOTS=6`) the runtime also answers ports B and C as idle
  standard controllers with two memory cards each; only port A carries the player's input.
- **Load/Save screens are two levels.** The first lists the eight card slots ("Save Slot 1-8"
  after the text patch; originally "Controller A, Slot 1" ...). Picking one opens a second list
  of up to eight save entries on that card, empty ones shown as "Empty". A card has 200 user
  blocks and a save is 23 blocks, so eight saves fit.
- **Save file:** `EVILDEAD.000`, a data file (directory type 0x33). Its VMS header description
  is the room name plus play time, e.g. `ED: HELLBILLY HOUSE 00:43:48`; the short description
  is `EVIL DEAD`. While building the list the game reads only each save's header block; it reads
  the rest when you load.
- **Original data bug:** the game's data holds two slot-name tables ("Controller A, Slot 1"
  in 1ST_READ.BIN and "Controller A, slot 1" in the save-screen text). In the second, the
  "Controller C, slot 1" entry is missing: its place holds "ARCANE LIBRARY", a room name, so on
  real hardware that screen would label a card in controller C's first slot "ARCANE LIBRARY".
  `textpatch.c` renames it "Save Slot 5", matching it together with the entry before it.
- **What a save needs:** the inventory's SAVE button is always drawn, but greyed unless Ash is at a chest
  and has a save tape (object 112), on him or in the chest. The save uses up one tape. It stores the room
  and the marker Ash came in by. On loading, the game's 15 chest rooms put him at the chest; any other room
  uses the stored marker. A room without a save name is titled "unknown save point" (`textpatch.c` makes
  that "Saved anywhere"), a leftover nobody could see in normal play as far as we can tell.
- **Save anywhere** (`runtime/saveany.c`, two cheats, off by default) changes a few bytes in five or six of
  the save scripts' methods: the chest test, the tape test, taking the tape (free only), and the way out of
  the save screen, which would otherwise open the chest page wherever Ash is. The scripts are read one
  2048-byte sector at a time through one small buffer, so a method split across two sectors is never
  whole in RAM; `bios_hle.c` therefore looks at the sectors on either side as well. Checked in the game:
  free and tape saves away from the chest, a save in the first cabin room, loading them, the tape count
  before and after, and that the other card doesn't change. The tape run used another carried item in the
  tape's place, because the test save had no tape on Ash.
- **Imported saves:** saves in VMI/VMS form (the Planetweb browser's download format, used by
  emulators and save-sharing sites) go onto a card with `tools/vmu_import.py`. A Hellbilly
  House save imported this way loads into the level.

## 9. Sound effect DSP

- At start-up the game loads an 84-step program into the AICA effect DSP (MPRO), with the delay
  ring at RBP/RBL register value 0x6020. Through the title, intro, menus and the first cabin
  area, though, every voice's effect send (IMXL) is 0 and the outputs' levels (EFSDL 0-15)
  are 0: only the two external inputs (CD audio) are routed to the mix. The runtime runs the
  program anyway and logs the first frame that sound is actually sent to it.

## 10. One-click build: translating and compiling at launch

The one-click build (CMake `JIT=ON`) ships no game code. At every launch it translates the
player's `1ST_READ.BIN` with `recomp/recomp.c` and compiles the C in memory with a built-in
TinyCC (`runtime/jit.c`); nothing is written to disk.

**Measurements (2026-11-22, cloud x86-64, headless, `DC_VCLOCK=200000`, fields 0-1500):**

| Build | Time | vs native | RAM at field 1500 |
|---|---|---|---|
| Native (clang/gcc -O2, ahead of time) | 37 s | 1x | reference |
| TinyCC, memory access through inline functions | 142 s | 3.8x | identical |
| TinyCC, memory access through macros (shipped) | 116-119 s | 3.2x | identical |
| Interpreter only (`interp.c`, no translated code) | 330 s | 8.9x | differs |

- TinyCC does not inline `static inline` functions, so every `R32`/`W32` became a call;
  `sh4ctx.h` uses macros under `__TINYC__`, which saved 16%.
- Real time, same scene (`DC_VCLOCK_UNTIL=3600`: deterministic up to the first cabin, then the
  host clock): native and TinyCC both render a steady 30 fps (150-152 frames per 5 s).
  Heavier scenes have not been timed yet.
- Startup: translating 6,006 functions takes 0.2-0.3 s, compiling 29 files 1.2-1.8 s.
- TinyCC's x86-64 output gives bit-identical float results to gcc/clang here (no FMA contraction).
- **Open question:** the interpreter-only run ends with different RAM than native at field
  1500 (first difference at byte 59,989). Recompiled and interpreted code should agree, so
  some instruction or timing path differs between `interp.c` and the generated code. It
  matters only for code the analysis never found; not investigated yet.

**Rules of the Python tools that the C port reproduces on purpose** (`recomp.c` output is
byte-identical to `recomp.py`, checked file by file):
- Exploration order decides function boundaries: a `bra` to an address that is *already* a
  function becomes a tail call, otherwise the target joins the current function. Seeds are
  explored first-in first-out, branches within a function last-in first-out.
- `analyze.py explore()` has a case for register copies (`ins.mn.startswith("mov r")`) that
  never matches (the mnemonic is `"mov {m},{n}"`), so a copy forgets the source constant.
  Changing it would change the generated code; it is kept as is in both versions.
- `analyze.py gaps()` indexes its coverage array by `address - 0x8C010000`; overlay addresses
  (`0x8C00F400-0x8C00FFFF`) are negative and, in Python, wrap to the end of the array, marking
  the last ~3 KB of the program as covered. The C version does the same.
- The resume table keeps, for a return address shared by two functions, the lower function.

## 11. Android build: what it took (2026-12-02)

First end-to-end Android build, from the Redump disc, in a Linux container with
`build-android.sh` (the Windows `build-android.bat` does the same steps).

- **The translated game compiles for ARM64 unchanged.** All 30 generated files plus the
  runtime build with NDK r27c clang (`-O2 -fwrapv -fno-strict-aliasing -ffp-contract=off`);
  `libmain.so` is 66 MB, the APK 16.7 MB (arm64-v8a only).
- **`LINE_MAX` clash.** Bionic's `<limits.h>` defines `LINE_MAX` as a macro (glibc and
  MinGW only do that with extra feature macros), so the shared launcher's own `enum { LINE_MAX,
  LINES_MAX }` did not compile for Android. They are `KHL_LINE_MAX` / `KHL_LINES_MAX` since
  kh-launcher 1.1.1 (the Fistful of Boomstick copy got the same change).
- **Java 17, not 21.** `d8` from build-tools 34.0.0 stops with an internal
  `NullPointerException` on SDL2 2.30.9's `HIDDeviceBLESteamController$1.class` when the
  classes come from JDK 21's `javac`, even with `-source 8 -target 8` or `--release 8`. JDK 17's
  `javac` output dexes fine. Both build scripts therefore use Temurin 17.
- **Emulator testing without hardware acceleration.** The current Android emulator (37.x) on
  an x86-64 host refuses ARM64 system images ("QEMU2 emulator does not support arm64 CPU
  architecture"), but its bundled `qemu/linux-x86_64/qemu-system-aarch64-headless` still runs
  them under software emulation when started directly (with `LD_LIBRARY_PATH` set to the
  emulator's `lib64`). An API 25 image takes over 20 minutes to boot that way.
- **ARM64 output is bit-identical to x86-64.** Static ARM64 builds of the headless runtime
  (NDK clang, `-DPLATFORM=headless -DNO_EGL=ON`, `-U__ANDROID__`, `-static`) run under
  `qemu-aarch64-static`. With `DC_VCLOCK=200000 DC_EXIT_FIELD=1500` their 16 MB RAM dumps match
  the x86-64 native build byte for byte, both ahead-of-time (`JIT=OFF`) and with the game
  compiled at launch by TinyCC's ARM64 back end (`JIT=ON`). That also covers the hand-written
  ARM64 stack switch in `coro.c`. Times under qemu on 4 cloud cores: x86-64 native 23 s, ARM64
  ahead-of-time 171 s, ARM64 TinyCC 735 s (4.3x the ahead-of-time build; on x86-64 it is 3.2x).
  The TinyCC step itself took 7.5 s to translate and 14.8 s to compile under qemu.
- **The self-building app** (`build-android.sh --self-building`, `build-android-oneclick.bat`)
  is the one-click build as an APK: 3.8 MB, with no game code inside. It has its own app id
  (`com.killersheaven.hailtotheking.oneclick`, given by `aapt2 --rename-manifest-package`, and
  a name from `android/res-oneclick`), so it installs next to the PC-built app.
- Android has no separate `libpthread` (threads are in bionic's libc), so the PC CMake file's
  `dl pthread` for the one-click build is `dl` only on Android.
- XML comments can't contain `--`: a comment naming `--self-building` made aapt2 fail with
  "not well-formed (invalid token)".
- The disc's data track (Track 5) is 1,176,559,776 bytes; the app reads the `.cue` and every
  `.bin` straight from `Android/data/com.killersheaven.hailtotheking/files`, as on PC, or,
  once the player allows "All files access", from anywhere on shared storage or an SD card
  (a `.cue` with "hail to the king" in its name, in a folder up to six below the root,
  skipping `Android/`). The first version
  searched only three deep and missed a Retroid Pocket's `cocoon/roms/dc/<disc folder>/`,
  which is four. Retroid's frontend keeps ROMs under `cocoon/roms/<system>/`.

## 12. The green line under the picture (2026-12-03)

- Room backgrounds and other full-screen pictures are one quad from (-0.5, -0.5) to
  (639.5, 479.5), textured with UV (0, 0) to (0.625, 0.9375): a 320x240 YUV422 image in the
  top-left of a 512x256 texture. Rows 240 and up are never written; zeroed YUV decodes to
  green.
- With bilinear filtering, the last screen rows sample half a texel past row 239 and blend in
  that green. At 640x480 it is faint; at 2x and up it is a solid green line, on PC and Android.
- The PowerVR samples a pixel at its integer coordinates; OpenGL samples at pixel centre
  (x + 0.5). The game's -0.5 offset is there to cover pixel 0 exactly under PVR rules, so under
  GL's rules the quad stopped half a pixel short and the last row or column was left black.
- Fix (`render_gl.c`): the projection is shifted by half a 640x480 pixel, and a screen-aligned
  textured quad whose UVs all lie in [0, 1] has its sampling clamped to its UV rectangle, inset
  by half a texel (`picture_clamp`). Other polygons are unaffected (their clamp is unbounded).


## 13. The sound chip on its own thread (2026-12-05, v0.17.0)

- The ARM7 inside the AICA is interpreted at about 11 million instructions per second (256 per
  44.1 kHz sample), which was a large share of the game thread's time on ARM handhelds. It now
  runs on a second host thread (`runtime/aica.c`, `sound_main`).
- Why it splits cleanly: the game's SH-4 code and its ARM7 sound driver talk only through sound
  RAM, the doorbell bits (bit 5 of SCIPD/MCIPD) and the timer interrupts. The SH-4 never needs
  an ARM7 answer within a fixed number of its own instructions, so the two sides can drift by a
  millisecond or so with no audible or gameplay effect. Over a 2.5-minute boot-to-attract run the
  threaded and single-thread builds produce the same sound CPU instruction count to within 0.1%
  and audio with the same loudness curve.
- Locking: one mutex covers the registers, the interrupt state and all voice/DSP state, taken per
  sample so the game never waits more than one sample of ARM7 work. Sound RAM is left unlocked,
  as on the console, where both CPUs share it without arbitration. The Holly external-interrupt
  bits (`hw_set_ext`) are atomic because the sound side raises its bit from the other thread.
- The thread follows a heartbeat from the game loop and stands still when it is more than 200 ms
  old, so a backgrounded Android app or a long disc load doesn't leave the sound CPU running
  ahead. The comparison must be signed: the game thread can stamp the heartbeat after the sound
  thread read the clock, and an unsigned difference then looks like a very long pause (found by
  ThreadSanitizer stalling sound under its slowdown).
- Deterministic runs (`DC_VCLOCK`) and the headless build keep stepping the sound side from the
  game's poll loop, so RAM-dump comparisons between builds still work.

## 14. The .AVI files are room backgrounds (2026-12-21)

- The 62 `.AVI` files (320x240, fourcc `TM2X`, no sound track) are not cutscenes. Each is a bank of
  the pre-rendered backgrounds of one area or menu, one short loop per camera, end to end. Static
  cameras repeat one picture; others animate fog or torches. `AA01.AVI` and `BB01.AVI` hold the
  TrueMotion / Sofdec licence card.
- Loops start on multiples of 15 pictures in the banks looked at. Nothing found in the file marks
  them, so `options_ui.c` splits on change: share of pixels whose green moves by more than 8. Over the
  whole disc no step falls between 11.9% (within a loop) and 14.2% (new camera); the cut is at 13%.
- **TM2X frame:** chunks of be32 tag `0xA00001tt`, be32 size, payload. `06` picture (starts with be32
  size - 4, which also seeds the XOR key of the later set-up chunks), `15` header, `09` tile width,
  `02` delta tables, `0B` block shapes, `0A` codebook (256 entries of up to 8 symbols: fixed-width
  codes for variable-length strings). Details in `runtime/tm2x.c`.
- The 25-row block-shape table is in the game's own decoder, `1ST_READ.BIN` offset `0xAFDF8` (i32).
- Every picture on this disc is a key picture. The decoder's motion copy is therefore untested on real data.
- Checked: all 62 files give exactly the picture count in their headers with none damaged, and 720 runs
  on corrupted files, with guard pages, had no bad memory access. Not compared bit for bit with
  the game's own decoder output.
- The format was learned from a description of NihAV's TM2X decoder; the code here is our own.

## 15. Character animations (2026-12-21)

- Chunk type = the mesh's + (3 << 23), with a non-zero low 12 bits. u32 count, u32 offsets, clips.
- **Clip:** 40-byte header (u16 at 20: frames, bones, events A, events B), then one f32 per frame for
  each curve: root position x, y, z, then rotation x, y, z in degrees for each bone, then 36 bytes per
  event A and 20 per event B (contents not decoded). This gives the exact size of all 2,034 character
  clips on the disc, and the bone count always matches the skeleton.
- **Pose:** local = Rx * Ry * Rz * rest matrix (row vectors), the root's translation replaced by the
  curve. Order chosen by which one holds the lowest bone steadiest over 24 clips each of Ash and the
  skeleton (y-x-z is as good for Ash, x-y-z clearly best for the skeleton), and by eye.
- Ash has 58 clips in AZ01.DC and 47 in AZ00.DC, the copy the viewer shows. 30 frames a second is assumed.
- Findings in sections 14 and 15 still need checking against The Cutting Room Floor: its page could not
  be read on 2026-12-21.

## 16. The room scripts and the enemy waves (2026-12-22)

Read from `LEVELA.JDC` and `LEVELB.JDC` on the USA disc. Not checked against The Cutting Room Floor.

**JDC files** hold the rooms' logic as Java bytecode: standard JVM opcodes with big-endian operands,
class, method and field data repacked. The header is seven little-endian u32: fields, methods,
classes, code bytes, string bytes, dense-pool entries, pool-index entries. LEVELA has 1,655 / 2,060 /
149 of the first three, LEVELB 1,659 / 1,997 / 142. Then, packed in this order:

| Part | Where | Entry |
|---|---|---|
| Code | 0x38 | bytecode of every method, end to end |
| Methods | after the code, 24 bytes each | u16 name, u16 signature (string offsets), u32 flags (low bits as in Java; bits 16 up: argument slots, `this` not counted), u16 fill, u16 class, u16 (0xFFFF where looked at), u16 max stack, u16 locals, u16 code length, u32 code offset (from 0x38; 0xFFFFFFFF = native) |
| Fields | after the methods, 8 bytes each | not decoded; names are not stored |
| Classes | after the fields, 20 bytes each | u16 name, u16 pool base, 2 x u16, u16 first method, u16 first field, u16 method count, u16 field count, u16 superclass, u16 self |
| Strings | after the classes | zero-terminated |
| Pool index | after the strings | u16 each: operand k in class C uses entry C.base + k |
| Dense pool | after the pool index | u32 each: a method number, field number or constant |

Unused u16s hold 0xCDCD, the fill value of Microsoft's debug heap. Method and class names are intact.

**Rooms.** Each room is a class named after its four-character code, `SceneAB01` to `SceneBT11`, the
same codes as its files (backgrounds in `AB01.AVI`, section 14). By their backgrounds, the rooms
numbered 50 to 52 (AB50, AC51, AC52, AH50, AH51, AL50) are the forest paths between places.

**Waves.** `SpawnCommander` (identical bytecode in both files) runs up to six waves a room: slot 0
ammo, 1 health, 2 mushrooms, 3 to 5 enemies. A room's script gives each wave its markers, a type, and:

- `spawnSetResourceMaxConcurrent`: most alive at once. A new room starts with 1.
- `spawnSetResourceMaxCumulative`: a total, which sets flag 0x400; -1 clears the flag. **A wave whose
  script never sets a total has none**, because a new room starts with all flags clear.
- `spawnSetResourceSpawnInterval` / `...SpawnAndDelayInterval`: milliseconds between spawns. The timer
  restarts at each spawn, and when an enemy dies while the most allowed are alive.
- `spawnSetResourceSpawnRadius`; and `spawnSetResourceMaxLifetime`, which is always 0 where it is set.

`spawnProcessFrame` checks these every frame. Two counters go up with each spawn: one for the room,
compared with the total, and one for the wave, which goes back to 0 when the wave's number changes.
Both are saved with the room (4 and 3 bits, so at most 15 and 7), as are the flags and settings.

**So the endless respawning in the woods is how the game was made, not a port bug.** Every forest path
has enemy waves with no total, and few other rooms do:

| Room | Place | At once | Time between spawns |
|---|---|---|---|
| AC51, AH50 | forest path | 2 | 5 s |
| AB50 | forest path | 2 | 5 or 10 s, depending on a story flag |
| AC52 | forest path | 3, or 2 | 5 s, or 30 s when Ash's health is 35 or less; a second wave (15 s, 2 at once) can take over from the first |
| AH51, AL50 | forest path | 2 | 60 s |
| AK09 | cabin and yard | 2 (1 during its second wave) | 10 or 20 s, depending on a story flag |
| AU01 | cellar | 1 | 30 s (60 s if Ash's maximum health were 50 or less) |
| BM11 | castle courtyard | 2 | 30 s |
| AC05 | pit, boss fight | 2 | none: the boss (`TroopLeaderBoss`) calls them |

The first enemy of a wave doesn't wait for the timer. Other enemy waves have totals, from 1 to 15.
AC52 goes easier on a hurt player: at 35 health, where the face on the HUD changes colour, it drops to
fewer enemies and a longer wait. Mushrooms never have a total either (4 at once, 20 s).

`spawnProcessFrame` also has leftovers of debug printing: two stretches that work out "every 300th
frame" and then do nothing with it.

**The Stay Dead option** (`stay_dead = on`; `respawn = limited` before 0.18.0; `runtime/respawn.c`, off by default) rewrites one of those stretches in
RAM, as the file is read, so that an enemy wave with an interval and no total stops after twice its
most-at-once number, counted with the game's own per-wave counter: 4 enemies on most forest paths, up to
6 in AC52. The three other rooms in the table with an interval (AK09, AU01, BM11) are limited the same way.
Nothing new goes into a save. Because the counter is stored with the room, a path that has used up its
enemies stays quiet when Ash comes back. Boss helpers, waves with a total and items are unchanged.

Checked with `tests/respawn_sim.py`, which runs the disc's own bytecode in a small interpreter: 100 room and
wave-number combinations, ten minutes each, then a save, a reload and ten minutes more. The 12 endless
ones stop at 6, 4 or 2 (without the option, 10 to 120 enemies in ten minutes when each is killed after a
second); the rest are identical with and without it. The game itself loads a save and runs with the
option on, but nobody has played the forest paths with it yet.
