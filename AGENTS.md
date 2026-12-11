# Notes for agents and new developers

Read this before changing anything. It says where the work lives, how a
change reaches both products, how to build and test without a Mac, and
what is still open (as of 2026-12-10).

## What this is

GoatTracker Ultimate: GoatTracker 2.82 with a modern Dear ImGui interface
and a retro one (the classic text screen rebuilt on SDL2), chosen at
startup, plus a SID Designer page. It ships as two products:

- the standalone app for macOS 10.15 Catalina and later (Intel), and
- a plugin (VST3, VST, AU, and AAX when the Avid SDK is given), universal
  Intel + Apple Silicon, macOS 10.15 and later. See plugin/README.md.

Most feature work comes from numbered feedback lists by the main tester,
Scott ("Scott's list 25 item 6" in commit messages). When an item was
ambiguous, the commit message body records the choice made: read it
before changing that behaviour.

## Branches (remote `origin`, this repository)

| Branch | What it is |
| --- | --- |
| `vst-plugin` | The standalone app plus the plugin (`plugin/`, `src/plugin/`, `#ifdef GT_PLUGIN` code). Newest work lands here first. |
| `retro-ui` | The standalone app only. Its Catalina build is the standalone release. |
| `main` | GitHub's default branch. Kept equal to `retro-ui` (fast-forward only). |
| `modern-ui` | The old ImGui-only app (where `main` was until 2026-12-10). Frozen. |
| `macos-coreaudio` | Experiment, not merged: Core Audio output for the macOS standalone (see Open items). |

Tags: `v2.82` is the classic SDL 1.2 text UI; `v1.2` an early release of
this fork (2026-11-10).

This repository is a fork of GoatTracker 2. Push only to `origin`; never
push this work to the upstream project or other forks.

## How a change reaches both products

`vst-plugin` and `retro-ui` are never merged into each other. They are kept
in step by cherry-picks, so the same change has different hashes on each.

1. Shared tracker change: commit it on `vst-plugin` without any plugin-only
   code (nothing from `plugin/`, `src/plugin/` or `GT_PLUGIN` blocks), then
   cherry-pick that commit onto `retro-ui`. On a conflict, drop plugin
   files and keep `retro-ui`'s side of plugin-only blocks.
2. Plugin-only change: commit on `vst-plugin` only, subject starting with
   `Plugin:`.
3. Push both to `origin`, then keep `main` in step:
   `git push origin retro-ui:main` (fast-forward; never force).

Check that the branches still agree:
`git diff retro-ui vst-plugin -- src ':!src/plugin'` should show only
plugin-specific code. One commit per feedback item, on both branches.

The repository uses LF line endings everywhere (`.gitattributes`). On
Windows, write files from scripts in binary mode or with `newline=''`.

## Building

- **macOS standalone:** `./build_catalina.sh` (Xcode Command Line Tools;
  it downloads the SDL2 framework) makes `GoatTracker Ultimate.app`.
  CI: `.github/workflows/build-macos-catalina.yml` runs on every push and
  uploads `GoatTracker-Ultimate-catalina-x86_64.zip`. It also tests SID
  instrument extraction and the native save / preferences panels.
- **macOS plugin:** CI only, `.github/workflows/build-plugin-macos.yml`
  (pushes that touch `src/`, `plugin/`, `fonts/` or the workflow, or run
  it by hand). It renders a song and the SID Designer pages without a
  host, fails if a plugin binary exports any JUCE symbol, runs `auval`
  and an AU open / close / quit test, signs ad hoc and uploads the zip.
  AAX only when the `AAX_SDK_URL` secret is set; Pro Tools loads only
  PACE-signed AAX plugins.
- **Releases:** testers get the CI artifacts: the app zip from
  `retro-ui`'s Catalina run and the plugin zip from `vst-plugin`'s plugin
  run. Nothing release-related is stored in the repository.
