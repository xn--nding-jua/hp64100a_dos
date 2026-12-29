# DOOM and MEGADEMO for the HP 64100A (DOS/64)

Both programs are written in C and compiled using `hcc.exe`. Tested in MAME; **not yet tested on the actual hardware**.
Requires 128 KB of RAM (tables are stored in banks 4000–7FFF).

| File | Content |
|---|---|
| `DOOM.PRG`, `doom.c` | Game with custom level and graphics (does not use original game data) |
| `MEGADEMO.PRG`, `megademo.c`, `quad.inc` | Nine demo effects (`quad.inc` contains a precomputed tunnel table) |
| `doom.png`, `megademo.png` | Screenshots taken from MAME |

## Launching

```
cd C:\Claude\DOS64_Tools\demos
C:\Claude\HP64100A\CC\hcc doom.c -run                    Launch in MAME
..\hcc doom.c -disk D:\hp\dos64-hd.hpi                   Copy to disk image
..\hcc doom.c -send COM1                                 Send via serial port (on HP: RECV DOOM.PRG)
```

The `-run` option only works with the `hcc` executable located in the `HP64100A\CC` folder, as it needs to access the `..\OS` directory.

## DOOM

| Key | Action |
|---|---|
| Arrow keys | Move, turn |
| SHIFT + arrow keys | Run |
| Z, X | Strafe (sidestep) |
| Spacebar | Shoot |
| E or RETURN | Open door, activate switch |
| 1, 2 | Pistol, shotgun |
| M | Map |
| D | Half resolution (approx. one-third faster) | | F | Display frames per second |
| Q | Quit |

Objective: Find the blue key, open the blue door in the courtyard, and press switch `X` at the end.

Features: Rooms with varying floor and ceiling heights, stairs, windows, doors, an elevator, a skybox, "Nukage" (toxic waste), flickering lights, two types of enemies, fireballs, exploding barrels, items, a status bar with a face, and a map.
Not included: WAD files, slanted walls, music, save functionality, or additional levels.

Speed ​​in MAME: 2.5 to 5 frames per second (fps); 3.3 to 6.5 fps when using the `D` key. According to HWTEST, the actual hardware is approximately 10% slower than MAME.

## MEGADEMO

`MEGADEMO` displays the entire sequence (approx. 2.5 minutes), while `MEGADEMO 4` shows only part 4. Spacebar = advance, S = toggle sound, Q = quit.

**Note:** In the Plasma, Tunnel, Rotozoomer, and Interference segments, the entire screen flashes briefly every 2.5 seconds.

| No. | Effect | Frames per second (MAME) |
|---|---|---|
| 1 | Starfield with logo | 23 |
| 2 | Plasma | 39 |
| 3 | Filled 3D cube | 10 |
| 4 | Tunnel | 39 |
| 5 | Rotozoomer | 22 |
| 6 | Fire | 12 |
| 7 | Interference rings | 27 |
| 8 | Voxel landscape | 8 |
| 9 | Sine-wave scrolling text | 39 |

## How it works

- **Surfaces in text mode:** Inverted space characters are rendered with a consistent half-brightness level. The attribute character itself occupies a (black) cell; it therefore sits precisely on the edges, defining the outlines there.
- **One-byte flash:** An attribute remains in effect until the next one appears. Thus, the character in the top-left corner inverts the entire screen.
- **No multiplication in the CPU:** Calculated as `a*b = (a+b)²/4 − (a−b)²/4` using a table of squares. Projections, reciprocals, and textures are also handled via tables.
- **Deliberately avoided:** Reprogramming the 8275 display controller (e.g., to change the row height). Doing so would alter the refresh rate and could potentially strain the monitor of the original hardware.