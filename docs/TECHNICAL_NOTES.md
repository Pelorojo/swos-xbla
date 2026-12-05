# Technical notes

How the port was brought up, and what each non-obvious setting or hook is for.

## The executable

- `default.xex`: XEX2, retail AES-encrypted, LZX ("normal") compressed. Title ID 58410869,
  XDK 2.0.6132, original PE name `SWOS2007.exe`, file time 2007-12-20.
- Image base 0x82000000, size 0x710000, entry 0x82214FE0. `.text` 0x82090000, 0x3F50EC bytes;
  `.pdata` lists 9495 functions and covers 0x3B4B30 bytes of `.text`.
- 211 imports. Direct3D is linked statically and drives the GPU ring buffer (`Vd*`, `VdSwap`), so
  the port needs Xenos GPU emulation, which the ReXGlue runtime provides (from Xenia). Audio goes
  through XMA (`XMACreateContext`), saves through `XamContent*`.
- `data/box` holds the original DOS SWOS 96/97 files; `data/grafs/{original,enhanced}` the DDS
  graphics; `data/fx` HLSL source; `data/Audio` XACT banks.

## Codegen

ReXGlue's codegen needs nothing beyond the generated manifest except two addresses:

| Key | Value | Why |
|---|---|---|
| `setjmp_address` | 0x82479FC0 | CRT `setjmp`, 7 call sites |
| `longjmp_address` | 0x82479CA0 | CRT `longjmp`, 18 call sites |

The built-in libjpeg (`first_marker` 0x822681D8, `next_marker` 0x82268050, `read_markers`
0x822682C0) leaves through `error_exit` with `longjmp` while the game loads. Without the two
addresses the guest registers come back corrupted and the boot crashes in `read_markers` reading
guest address 0x1A4 (`r31` = 0).

ReXGlue finds everything else by itself, including 28 functions in `.pdata` gaps and a
short-offset jump table with a `nop` before its `bctr` at 0x82342720 (16 entries, index in r24),
which XenonAnalyse misses.

## Runtime settings (`dist/SWOSX.example.toml`, active in the first `SWOSX.toml`)

- `kernel.license_mask = 1`. ReXGlue defaults to 0, which makes the game run as the trial: the
  menu shows UNLOCK FULL GAME and GAME GRAPHICS is locked to ENHANCED.
- `hid.shared_pads = true`. SDL can enumerate more devices than pads (here three), and the game
  listens to user 0 only. Set false and order your pads for two-player matches.
- `gpu.resolution_scale_x/y`. 1 runs at a locked 60 fps on a GTX 1050 Ti; 2 drops to 42 fps on
  both the D3D12 and the Vulkan backend. CLASSIC graphics are pixel art and gain nothing from it.
- Missing `enhanced\border.dds` and `original\furn.dds` in the log are normal: the game probes
  both folders.

## Hooks (`src/swos_hooks.cpp`)

### Result panel closes when play resumes

The original game hides the result (teams, score, scorers) the moment play restarts: the restart
code negates `resultTimer` (0x82543858) and `updateResult` (`sub_82179F90`) hides it. XBLA keeps
that, but draws its own HUD panel on top. When the result is shown, `updateResult` calls
`sub_820B3AB8` -> `sub_820B3890` on the HUD object (pointer at 0x824E30C8), which stores
`timer x 1/60` seconds at +2708; `sub_820AD328` counts that down per frame and clears the active
flag at +2712 only when it reaches zero. Nothing tells the panel that play resumed, so it hung up
to 3 s (5 s at half time) into live play after every stoppage.

The hook runs after `updateResult`: while `gameState` (0x824F20F0) is 100 (in play) and the panel
is active, it sets the time to 0 and the flag to 0, exactly what `sub_820AD328` does when the time
runs out, so the panel slides out with its normal animation. During a stoppage nothing changes.

Game states seen: 21 before kick-off, 0 waiting for kick-off, 1-20 restarts, 29 first half ended,
23 going to half time, 30 game ended, 100 in play.

## Saves

ReXGlue stores all content of profile `B13EBABEBABEBABE` in one container next to the exe:
`user/B13EBABEBABEBABE/58410869/00000001/user.dat/user.dat` (options, highlights). Achievements:
`user/achievements/58410869.toml`.

## Building notes

- The ReXGlue SDK build needs `-j 4` or less on 16 GB: more parallel clang processes fail with
  `LLVM ERROR: out of memory`, which shows up as a clang crash `0xC000001D` at a `ud2`.
- After adding or removing a file in `src/`, run `scripts/build.ps1 -Reconfigure`: codegen records
  the hook sources as dependencies.
- A Visual Studio update can remove the Clang component; the build then fails with
  `CreateProcess failed`. Re-add *C++ Clang Compiler for Windows* in the installer.

## Analysis limits

REA (and other tools without Xbox 360 support) cannot load the image: the PE machine is 0x1F2,
there is no raw PowerPC mode, and a GameCube DOL wrapper is capped below 0x81800000. Ghidra
(`PowerPC:BE:64:64-32addr`) works with the scripts in `tools/ghidra`.
