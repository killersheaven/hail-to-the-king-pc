# In-game settings review - private development only

Based on owner-confirmed Nova overlay and the clean owned-icon source c38feae. The app is still a private review, versionName 0.18.1-v2-settings-review and versionCode 19 to avoid blocking same-signer rollback. No legacy print-ad icons, game content, PAL profile, public release or claim of gameplay-tested new options.

L+R+Start opens the same paused host overlay. Use D-pad up/down to select a row, left/right to step values, A to activate, L/R to change pages, B or Back to resume/cancel. Tap a row, the left edge steps backward and the rest steps forward. Touch Prev/Page Next/Resume buttons are always visible. Every page warns settings are untested during gameplay. [NEXT] indicates the change is saved but only effective on next launch; it is not a live setting. Confirm risky choices with explicit A or a second tap of the same row; direction keys alone cannot confirm. A controller-less Android user cannot turn touch controls OFF in the overlay.

All actual launcher setting rows:
- Display 1: fullscreen/windowed, monitor, window size (PC only, visible but disabled on Android; next launch), render resolution and aspect (apply after resuming; existing runtime hooks).
- Display 2: texture filtering, HD artwork, menu sharpening (next launch to avoid stale renderer caches).
- Controls: keyboard pages, button prompts (next launch), touch controls (live), touch layout editor (same CPU overlay and existing touch editor, no extra GL context; move/resize/transparency/reset layout/Done). Layout changes saved after leaving as in launcher.
- Keyboard pages: all 11 original mappings and reset bindings; reserved keys unchanged, duplicate bindings swap as launcher behavior. Reset explicitly confirmed.
- Game/audio: save slots (2 or 6, next launch; existing slots not deleted, live map unchanged), Stay Dead (next launch, confirmation), actual existing sound_thread setting (next launch; no fake volume option).
- Cheats: immortality, ammo, fuel, Damascene blade (next launch, confirm).
- Save anywhere: tape/free (next launch, explicit warning and confirmation; mutually exclusive, loads at room entrance; keep normal save).
- Extras/media viewers and fixed credits are not settings; no additional viewer, save deletion, credit toggle or reset-all action.

Changes write shared settings.ini through the existing save path; errors reported. Save slots use independent desired pending selection until next launch, never mutate current Maple port map. Prior game CPU/aica/clock pause, closing key and touch fallback safety remain unchanged. Actual retained-image rendering, navigating/confirming settings, selecting next-launch flags, touch editor, keyboard mapping, pause/resume timing, storage and saves require owner gameplay validation. No actual new settings gameplay validation is implied by static/synthetic tests.

Tests: all 20 row IDs exactly once, all 11 keyboard mappings, 9-page navigation/hit geometry, explicit confirmation, all 64 cheat bit combinations and mutual exclusion, independent slot selection, synthetic settings render/cache; prior chord/touch and 69-check touch-layout suites. Window/Android JIT/AOT syntax checks performed before final compile. No game files or sound used.
