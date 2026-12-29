# HP 64100A – DOS/64

A custom command-line operating system ("DOS/64") for the HP 64100A Logic Development System (CPU HP 5061-3011).
As of December 27, 2026: Version 1.0, verified in MAME. **Since December 27, 2026, it has been booting on actual HP 64100A hardware** via a 486-based PC using `HPDISK.COM` (HPDrive does not work; see HPDISK). `EDIT` functionality and saving files to the HPDISK drive are both operational on the real hardware.
For operation and the procedure for connecting to actual hardware, see `OS/HANDBUCH.md`. Preliminary study: `Analyse/Machbarkeitsstudie.md`.

## Rules

- System messages from the OS itself are in English and use ASCII only.
- OS user interface style: similar to DOS 6.22 / Linux. The user has granted full creative freedom during development.
- The original hard drive (HP 7945) must never be put at risk: testing is to be performed exclusively using emulated drives, with the physical hard drive disconnected from the HP-IB bus.

## Directories

| Path | Content |
|---|---|
| `OS/src/` | Kernel (`kernel.c` includes `keymap`, `io`, `hpib`, `floppy`, `fs`, and `shell`), `sys.c` (system calls for programs), `xmodem.c` |
| `OS/src/bin/` | Programs: `edit, term, recv, send, dump, format, sysdisk, basic, gpib, hwtest, snake, pacman, asteroid, tetris` |
| `OS/src/` (shared) | `format.c` (core of FORMAT and SYSDISK), `spiel.c` (games), `basrt.c` (BASIC runtime), `demo/*.bas` (placed in `\DEMO`) |
| `OS/tools/` | Compiler, disk image tool, disk emulator, MAME launcher |
| `OS/hpdisk/` | `HPDISK.COM`: Disk emulator for 486-based systems running DOS (NASM source code) |
| `OS/tests/` | Test suite `run_tests.py`, test data in `data/`, `ulivi/` = independent 9895A emulator (GPL; do not modify) |
| `OS/build/` | Intermediate build files, test disk image `hd.img`, symbol table `kernel.sym` |
| `OS/images/` | Distributable disk images (`.hpi` for HPDrive, `.imd` for ImageDisk, `.d88` for MAME floppy) |
| `Compiler/` | `hcc.exe`: C compiler for Windows (C# source code in `src/`), `include/`, `lib/`, examples, tests, and a dedicated `HANDBUCH.md` (manual) |
| `Tools/` | Study/analysis materials, `td0_to_img.py` (for reading Teledisk files), `dis5061.py` (disassembler) |

## Compiling

Prerequisites: Python 3 (tested with 3.13, standard library only) and Git Bash. 

bash OS/tools/mk.sh          # everything, approx. 2 s

Builds the kernel, all `src/bin/*.c` files, and `build/hd.img` (test disk image), and **overwrites the contents of `images/*`**. Images are verified using `mkimg.py check`.

- The `build/` directory contains only generated files and may be deleted. Test files are located in `tests/data/`.
- Individual commands: `python tools/hpc.py src/bin/x.c build/x.prg`, `python tools/mkimg.py kernel`.
- Managing files within the image (FAT): `python tools/mkimg.py ls|get|put|check IMAGE ...`, e.g., `put x.img build/x.prg=BIN/X.PRG`.

`hpc.py` is a custom cross-compiler that includes an assembler. It supports a small subset of C:
- The only data type is `int` (a 16-bit **unsigned** word). Features include `const`, arrays, `asm { }`, `interrupt`, and `export`/`import`.
- Addresses are word-based. Strings are packed (2 characters per word, most significant byte first); access them using `ldb`/`stb`.
- **No recursion** is supported; local variables are allocated statically (do not assume they are initialized to 0).
- To add a new program: create `src/bin/name.c` and include `../sys.c` (see `dump.c` for an example). `mk.sh` will include it automatically.
- To add a new system call: append it to the end of the `export` list in `kernel.c` and assign it the same number in `sys.c`.

## Test Suite

Run from the `OS/` directory. Run the full suite after any changes to the OS or the tools:

python tests/run_tests.py -b        # build and run all 53 tests (approx. 7 minutes)
python tests/run_tests.py xmodem    # run only tests containing this string in their name
python tests/run_tests.py -l        # list tests; -j N = parallel execution (default: 6)

- A return value of 0 indicates that all tests passed. In the event of a failure, disk images and console output can be found in `build/testlauf/NAME/` (in the file `ausgabe.txt`).
- Each test launches MAME using its own copies of the disk images and verifies both the screen content and the contents of the disk images from the host PC.
- To add a new test: define a function decorated with `@test` in `run_tests.py`. The `folge(...)` helper can be used to generate scripts with appropriate delays.
- If a test reports missing text, first check `ausgabe.txt` to see if the output was read too early (MAME types slowly) or if the text has scrolled off the screen.
- The `hp9895_ulivi` test occasionally fails under load with a "Disk I/O error" (as of Dec 27, 2026: 2 out of 11 runs failed; 3 out of 3 passed when run individually). This is likely due to TCP latency during a "parallel poll," though this has not been confirmed. If it fails, re-run it individually; if it still fails, the error is genuine.
- The `fremde_platte_bleibt_unberuehrt` ("external disk remains untouched") test ensures that the original disk image is protected. Never weaken or relax this test.

## Running and testing individually with MAME

Execute from the `OS/` directory. Always use a **copy** of the disk image, as the OS will write data to it. Interactive in the window: 

cp images/dos64-hd.hpi build/spiel.hpi 
python tools/run.py -w -hd build/spiel.hpi 
python tools/run.py -w -boot fd -a images/dos64-floppy.d88

Automatic (no image, script `second:action;...` in emulated time):

python tools/run.py -hd COPY "18:ver\n;20:!dump;20:!exit"

- Actions: Text (`\n` = Enter), `!dump` (screen content as text), `!snap` (screenshot saved to the directory specified by `-snap DIR`), `!KEY` (key name as defined in `Test/keys.lua`, e.g., `!SK2`, `!NEXTPG`), `!mem ADDR N` (hex), `!fault ADDR MASK` (stuck RAM bit, hex), `!boot fd|bus` (trigger boot switch, followed by `reboot`), `!exit`.
- `-mess ADDR` attaches a simulated IEEE-488 measuring instrument to the bus (class `Geraet` in `hpibdisk.py`).
- `-bus HOST:PORT` connects an external disk emulator instead of using `hpibdisk.py`.
- Options: `-hd`, `-hd2` (second disk drive, address 2), `-fd8 I1,I2` (9895A, address 1), `-a`/`-b` (internal floppy drives, D88/IMD formats), `-boot fd`, `-com HOST:PORT` (RS-232), `-log FILE`, `-speed N`.
- Prompt appears after approx. 18 s (hard disk) or 30 s (floppy disk). For SHIFT/CTRL key combinations, trigger the modifier 0.1 s beforehand. In a Bash-quoted string, a backslash within the script must be written as `\\\\`.
- Lines 0 and 25 in the dump: line 0 represents RAM preceding the screen buffer (contains garbage data, which is normal); lines 1–25 represent the screen content. - XMODEM peer: Start `python tools/xmtest.py PORT send|recv FILE` first, then use `-com localhost:PORT`.
- Afterward, verify the image from the PC: `python tools/mkimg.py check COPY`.

Pitfalls during testing:
- Parallel runs each require their own separate image file.
- MAME becomes CPU-bound during heavy disk activity (sometimes dropping below 100% speed when using `-speed 4`). This is not an OS error; simply allow sufficient time. A test terminated by `timeout` is inconclusive.
- Do not run without throttling, as TCP latency can otherwise lead to emulated timeouts.
- MAME does not write changes back to `.d88` files. Verify floppy disk contents within the same session.
- `remote488` expects a `P:xx` response to a `Q` command; otherwise, bus communication will hang.

## BASIC Compiler

- `src/bin/basic.c` runs on the HP: it performs a single pass, uses an operator stack instead of recursion, generates machine code starting from bank 0, and appends it to `BIN\BASIC.RTL` (defined in `src/basrt.c`).
- `tools/mkrt.py` builds the runtime and writes its addresses to `build/basdef.c`, which is included by `basic.c`. To add a new runtime function: register it in `rtab`, update the count `i < 70` in `main`, and `F_NAME` will be generated automatically.
- The runtime is invoked via pointers starting at `FFAA` (the table is currently full at 70 entries; to add more, decrease the `FPT` value in both files). Arguments are passed via registers A (right) and B (left). Self-test: `tests/data/bt.bas`. - GPIB commands and `GPIB.PRG` lock disk addresses (`gadr` or `disk`). Never weaken this lock.
- Games: Attribute characters (90 = inverse, 80 = normal) occupy a cell themselves and remain in effect until the next attribute character. Avoid codes from C0 upwards.

## HCC (C compiler for Windows, `CC/`)

- A full C compiler for user-created programs, independent of `hpc.py`. The kernel and `src/bin` continue to be built using `hpc.py`.
- Building: Use `CC/src/build.cmd` (requires .NET 4 `csc`, i.e., up to C# 5) or `mk.sh`. The library (`CC/lib/*.c`) is recompiled with every build; only reachable code is included in the final program.
- Pointers are byte addresses, calculated as (word address × 2) modulo 65536; bit 15 of the word address is always treated as 1. Consequently, only words 8000–FFFF are directly addressable; other banks can only be accessed via `peek`/`poke`.
- Local variables are allocated statically and overlaid based on the call graph. Only functions involved in recursion cycles (including those occurring via function pointers) save their variables onto the stack—starting from B7FF and growing downwards—using `__enter`/`__leave`.
- Support for `float` and `long` in `printf`/`scanf` is omitted if no string within the program contains a corresponding format specifier.
- If a program defines a name that already exists in the library, the library version is renamed internally to `NAME$lib` (handled by `Extern` in `parser.cs`).
- The `isdisk` function in `CC/lib/dos64.c` locks drives on the HP-IB bus. Never weaken this lock. - New system call: Use the number in `CC/lib/dos64.c` via `__syscall(nr, ...)`; use `__ws` for character strings.
- Randomized tests with different seed values: run `python CC/tests/zufall.py z.c 7 [float]`, followed by `python CC/tests/lauf.py z.c`.

## HPDISK.COM (486-based system emulating an HP 7945)

- A replacement for HPDrive. On actual hardware, HPDrive loses the 1-byte command `0D` ("Request Status"), causing the ROM to report `DISC 0 DOWN`. The exact cause within HPDrive remains unidentified.
- Countermeasures in HPDISK: Collect ISR1 bits (reading them clears them); re-read the DIR register if the host has disconnected without any reported activity (protocol identifier `D`); default power-on status set to 0 (`/Q` = 2).
- Consequently, DOS/64 never sends 1-byte commands to secondary address 5; instead, it uses `20 0D` and `20 35`.
- Building: Use `mk.sh` (requires NASM, e.g., from `C:/Programme2/nasm-*`); the output is also placed in the `images/` directory. Refer to the manual for usage and options.
- Testing without a 486 system: `tests/hpdisk_sim.py` executes the COM file within the Unicorn emulator (`tests/pylib`), using a µPD7210 model interfaced with MAME. The `-lahm` (slow) and `-stumm` (silent) flags simulate a slower PC and the loss of status bits. The model does not account for precise timing behavior.
- The `.bss` section is not zeroed out upon startup (DOS does not clear memory, so remnants from previous runs may persist). Since version 1.1.1, HPDISK clears this section itself; new variables should be defined between `bssbeg` and `bssend`. The simulator fills the memory with `A5` to reflect this.
- Differences between the actual chip and the model: After an UNT (Untalk) command, the TA (Talk Active) bit in the ADSR register remains set (ADSR becomes `0B`, as UNT corresponds to secondary address 31). Furthermore, the final DO (Data Out) signal may not occur if the host asserts ATN immediately. Therefore, the ATN wait threshold in `waitdo` must not be removed. - Backup `/B` (1.1, `backup.inc`): Chip acting as a system controller, with its own address 21; reads 128 blocks per command. This component must never issue a write command (02); `backup_platte.py` enforces this check.
- `tests/hpdisk_sim.py PORT -host` simulates the chip as a controller (`HostChip`) interacting with `tests/backup_platte.py` (a disk emulator that can simulate errors). Tests: `run_tests.py backup`. Not yet verified on actual HP 7945 hardware.
- The final byte of a received transmission remains in the chip until `tcs` has set the ATN (Attention) signal. Attempting to read the DIR (data-in register) before `tcs` has set ATN will cause the system to hang.
- Additional backup protocol indicators: S = short response from the disk (containing bytes), X = error; termination reasons: T = time limit, P = not ready.
- When using Git Bash, specify options using `-L:` instead of `/L:` (to ensure correct path conversion).
- Protocol log entry format: Tick, Type (L = command, R = read, W = write, Q = QSTAT, T = status/describe, I = identify, C = clear) + secondary address, count, termination reason (E = EOI, U = disconnected, A = next address, D = read-ahead, N = no recipient, V = full, K = keypress), ADSR (before/after), block number.

## Technical Specifications

Memory (word addresses):

| Range | Usage |
|---|---|
| 4000–7FFF | Switchable banks (PA 10): Editor text, copy buffer |
| 8010–B7FF | Currently running program |
| 9100 | Kernel load address at startup (subsequently relocated to B800) |
| B800–F9DF | Kernel (code up to E706, data up to F888; only 340 words remaining) |
| FA18 | Video memory 25 × 80 |
| FE00–FE3F | System call table; arguments 3–8 start at FE40 |
| FE48–FF5E / FF5F / FF60–FFEF | Base page (kernel) / Boot flag (0 = floppy) / Base page (program) |
| FFF0–FFFF | Interrupt vectors |

- **During loading, the boot ROM occupies addresses 9000–9004, D000–D105, FA00–FA15, and FB00–FB7F.** Do not load any data into these ranges.
- The kernel and compiler use constants stored in the ROM (base page 22–EC). The kernel verifies some of these during startup; if an unrecognized ROM is detected, it displays `??`.
- Bus boot sequence: Boot words begin at word 20h (address 1, count 1, address 2, count 2, entry point). Internal floppy boot sequence: begins at word 23h, with word 13 = 0C45, word 14 = 1234, and words 15–34 containing the checksum (sum of words 0–14). The floppy entry point is the bus entry point minus 2.
- The boot sector logic is implemented in two places: `mkimg.py boot()` and `src/format.c`. Always update both.
- File system: FAT16 (hard disk), FAT12 (floppy disk). The kernel is located in the reserved sectors, starting at 256-byte block 1. Word 127 of the kernel must be 55AA (the end of `keymap.c`).
- Addresses of kernel variables for `!mem` can be found in `build/kernel.sym`. E.g., `grep " phtmo$"`.
- AMIGO (9895A): **no DSJ between the read command and the data phase**.
- FD1791: Do not touch the I/F registers during DMA; detect the end via the DMAC.
- MAME does not emulate the watchdog. Consequently, `REBOOT` jumps directly into the ROM (0x20).