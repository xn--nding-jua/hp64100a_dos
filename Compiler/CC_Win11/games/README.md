# MOTH RAID and QUARRY for the HP 64100A (DOS/64)

Two standalone text-mode games (80 × 25) written in C and compiled using `hcc.exe`. They feature original characters, levels, and titles—not clones of existing games.
Tested in MAME; **not yet tested on actual hardware**. Memory banks 4000–7FFF are not used, meaning the games will run with either 128 KB or 64 KB of RAM.

| File | Content |
|---|---|
| `MOTHRAID.PRG`, `mothraid.c` | Swarm-style shooter |
| `QUARRY.PRG`, `quarry.c` | Game involving a ball, a paddle, and rocks |
| `screen.inc` | Shared screen output module (included by both games) |
| `mothraid.png`, `quarry.png` | Screenshots taken from MAME |

## Compiling and Running

```
cd C:\HP64100A\games
C:\HP64100A\CC\hcc mothraid.c -run                Run in MAME
..\hcc mothraid.c -disk D:\hp\dos64-hd.hpi        Copy to disk image
..\hcc mothraid.c -send COM1                      Send via serial port (on HP: RECV MOTHRAID.PRG)
```

For the second game, substitute `quarry.c`.

## Controls (both games)

| Key | Action |
|---|---|
| Left/Right arrow or Z/X | Move |
| Spacebar | Fire sparks (hold for rapid fire) / Launch ball |
| P | Pause |
| S | Sound on/off |
| F | Display frames per second | | Q, ESC, or CTRL-C | Quit |

## MOTH RAID

At night, moths attack the five lanterns of a village. Individual moths break away from the swarm and dive toward a lantern (−2 brightness); their dust also dims the lanterns (−1). The game is lost if all lanterns go dark or if the cart is struck three times.

- Points: 10, 20, or 30 (armored, requires two hits); points are doubled during a dive. At the end of the night, points are awarded for the remaining light.
- Every fourth night, the Queen appears.
- Power-ups that fall from above: `(O)` Oil for the dimmest lantern, `(T)` Double Sparks for 12 seconds, `(F)` Flare that targets all moths currently in a dive.

## QUARRY

Clear away rock using an explosive ball; the cart catches the debris. The point of impact on the cart determines the angle. There are eight levels, after which the game restarts at a higher speed.

- Earth requires 1 hit, stone 2, ore 3; rock supports (`XXXXXX`) can only be destroyed by TNT.
- `!TNT!` destroys all adjacent blocks, including other TNT.
- Crystals drop tools: `W` (wide cart), `S` (slower ball), `D` (drill), `M` (three balls), `N` (net—saves the player once), `+` (additional cart).

## Technical Details

- The image is rendered in a buffer, and only modified lines are copied, which prevents flickering.
- Speed ​​in MAME: MOTH RAID runs at 20–38 frames per second, QUARRY at 31–50. According to HWTEST, the original hardware is approximately 10% slower. Game speed is tied to the system clock, not the frame rate. - Memory: approximately 7,100 out of 14,320 words in each case.
- The best performance record remains valid only until the session ends; it is not saved to disk.