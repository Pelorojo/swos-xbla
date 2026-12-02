# Replay format `.XRP` (native recordings of this port)

Every match played in this port is written to `replays\LATEST.XRP` next to the executable, and
to a dated copy `replays\YYYYMMDD-HHMMSS.XRP`, when the result screen comes up (the match
is over or was quit). `replays\xrp.log` gets a line per match start, end and file written.

`.XRP` is a sibling of SWOS United's `.SRP` (`docs/REPLAY_FORMAT_V2.md` in that tree): the same
container, and the same chunk payloads wherever the meaning is the same, so a viewer that plays
`.SRP` plays the drawn part of an `.XRP` with a different magic and nothing else. What only this
game has (its own setup, the raw pad state, its own state hash) goes into chunks of its own,
named `X...`. A `.SRP` can be made from an `.XRP` by SWOS United once it has re-simulated the
match from those chunks and found every frame as recorded.

All fields big-endian.

## Container

Header, 32 bytes:

| Off | Size | Field |
|----|----|----|
| 0 | 4 | `"SWXR"` |
| 4 | 2 | version (1) |
| 6 | 2 | flags: 1 audio, 2 seek, 4 chapters (as `.SRP`) |
| 8 | 2 | tick rate: 60 (one record per iteration of the match loop) |
| 10 | 2 | quirks: 0 |
| 12 | 2 | pitch width 0x2A0 |
| 14 | 2 | pitch height 0x370 |
| 16 | 4 | frame count |
| 20 | 2 | chunk count |
| 22 | 2 | 0 |
| 24 | 4 | CRC-32 of everything after the header |
| 28 | 4 | 0 |

Then one 16-byte directory entry per chunk: fourcc, offset, stored size, raw size. `stored ==
raw` means stored, otherwise raw deflate. A reader skips chunks it does not know.

## Chunks shared with `.SRP` (same payload)

### `META` (stored)

Exactly `.SRP`'s fixed META:

| Size | Field | Here |
|----|----|----|
| 2 | version | 1 |
| 2 | screen width | 320 |
| 2 | flags | 16 + 32 + 256 = 304 (view recorded, XBLA style) |
| 2 | view height | 256 |
| 4 | UTC time | |
| 32 | build stamp | `"SWOS XBLA port"` |
| 4 | final score | team 1, team 2 (u16 each), at the end |
| 2 | `pitchNumberAndType` | 0x825433C0 at kick-off |
| 2 | `gameMaxSubstitutes` | 0x8253B304 |
| 2 | 0 | |
| 40 | competition name | 0x8253B2B0 |
| 40 | round | 0x8253B2D8 |
| 1018 | top team | first 1018 bytes of TeamGame 0x8253A560 (the Amiga layout already) |
| 1018 | bottom team | 0x8253AC08 |

No `LBNC`/`KVAR` tails (this game has neither long benches nor kit variants).

### `FRMS` (deflated)

Per frame a 20-byte head and 6 bytes per sprite, as `.SRP`:

| Off | Size | Field | Source |
|----|----|----|----|
| 0 | 2 | sprite count | |
| 2 | 4 | camera X, 16.16, whole pixels (fraction 0) | 0x82539C50 |
| 6 | 4 | camera Y, same | 0x82539C58 |
| 10 | 2 | team 1 goals | 0x8253B4A0 |
| 12 | 2 | team 2 goals | 0x8253B4A4 |
| 14 | 2 | crowd pattern state | 0x82671AD0 |
| 16 | 2 | minute on the clock | digits 0x824F1E66 (100s), E65 (10s), E64 (units) |
| 18 | 2 | animated ad line + 1 | 0x824F1E78 |

Sprites: the sorted sprite list the sprite pass draws (count 0x82538EAC, pointers from
0x82539CC8), back to front, each sprite except the HUD (z >= 8000), images < 0 and players
already walked off (SWOS United's `Sprite_WalkedOff`): image index in SWOS United's (Amiga)
numbering = this game's DOS number - 114, world X = x - centreX, world Y = y - centreY - z, the
centre from the sprite's graphics (table at 0x824AF27C, +16 / +18).

Taken after the sprite pass (`sub_82197A68`) of each match-loop iteration (0x8216F800), never in the
instant replay or the highlights.

### `SEEK` (stored), `CHAP` (stored)

As `.SRP`: keyframes every 50 frames; chapters kind 1 (goal: team, score after it) and kind 2
(a half starts). Match events (kind 0x10 + n) are not written yet.

### `AUDI`

Not written yet (flag 1 clear: a viewer adds its own crowd). Planned: kind 4, the DOS sound
events at their call sites in this game's code.

## Chunks of this format

Iteration j of the match loop gives one record in each per-frame chunk: XSIM and XPAD hold
the state and the pads at its top (0x8216F800, before its work), FRMS the picture its sprite
pass drew. So XSIM record j + 1 is the state FRMS frame j shows, and record j is what a
re-simulation starts frame j from.

### `XPAD` (deflated) -- the input

Per iteration 2 x 12 bytes: `XINPUT_GAMEPAD` of users 0 and 1 as the game was last given them
at the top of the iteration (buttons u16, left trigger u8, right trigger u8, sticks LX LY RX RY
s16). The raw pad, not direction bits: the game makes its directions from the stick itself
(dead zone 1029, 0x824A9F2C), and a re-simulation has to do the same.

### `XSET` (deflated) -- the setup

Pieces of the game's memory as the first iteration starts. A piece list, then the pieces'
bytes in its order:

| Size | Field |
|----|----|
| 2 | version (1) |
| 2 | piece count |
| 8 each | address u32, length u32 |

| Address | Length | What |
|----|----|----|
| 0x8266B70C | 0x10 | the two TeamFile pointers of the match, the form number (0x8266B714) |
| 0x82509E50 | 2 x 684 | a friendly's two TeamFiles |
| 0x824F2120 | 0x10 | the team kicking off (0x824F2128), the team playing up (0x824F212C) |
| 0x825433C0 | 2 | pitch number and type |
| 0x8253B300 | 8 | substitutes allowed, on the bench |
| 0x82543330 | 0x50 | the competition's rules: friendly, extra time, penalties, cards |
| 0x82539C8C | 0x10 | the pads' fire counters as the menus left them |
| (pointer) | 684 each | the TeamFiles the two pointers name, when they point into the game |

### `XSIM` (deflated) -- the state, every iteration

The same piece list, then for every iteration the pieces' bytes (509 bytes a record):
Rand (key 0x824F11DE, index and seed 0x824F12FC), the tick 0x824F1D10, the clock and the
advert boards 0x824F1E60..7F, both teams' statistics and TeamGeneralInfo with the stoppage
timers and the game state 0x824F1F78..20F3, the frame counter 0x82539C0C, the camera
0x82539C4C..5B, the goals 0x8253B4A0, and `onScreen` (+84) of the 32 sprites a re-simulation
takes it from (the game decides it with its HD camera, which runs on the machine's real frame
time).

Together XSET, XSIM and XPAD are what SWOS United's `scripts/xrp_convert.py` makes its replay
rig's `.swr` from: the rig plays the match from the pads and compares Rand, the camera, the
clock, the score and the game state every frame; `scripts/xrp_verify.py` then compares every
sprite of the picture it recorded (`--record-replay`) with FRMS.

### Planned

- `XHSH` per frame a hash over this game's own match state, so this port can verify its own
  recordings.
- `XCAM` the Enhanced camera (focus 0x82671BA4 / BA8, zoom), for playback in the HD look.
- `XSND` the XACT cues the game played.
