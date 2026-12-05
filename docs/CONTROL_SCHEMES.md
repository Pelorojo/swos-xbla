# The game's control schemes (read 2026-12-03)

The match is controlled through PC key codes: a table per player at 0x82491200 + player * 504,
18 entries of 28 bytes (+0 PC key code, +4 pad button mask, +8 stick direction, +12 key char).
The CONTROLS screen picks one of three schemes per player: `sub_820AA508(obj, player, scheme)`
stores it at obj + (669 + player) * 4 and copies that scheme's 18 pad masks into +4 of the entries
(scheme 0 at 0x82491128, 1 at 0x82491170, 2 at 0x824911B8). Only the match uses this; menus are
always A = choose, B = back.

| # | PC key (char) | function | scheme 0 | scheme 1 | scheme 2 |
|---|---|---|---|---|---|
| 0-3 | arrows | move | D pad | D pad | D pad |
| 4 | Right Shift | fire | A | B | RB |
| 6 | R | replay | BACK | BACK | X |
| 10 / 11 | PgUp (I) / PgDn (Q) | call the bench, player 1 / 2 (verified: a match played by hand and recorded, bench called with RB) | RB | RB | Y |
| 13 | S | statistics | Y | Y | A |
| 14 | Space | save highlight (in a replay) | B | X | B |
| 15 | Right Ctrl | second fire button of the PC version; what it does in this game is not known yet (not the bench) | LB | LB | LB |
| 17 | F2 | ? | RS click | RS click | RS click |

Entries without a pad button: 5 (P), 7 (H), 8 (F9, C), 9 (F10, D), 11 (PgDn, Q), 12 (Esc), 16 (F1).
Player 1's table at the first pad read (before a scheme was chosen for it) is not exactly one of
the three.

Amiga / DOS (SWOS United's game_loop.c, from the Amiga code): a highlight is saved only with the
Space key, in a match or a replay; fire ends a replay. No joystick button saves one.

The port's keyboard ([swos.keys], src/swos_keys.h) binds keys to these functions and presses the
pad button player 1's table has for them at that moment, so a key does the same in every scheme
(tested 2026-12-03 with each scheme's masks copied in as the game does).
