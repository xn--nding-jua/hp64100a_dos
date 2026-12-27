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
| `Tools/` | Study/analysis materials, `td0_to_img.py` (for reading Teledisk files), `dis5061.py` (disassembler) | ## Compiling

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