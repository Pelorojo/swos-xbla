# SWOS XBLA — native PC recompilation

A native Windows build of **Sensible World of Soccer** for Xbox Live Arcade (2007/08), made by
statically recompiling the Xbox 360 executable to C++ with the
[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). No emulator runs at play time.

**No game files are included, and none may be shipped with the port.** You need your own copy of
the XBLA game (title ID `58410869`). The build reads `default.xex` from it, and the game loads its
data from it at runtime. The recompiled C++ is generated on your machine during the build and is
never committed. For the same reason there are no prebuilt `swos.exe` releases: the executable
contains the recompiled game code.

## Why this port

*Sensible World of Soccer* came out on the Amiga and the PC in 1994. In 2007/08 it came to
Xbox Live Arcade with a new HD look, online play and its own changes to the game (the
[Xbox.com page of the time](https://xbox.swos.eu/), archived). That version
runs only on Xbox consoles: the Xbox 360, and the Xbox One and Series X|S through backward
compatibility.

This port recompiles the XBLA game for the PC. Every line of the game's own logic is the
original, translated from PowerPC to x86-64, so the game plays exactly as it does on the
console. The port adds only what a PC needs (windows, keyboard, files you can reach) and fixes
a few things the XBLA version got wrong (see *Improvements*).

### Part of a bigger plan

```
SWOS-RE        reverse engineering of the Amiga game (Ben Baker)
   └─ OpenSWOS     the Amiga game rebuilt in C (Ben Baker, GPL-3.0)
         └─ SWOS United   Amiga, PC and XBLA in one game
                ▲
                └─ this port: the XBLA original, as the reference
```

[SWOS United](https://github.com/SWOS-United/SWOS-United) aims to bring all three versions of
the game together under one roof: the Amiga original, the PC version and the XBLA version, each
one 100% authentic in how it plays, not an imitation. SWOS United is built on
[OpenSWOS](https://github.com/benbaker76/OpenSWOS), which rebuilt the Amiga game in C from
[SWOS-RE](https://github.com/benbaker76/SWOS-RE).

For the XBLA part, "authentic" has to be proven. This port delivers the proof. Every match is
recorded as an `.XRP` file with the pads' input and the game's state in every frame. SWOS United
can play the same match from the same input and compare every frame with the recording. Playback
of `.XRP` recordings and of the game's own `.HIL` highlights in SWOS United is in the works.

## Improvements over the Xbox 360 version

The game itself is unchanged. These are the only differences:

- **The result panel leaves when play resumes.** The original game hides the score the moment
  play restarts. The XBLA HUD kept it on screen for up to 3 seconds (5 at half-time) into live
  play after every stoppage. Now it slides out as the original intends.
- **Score box at the widescreen edge.** The top-left score box sat inside a centred 4:3 area.
  It now sits at the edge of the 16:9 picture, as on a 4:3 screen it sits at its edge.
- **The side stands cheer.** The crowd at the sides of the pitch never cheered: the game only
  kept a mood for the stands behind the goals. The side stands wear the bottom stand's colours,
  and now they cheer along with it.
- **Every match recorded** as `.XRP` (see *Recordings*).
- **Saves as single files** in `Documents\SWOSX\save`: highlights, careers, seasons, tactics.
- **PC controls:** the keyboard follows the control scheme chosen in the game. F11 or Alt+Enter
  switches between window and fullscreen.
- **Your own copy of the game**, imported from the console's package, a `.zip` or a folder.

## Status

- Boots, menus, full matches with CLASSIC and ENHANCED graphics, highlights and saves.
- Locked 60 fps at native 1280x720 on a GTX 1050 Ti (Direct3D 12; Vulkan works too).
- Not tested: Xbox Live features, two-player setups beyond shared pads, Linux/macOS.

## Requirements (Windows)

- Visual Studio 2026 with *Desktop development with C++* and, under Optional,
  *C++ Clang Compiler for Windows* (clang 20 or newer).
- [LunarG Vulkan SDK](https://vulkan.lunarg.com/) 1.4.313 or newer, with the
  *Vulkan Memory Allocator header* component.
- About 25 GB free disk space for the SDK and the build, 16 GB RAM.

## Build

1. **Game files.** The build needs the game's files unpacked in a folder (`default.xex`,
   `SWOS.xzp`, `data\`). Put that folder at `assets\` in this repo, as a copy or a junction:
   ```
   mklink /J assets D:\path\to\SWOS_XBLA
   ```
   If you only have the console's package or a `.zip`, unpack it once with an STFS tool. A port
   that is already built can also import it (see *Game files*), into `Documents\SWOSX\assets`.
   That folder works here too. The build only reads `default.xex` from `assets\`: on its first
   start the port asks for the game as for any player (choose `assets\default.xex`), or set
   `title.game_root` in `SWOSX.toml`.
2. **ReXGlue SDK** (once, about an hour). The script checks out the tested commit and applies
   the port's fixes to it from `patches\rexglue` (see the script for what each one does):
   ```
   .\scripts\build_sdk.ps1 -Dir C:\dev\rexglue-sdk
   ```
3. **The game:**
   ```
   .\scripts\build.ps1 -SdkDir C:\dev\rexglue-sdk\out\install\win-amd64
   ```
   Codegen runs first and writes `generated\` (about 70 MB of C++), then everything compiles.
   The exe's icon is the game's own `TitleIcon.png` from `assets\`, built in the same way.
   Keep `-Jobs` at 3-4 on 16 GB RAM.
4. **Play:** start `out\build\win-amd64\RelWithDebInfo\swos.exe`, or `scripts\run.bat`, which
   always starts it in a 1280x720 window.

## Game files

At start the port looks for `default.xex` in `title.game_root`, then in `Documents\SWOSX\assets`.
If neither has it, the port asks for the game and imports it into `Documents\SWOSX\assets`.
It accepts:

- the package as the console keeps it: `Content\0000000000000000\58410869\000D0000\<file>`
  (STFS, magic `LIVE`, `PIRS` or `CON `), copied off the console's drive or a USB stick;
- a `.zip` holding that package, or holding the files themselves;
- `default.xex` in a folder with the game's files, as an emulator keeps them unpacked.

You can also drop the package or `.zip` onto `swos.exe`. Every file is checked against the version
this port is recompiled from (size and SHA-1). `default.xex` has to match exactly. Changed data
files, such as an updated team database, are taken as they are and listed in the report.

## Your files: `Documents\SWOSX`

| Path | Content |
|---|---|
| `SWOSX.toml` | the settings |
| `gamecontrollerdb.txt` | mappings for pads SDL does not know |
| `assets\` | the imported game files |
| `save\` | the saves, one file each (`.HIL`, `.CAR`, `.SEA`, ..., `OPTIONS.OPT`) |
| `replays\` | the match recordings (`.XRP`) and `xrp.log` |
| `logs\` | log files |
| `profile\` | ReXGlue's per-player data: the game's own save container, achievements |

The files in `save\` can be copied, shared and backed up. The port keeps them in step with the
game's own save container.

On the first start the port writes `SWOSX.toml` with every setting, each one commented and set
to its default (the same text as `dist/SWOSX.example.toml`). If Documents cannot be used,
everything stays next to the executable, and the settings are in `swos.toml` there.

## Settings

`SWOSX.toml` lists every setting with its default and a comment. To change one, remove the `#` in
front of it and set the value. The most used ones:

| Setting | Default | Note |
|---|---|---|
| `title.game_root` | empty | the game folder; empty: `Documents\SWOSX\assets` |
| `ui.fullscreen` | `true` | F11 or Alt+Enter switches; the choice is kept in `SWOSX.toml` |
| `kernel.license_mask` | `1` | full game; `0` runs the trial (CLASSIC graphics locked) |
| `hid.shared_pads` | `true` | every pad controls player 1 |
| `gpu.resolution_scale_x/y` | `1` | 2 = 2560x1440, needs a strong GPU |
| `gpu.xenos.swap_post_effect` | `fxaa` | `none` to turn off |
| `swos.auto_save` | `false` | `true`: keep every match as a dated `.XRP`, not only `LATEST.XRP` |
| `swos.keys.*` | see below | the keyboard |

Any setting also works on the command line, e.g. `swos.exe --ui.fullscreen=false`.
F4 in the game opens ReXGlue's settings overlay, and F3 its debug overlay with the fps.
A key changed in F4 applies at once and is written into `SWOSX.toml`.

Note: the overlay's own *Save* button rewrites `SWOSX.toml` without its comments.

## Controls

**Pads.** Any pad SDL knows works as an Xbox 360 pad. Pads SDL does not know need a line in
`Documents\SWOSX\gamecontrollerdb.txt` (written on the first start); see
[SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB). The file already has the
DaemonBite USB adapter for retro joysticks.

**Two-button joysticks.** As in the DOS version, the second button calls the bench in a match, and
in the menus it is B (back). Map it to `leftstick` (the left stick's click, which none of the game's
control schemes uses): the port turns it into the second fire button of the chosen scheme in a
match and into B in the menus. For example: `...,a:b0,leftstick:b1,...`.

**Keyboard.** In a match the keys are bound to the game's functions, not to pad buttons. The
game's CONTROLS screen offers three control schemes. Each one puts the functions on other pad
buttons, and the port always presses the button the chosen scheme has for that function. So
Space always saves a highlight and never shoots. The menus are always A = choose, B = back.

| `[swos.keys]` | Default | Does |
|---|---|---|
| `fire` | Ctrl | fire |
| `bench` | Shift | call the bench (ball out of play) |
| `highlight` | Space | save a highlight (in a replay) |
| `replay` | R | replay |
| `stats` | S | match statistics |
| `fire2`, `f2` | – | PC keys Right Ctrl and F2: what they do in this game is not known yet, unbound |
| `pause` | Esc | pause menu (START) |
| `up`, `down`, `left`, `right` | arrow keys | D pad |
| `menu_select` | Return, Ctrl | menus: A |
| `menu_back` | Backspace, Space | menus: B |
| `menu_x`, `menu_y` | X, Y | menus: X, Y |

Several keys go comma-separated, e.g. `fire = 'Control, A'`. The key names are ReXGlue's:
`Control`, `Shift`, `Alt`, `Return`, `Space`, `Backspace`, `Escape`, `Up`, `A`-`Z`, `0`-`9`,
`F1`-`F24`, `Numpad0`.., `Tab`, ... An empty value means no key. The keyboard always plays as
player 1. The schemes are listed in `docs/CONTROL_SCHEMES.md`.

**Window.** F11, Alt+Enter or AltGr+Enter switches between window and fullscreen.

## Recordings

Every match is written to `Documents\SWOSX\replays\LATEST.XRP` when the result screen comes up.
With `swos.auto_save = true`, each match is also kept as `replays\YYYYMMDD-HHMMSS.XRP`. The format
(`docs/XRP_FORMAT.md`) is a sibling of SWOS United's `.SRP`. Playback of `.XRP` recordings and
of the game's own `.HIL` highlights (from `save\`) in SWOS United is in the works.

## Repository layout

| Path | Content |
|---|---|
| `swos_manifest.toml` | ReXGlue codegen manifest (`setjmp`/`longjmp` addresses) |
| `src/` | program entry (`main.cpp`), hooks (`swos_hooks.cpp`) and the port's own parts (`swos_*.h`) |
| `dist/` | `SWOSX.example.toml` and `gamecontrollerdb.txt`, built into the exe and written to `Documents\SWOSX` on the first start |
| `scripts/` | SDK build, game build, launcher |
| `patches/rexglue/` | fixes to the ReXGlue SDK, applied by `scripts/build_sdk.ps1` |
| `docs/TECHNICAL_NOTES.md` | how the port was brought up, every fix explained |
| `docs/XRP_FORMAT.md` | the recording format |
| `docs/CONTROL_SCHEMES.md` | the game's three control schemes |
| `docs/GAMEPLAY_COMPARISON.md` | XBLA gameplay vs. SWOS United's AMIGA / XBOX / AMIGA60 styles |
| `third_party/miniz/` | deflate and CRC-32 (MIT) |
| `tools/` | XEX dumper, Ghidra scripts, `.XRP` tool, example-config generator, `png2ico.c` (the icon, used by the build) |

## Credits

*Sensible World of Soccer* was made by **Sensible Software** (1994-96): program code by **Chris
Chapman**, graphics by **Jon Hare** and **Stoo Cambridge**, music and sound by **Richard Joseph**,
**Alex Joseph**, **Graham King** and **Jason Page**, the soundtrack by Jon Hare, Jason Page and
Richard Joseph, vocals by **Jacks Read**.

The Xbox Live Arcade version (2007/08) was converted by **Kuju Sheffield**, part of **Kuju
Entertainment**: Mark Adamson, Stoo Cambridge, Roger Godfrey, Derek Johnson, Chris Williams, and
Mike Montgomery on the network code. It was published by **Codemasters**, which has been part of
**Electronic Arts** since 2021.

The full credits come with the game, in `data\Credits\en_credits.html`.

This port is built with the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk), whose runtime
comes from [Xenia](https://github.com/xenia-project/xenia).

## Legal

Sensible World of Soccer is a trademark of its owners. This repository contains no game code or
data. It holds only the build setup and the port's own code, which is applied to a recompilation
that you generate from a copy of the game you own.

The port's own code has no license yet: all rights reserved. You may build it and play it with
your own copy of the game. Ask before reusing the code elsewhere. `third_party/miniz` keeps its
own MIT license.
