# SWOS XBLA gameplay vs. SWOS United styles

As of 2026-11-23. XBLA values were read from the game's code (this recompilation plus Ghidra)
and the key ones confirmed with runtime hooks in a full 3-minute match. United values are from
`src/dos_gameplay.c` (`ApplyGameStyle`), `src/math68k.c`, `src/goalkeeper.c`,
`src/update_players.c`, `bin/data_json/tactics/*.json` and `docs/DOS_GAMEPLAY.md` §3, §9, §10.

## Summary

The real Xbox Live Arcade SWOS plays closest to SWOS United's **XBOX** style: the match clock,
all stoppage timers, the goalkeeper code, player movement and gravity match. It differs in ball
friction, the players' tackle and header braking, the goalkeeper reach table and the formations.

XBLA is built on the **DOS** release, runs its logic at **60 Hz**, and scales every per-frame
physics value by one global factor of **50/60**. The values it scales are the **Amiga's**, stored
as floats. **AMIGA60** is further away: it uses the Amiga goalkeepers.

## How XBLA gameplay is built

```
value per frame = int(Amiga value * 50 / fps)
```

- **Code base: DOS.** Formations, keeper reach table (0x28000..0x60000), keeper save distance 16
  and the DOS dive index come from the DOS release. The DOS physics integers (ground 13, air 4,
  gravity 3291, pitch -3/4/1) are still in the data but no code reads them.
- **Logic rate: 60 Hz.** `updateResult` runs once per frame, 58 to 60 times a second.
- **Speed factor 50/60.** `sub_820B5F00` stores `50.0 / fps` in the HUD object
  (`0x824E30C8` + 0x4DC); fps is 60.0, so the factor is 0.8333333 (read at runtime).
  The getter `sub_820AE0F8` returns 1.0 while the object does not exist.
- **Physics values: Amiga, as floats:** ground friction 16.0, air friction 10.0, tackle braking
  96.0, air braking 72.0, gravity 0.0703125 (x 65536 = 4608), pitch table -2, 2, 3, 0, 0, -1, -1.
- **Users of the factor:** eight functions: `CalculateDeltaXAndY` (players and ball),
  `UpdateBall`, three ball-trajectory predictors and three player braking routines. Timers are not
  scaled; they are hard-coded at Amiga x 1.2.

## Comparison (per logic frame)

Bold XBLA cells differ from United XBOX.

| Value | Amiga 50 | DOS 70 | United XBOX | United AMIGA60 | XBLA (measured) |
|---|---|---|---|---|---|
| Logic rate (Hz) | 50 | 70 | 60 | 60 | 60 |
| Movement deltas, players and ball | x1 | x41/64 | x50/60 (int) | x50/60 (int) | x0.8333333 (float) |
| Ball ground friction | 16 | 13 | 16 | 16 | **13** |
| Ball air friction | 10 | 4 | 10 | 10 | **8** |
| Pitch influence (7 types) | -2,2,3,0,0,-1,-1 | -3,4,1,0,0,-1,-1 | Amiga | Amiga | **-1,1,2,0,0,0,0** |
| Gravity | 4608 | 3291 | 3840 | 3840 | 3840 |
| Player braking ground / air | 96 / 72 | 96 / 72 | 96 / 72 | 96 / 72 | **80 / 60** |
| Kick speeds shot / high / normal | 2208 / 2688 / 2560 | same | same | same | same |
| Pass speeds by skill | 1792..2218 | same | same | same | same |
| Keeper code (dive index) | Amiga | DOS | DOS | Amiga | DOS |
| Keeper save distance | 24 | 16 | 16 | 24 | 16 |
| Keeper penalty distance far / near | 20 / 12 | 20 / 12 | 20 / 12 | 20 / 12 | 20 / 12 |
| Keeper reach table | 0x30000.. | 0x28000.. | 0x40000..0x78000 | 0x38000.. | **0x28000..0x60000** |
| Keeper catch height (GS_27_22) | 22 | 27 | 27 | 22 | 27 |
| Keeper loose ball (deltaZ allowed) | -0x8000..0x8000 | -0x8000..0x8000 | 0x8000 only | -0x8000..0x8000 | 0x8000 only |
| Clock (frames per game second) | 49 | 70 | 59 | 59 | about 59 |
| Kick-off / ball out / result advance / penalty / restart gate | 750/500/600/100/50 | x1.1 | x1.2 | x1.2 | 900/600/720/120/60 |
| Result banner stoppage / half time | 150 / 250 | 165 / 275 | 180 / 300 | 180 / 300 | 180 / 300 |
| Formations 4-4-2, 4-3-3, Sweep | Amiga | DOS | Amiga | Amiga | **DOS** |

