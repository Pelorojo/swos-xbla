# SWOS XBLA — native PC recompilation

A native Windows build of **Sensible World of Soccer** for Xbox Live Arcade (2007/08), made by
statically recompiling the Xbox 360 executable to C++ with the
[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). No emulator runs at play time.

**No game files are included.** You need your own copy of the XBLA game (title ID `58410869`);
the build reads `default.xex` from it and the game loads its data from it at runtime. The
recompiled C++ is generated on your machine during the build and is never committed.

## Status

- Boots, menus, full matches with CLASSIC and ENHANCED graphics, highlights and options save.
- Locked 60 fps at native 1280x720 on a GTX 1050 Ti (Direct3D 12; Vulkan works too).
- Fix: the in-match result panel now leaves as soon as play resumes (see `docs/TECHNICAL_NOTES.md`).
- Not tested: Xbox Live features, two-player setups beyond shared pads, Linux/macOS.

## Requirements (Windows)

- Visual Studio 2026 with *Desktop development with C++* and, under Optional,
  *C++ Clang Compiler for Windows* (clang 20 or newer).
- [LunarG Vulkan SDK](https://vulkan.lunarg.com/) 1.4.313 or newer, with the
  *Vulkan Memory Allocator header* component.
- About 25 GB free disk space for the SDK and the build, 16 GB RAM.

## Build

1. **Game files.** Put your SWOS XBLA folder (the one with `default.xex`, `SWOS.xzp`, `data\`) at
   `assets\` in this repo, as a copy or a junction:
   ```
   mklink /J assets D:\path\to\SWOS_XBLA
   ```
2. **ReXGlue SDK** (once, about an hour):
   ```
   .\scripts\build_sdk.ps1 -Dir C:\dev\rexglue-sdk
   ```
3. **The game:**
   ```
   .\scripts\build.ps1 -SdkDir C:\dev\rexglue-sdk\out\install\win-amd64
   ```
   Codegen runs first and writes `generated\` (about 70 MB of C++), then everything compiles.
   Keep `-Jobs` at 3-4 on 16 GB RAM.
4. **Play:** `scripts\run.bat` (window), or start
   `out\build\win-amd64\RelWithDebInfo\swos.exe` (fullscreen).

## Settings

The build writes `swos.toml` and `gamecontrollerdb.txt` next to `swos.exe` once; later builds do
not overwrite them, so edit them there.

| Setting | Default | Note |
|---|---|---|
| `title.game_root` | `assets\` of this repo | another folder: `-DSWOS_GAME_ROOT=...` at configure time, or edit the file |
| `kernel.license_mask` | `1` | full game; `0` runs the trial (CLASSIC graphics locked) |
| `hid.shared_pads` | `true` | every pad controls player 1 |
| `gpu.resolution_scale_x/y` | `1` | 2 = 2560x1440, needs a strong GPU |
| `gpu.xenos.swap_post_effect` | `fxaa` | `none` to turn off |

Any setting also works on the command line, e.g. `swos.exe --ui.fullscreen=false`.
In game: F3 debug overlay (fps), F4 settings overlay.

Pads SDL does not know need a line in `gamecontrollerdb.txt`; see
[SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB).

## Repository layout

| Path | Content |
|---|---|
| `swos_manifest.toml` | ReXGlue codegen manifest (`setjmp`/`longjmp` addresses) |
| `src/` | program entry and hooks (`swos_hooks.cpp`) |
| `dist/` | runtime config templates copied next to the exe |
| `scripts/` | SDK build, game build, launcher |
| `docs/TECHNICAL_NOTES.md` | how the port was brought up, every fix explained |
| `docs/GAMEPLAY_COMPARISON.md` | XBLA gameplay vs. SWOS United's AMIGA / XBOX / AMIGA60 styles |
| `tools/` | XEX dumper and Ghidra scripts used for the analysis |

## Legal

Sensible World of Soccer is a trademark of its owners. This repository contains no game code or
data; it only holds the build setup and small patches applied to a recompilation that you
generate from a copy of the game you own.