- **Windows (local testing only, not in CI):** the standalone builds with
  llvm-mingw and the SDL2 2.32.10 development files from the object lists
  in `src/makefile.common` (`src/makefile.win` itself is untested). The
  plugin builds with `plugin/build_win.sh` (see plugin/README.md).

## Testing without a Mac

- **Screenshot test aid** (standalone app): set
  `GT_SCREENSHOT=out.bmp`, `GT_SCREENSHOT_FRAMES=n`,
  `GT_SCREENSHOT_CMDS` (comma-separated command numbers from
  `src/gcommand.h`) and `GT_SCREENSHOT_KEYS` (comma-separated SDL keycodes
  in decimal, each optionally followed by `:c` CTRL, `:s` SHIFT, `:a`
  ALT). Add `SDL_AUDIODRIVER=dummy` for silence; `-u1` / `-u2` picks the
  modern / retro UI. A song given on the command line plays at once and
  the cursor follows it: start key scripts with F4 (1073741885) and HOME
  (1073741898). It sends keys only: for typed characters, mouse clicks or
  MIDI, add temporary hooks in a scratch copy of the tree and never commit
  them.
- **Audio capture:** `SDL_AUDIODRIVER=disk` with
  `SDL_DISKAUDIOFILE=<absolute path>` writes the real output stream.
- **Plugin core:** `plugin/tests/gtcore_render.c` renders a song to WAV
  without a host, following a simulated DAW transport, and can send MIDI,
  keys and mouse events and save the editor's picture (options in its
  header comment). `GTCORE_REGLOG=file` logs the SID registers per frame,
  the objective way to compare playback timing. `plugin/tests/TestHost.cpp`
  (`GT_BUILD_TESTHOST=ON`) is a minimal host.
- **SID import:** `src/tests/sid2sng/` (`instruments.sh` runs in CI,
  `roundtrip.sh` checks exact round trips); notes and known limits in
  `src/SID2SNG_BUILD.txt`.
- On Windows `goattrk2.cfg` is saved next to the exe, so a scratch build
  never touches a real user's settings.

## Things that have bitten before

- GoatTracker is all globals and blocking loops. The plugin builds the
  tracker as `gtcore` (with `GT_PLUGIN`), copies it per plugin instance
  and runs it on its own thread, so instances stay isolated.
- Every plugin binary must hide JUCE's symbols. A JUCE build that also
  exports them clashes with Pro Tools' own JUCE and crashed it at quit
  (fixed by b5ec4b6). A new `.m` / `.mm` file or language change in
  `plugin/CMakeLists.txt` can bring this back; the CI symbol check exists
  to catch it.
- The players read a channel's next row when the tick counter equals the
  current instrument's gate timer. If that timer is at or above the
  tempo, the row is never read and the channel stalls.
- Test songs with raw note bytes below `$60` crash the player; that is a
  bad test song, not an app bug.

## Open items (2026-12-10)

- **Pro Tools quit crash:** fixed in `vst-plugin` b5ec4b6; waiting for the
  tester to confirm in Pro Tools 20.12 on macOS 10.15.
- **`macos-coreaudio`:** Core Audio (AUHAL) output for the standalone, to
  get under SDL2's AudioQueue floor of about 30 ms. It has never played
  on a real Mac (only tested against a fake audio device), and it is far
  behind `retro-ui`. `GT_AUDIOLOG=1` prints the device, buffer and output
  delay. Test on a Mac, then rebase and merge, or drop it.
- **DAW-synced pattern notes** sound one player frame after their beat
  (tick 0 plus the silent test-bit first frame). Undecided: a one-frame
  lead fixes those instruments but makes others early.
- **RESO X2 and up, exported as SID / PRG:** the C64 player's per-row
  pulse and realtime optimisations may change sweeps unless they are
  turned off. Not tested.
- **MIDI devices:** opening and naming (CoreMIDI, WinMM) has only been
  compiled and tested with injected events, never with real hardware.
- **SID import:** remaining limits are at the end of `src/SID2SNG_BUILD.txt`.