Clock: the first half of a 3-minute match took 5340 in-play frames (2700 game seconds at 30 per
frame), so 59 frames per game second; 49 would give 4410 and 70 would give 6300.

## Where United XBOX differs

1. **Ball friction and pitch influence.** XBLA's `UpdateBall` (`sub_821CF9E8`) subtracts
   `int(factor x 16.0)` = 13 on the ground plus `int(factor x pitch)`, and `int(factor x 10.0)` = 8
   in the air. United keeps 16 / 10 and -2, 2, 3. At 60 Hz United's ball loses 960 speed units a
   second on the ground against 780, and 600 against 480 in the air: passes and loose balls stop
   about 20-25 % sooner than in XBLA.
2. **Player braking.** `sub_821E9490`, `sub_821E9650`, `sub_821E9928` subtract `factor x 96.0` and
   `factor x 72.0` (80 and 60). United subtracts `_kPlayerGroundConstant` 96 and
   `_kPlayerAirConstant` 72. United's sliding and diving players stop about 20 % sooner.
3. **Keeper reach table.** `ShouldGoalkeeperDive` (`sub_821CCB70`) reads the DOS table at
   `0x824A54A4`, 0x28000..0x60000; a hook read it unchanged at the title screen and every second of
   a match. United XBOX uses SWOS 2020's "XBOX GK Values" 0x40000..0x78000, which occur nowhere in
   the XBLA binary, so its keeper dives for shots the XBLA keeper lets pass. The size of the effect
   in play was not measured.
4. **Formations.** The tactics block from `0x824A8009` is byte-identical to United's
   `442_dos.json`, `433_dos.json`, `Sweep_dos.json` and `343_dos.json`. United XBOX selects the Amiga
   set. Per `docs/TACTICS_POSITION_VALUE.md` this also changes player prices and skill nibbles.
5. **Rounding.** XBLA multiplies by the float 0.8333333 and truncates; United computes
   `x * 50 / 60`. Multiples of 6 end one lower in XBLA (92160 gives 76799, not 76800): not
   bit-exact, which matters only for replays and netplay determinism.

## Where United XBOX already matches

- Gravity 3840 (`int(0.8333333 x 0.0703125 x 65536)`, subtracted from `deltaZ`, then `| 1`).
  `deltaZ` itself is not scaled in either, so balls climb about 20 % higher than on the Amiga.
- Movement deltas x50/60 for players and the ball (`UpdateBall` calls the scaled
  `CalculateDeltaXAndY`, `sub_821742E8`), apart from the rounding above.
- Clock 59; timers at Amiga x 1.2: kick-off 900, ball out 600, result advance 720, penalty 120,
  restart gates 60, half time 840, game over 1800, players leaving 300, result dismiss 420,
  result banner 180 / 300.
- DOS keeper code (`tick & 0xF`, minus 1, floored at 0), save distance 16, catch height 27,
  penalty distances 20 / 12.
- Loose ball: XBLA tests `deltaZ == 0x8000` (`sub_821EBBF8`), exactly SWOS 2020's "sign fix"
  window [+0x8000, 0x8000].
- Kick and pass speeds unscaled in all three; SWOS 2020's x1.2 kick boost is disabled and XBLA has
  none.

## XBLA-only behaviour

- **Result panel that ignores restarts.** The original hides the result when the restart is taken
  (the restart code negates `resultTimer`). XBLA does too, but draws its own HUD panel that gets
  `timer / 60` seconds once and counts them down itself (`sub_820B3890`, `sub_820AD328`), so it
  hangs up to 3 s (5 s at half time) into live play. Fixed in this port (`src/swos_hooks.cpp`).
- **Extra stoppage timers:** `stoppageEventTimer` 100 for state 29 (first half ended) and 150 for
  state 30 (game ended), in `sub_821D0B08` / `sub_821D0BE0`.
- **Dead DOS constants** (13, 4, 3291, -3/4/1) without any code reference.

## Recommendations for SWOS United

To make XBOX play like the real game (or as a separate "XBLA" style, which keeps online
compatibility with existing XBOX players):

1. Ball friction: ground 13, air 8, pitch table -1, 1, 2, 0, 0, 0, 0.
2. Player braking: `_kPlayerGroundConstant` 80, `_kPlayerAirConstant` 60.
3. Keeper reach: the DOS table 0x28000..0x60000.
4. Formations: `TacticsData_SelectRelease(1)`.
5. Optional, for bit-exactness: `(int32_t)((float)delta * (50.0f / 60.0f))`.

Keep gravity 3840, clock 59, the x1.2 timers, the DOS keeper code, save distance 16, catch height
27 and the 0x8000 loose-ball test. A new constant set needs a NETPLAY_COMPAT bump and a style id in
recordings, as XBOX, AMIGA60 and MOON had.

## Not verified yet

- Last-minute counter (endGameCounter), bench and substitution delays.
- Initial `deltaZ` of shots, headers and high balls.
- AI decision tables (pass and shot chances).
- The keeper table's effect on the save rate in play.
- Whether a 50 Hz video mode changes the factor to 1.0 (measured at 60 Hz).
- The seconds accumulator itself (the clock was derived from frame counts).

## XBLA addresses

| Address | What | Original name |
|---|---|---|
| `sub_821CF9E8` | ball update: friction, pitch, gravity | UpdateBall |
| `sub_821742E8` | direction and movement deltas, scaled | CalculateDeltaXAndY |
| `sub_821CCB70` | keeper dive decision | ShouldGoalkeeperDive |
| `sub_821EBBF8` | keeper AI, loose ball, catch height | goalkeeper in update_players |
| `sub_82179F90` | result display and timer | updateResult |
| `sub_8218C9C8` | stoppage timers, kick-off wait, ball out | game timers |
| `sub_820AE0F8` / `sub_820B5F00` | speed factor getter / setter | XBLA only |
| `sub_820B3890` / `sub_820AD328` | HUD result panel start / countdown | XBLA only |
| `0x824A5560`..`0x824A5578` | floats 16.0, 10.0, 96.0, 72.0 | friction constants |
| `0x824A55B0` | pitch influence floats | kPitchBallSpeedInfluence |
| `0x824A55D0` | gravity 0.0703125 | gravityConstant |
| `0x824A54A4` | keeper reach table | dseg_11061B |
| `0x824A5508` / `550C` / `5510` | keeper save distance 16, penalty 20 / 12 | kKeeperSaveDistance |
| `0x824A5674` / `567C` / `5684` | kick speeds | — |
| `0x824C3600` / `0x824C3520` | player speeds / pass speeds | kPlayerSpeedsGameInProgress |
| `0x824A8009`.. | formations, DOS set | tactics |
| `0x824F20F0` / `0x824F20EC` | gameState / gameStatePl | — |
| `0x824F20F8` | stoppageEventTimer | — |
| `0x824F20E4` / `0x824F20E8` | stoppageTimerTotal / Active | — |
| `0x82543858` | resultTimer | — |
| `0x824E30C8` | pointer to the XBLA HUD object | XBLA only |
