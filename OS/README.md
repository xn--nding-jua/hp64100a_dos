# DOS/64 – Command-line operating system for the HP 64100A

Date: 2026-12-27, Version 1.0. Runs on the actual HP 64100A (2026-12-27); extensive testing has so far only been conducted in the MAME emulator but system boots on real machine and works well so far.

## 1. Try it out immediately (on a Windows PC)

cd C:\Claude\HP64100A\OS
copy images\dos64-hd.hpi build\spiel.hpi
python tools\run.py -w -hd build\spiel.hpi

After about 20 seconds, the `C:\>` prompt will appear. Always work with a copy, as DOS/64 writes data to the image file.
Booting from a floppy disk: `python tools\run.py -w -boot fd -a images\dos64-floppy.d88` (MAME does not save changes made to `.d88` files).

## 2. Operation

| Command | Purpose |
|---|---|
| `DIR` / `LS` `[path] [/W]` | List files |
| `CD`, `MD`, `RD` | Change, create, or remove a directory |
| `TYPE` / `CAT`, `MORE` | Display text; display text one page at a time |
| `COPY` / `CP`, `DEL` / `RM`, `REN` / `MV` | Copy, delete, rename, or move files (supports `*` and `?` wildcards) |
| `ATTRIB +R file` / `-R` | Set or remove write protection |
| `DF [d:]`, `DRIVES`, `MEM`, `VER` | Show free space, drives, memory, and version |
| `DATE dd.mm.yyyy`, `TIME hh:mm` | Set clock (no hardware clock module: must be reset after every startup) |
| `ECHO`, `PAUSE`, `REM`, `CLS`, `HELP`, `REBOOT` | as familiar from DOS |
| `EDIT file` | Editor, up to 65,000 bytes; functions assigned to softkeys, `SK8` = exit |
| `TERM` | Terminal; `SK1` = echo, `SK2` = log to file, `SK8` = exit |
| `RECV file`, `SEND file` | Receive/send file via XMODEM |
| `RECV /T file`, `SEND /T file` | Plain text (reception ends with CTRL-Z) |
| `DUMP file` | Hexadecimal display |
| `FORMAT d: [/S] [/Q]` | Prepare storage medium; `/S` = make bootable (afterwards, copy the `\BIN` directory). Internal floppy disks are physically formatted and verified (approx. 1.5 minutes); `/Q` only creates the file system |
| `SYSDISK d: [/Q]` | Create a bootable system disk from the running system: formats the disk, then copies the system and all programs (approx. 2.5 minutes) |
| `BASIC file` | BASIC compiler; converts `file.BAS` into the program `file.PRG` (see section 3) |
| `GPIB` | HP-IB viewer (see section 4) |
| `HWTEST` | Hardware test (see below) |
| `SNAKE`, `PACMAN`, `ASTEROID`, `TETRIS` | Games: arrow keys; spacebar = pause, fire, or drop; `Q` = exit |

`command > file` and `>> file` redirect the output. `*.BAT` files are batch files; `AUTOEXEC.BAT` runs at startup.
Arrow keys recall previous lines; `CTRL-C` or `RESET` aborts the process. **Drives:** `A:` and `B:` are internal 5¼" drives (246 KB free); from `C:` onwards, all drives are connected via the HP-IB interface: CS/80 disk drives (HP 7945, 55 MB) and the HP 9895A.
Filenames follow the 8.3 format; the file system is a genuine FAT12/FAT16 implementation.

**Exchanging files without a serial connection:** Use `python tools\mkimg.py put IMAGE file=TARGET`. The same applies to `get`, `ls`, and `check`.

**Serial:** The baud rate and format are configured via the rear-panel switches S4/S5. XMODEM requires **8 data bits, no parity**.

### HWTEST

Selecting `0` runs all automated tests (taking approximately 1.5 minutes), covering RAM, ROM, CPU, RS-232, HP-IB, and disk drives. Individual tests are also available for the keyboard, display, beeper, and floppy drives.

- **RAM:** Covers both banks, including program, system, and video memory. In the event of an error, the suspect chips are identified (based on the HP service manual; always verify the actual hardware configuration before replacing any components).
- **RS-232:** Utilizes built-in test relays; no external plug is required. Please disconnect any attached devices beforehand.
- **Floppy Drives:** Option `7` performs a read-only test and measures the rotational speed (target: 300 rpm). Option `8` **erases the floppy disk** (a confirmation prompt is displayed first).
- **Disk Drives:** Tested via read-only operations.
- **CPU Speed:** 100% corresponds to an authentic HP 64100A running at 50 Hz (measured on December 27, 2026). MAME reports approximately 112%.

## 3. BASIC Compiler

Write your source code using `EDIT`, then use `BASIC` `NAME` translates the code into machine code, and `NAME` launches the finished program. Examples can be found in `\DEMO`.
Case sensitivity does not apply; multiple statements are separated by `:`. Line numbers are only required if you intend to jump to them. `CTRL-C` terminates loops.

| Category | Scope |
|---|---|
| Numbers | Integers only, from -32768 to 32767; hexadecimal format: `&HFF`. Overflows are not reported. |
| Text | `A$`, maximum 79 characters; concatenate using `+`, compare using `= <> < > <= >=`. |
| Arrays | `DIM A(20), B(5,6), N$(10)`; indices start at 0; if `DIM` is omitted, the range is 0 to 10. |
| Arithmetic | `+ - * / MOD`, `AND OR XOR NOT`; comparisons return -1 or 0. |
| Control Flow | `IF … THEN … ELSE` (supports multi-line structures with `ELSEIF`, `ELSE`, `END IF`); `FOR … TO … STEP`, `NEXT`; `WHILE`, `WEND`; `GOTO`, `GOSUB`, `RETURN`, `ON … GOTO/GOSUB`; `END`, `STOP`. |
| I/O | `PRINT` (supports `;`, `,`, `TAB(n)`), `INPUT`, `LINE INPUT`, `CLS`, `LOCATE row,col`, `BEEP`, `INKEY$`, `KEYDOWN(key_code)`. |
| Files | `OPEN n$ FOR INPUT/OUTPUT/APPEND AS #1` (up to `#4`); `PRINT #1`, `INPUT #1`, `LINE INPUT #1`, `EOF(1)`, `CLOSE`. |
| Data | `DATA`, `READ`, `RESTORE` (always resets to the beginning). |
| Functions | `ABS`, `SGN`, `SQR`, `RND(n)` (returns a value from 0 to n-1), `LEN`. ASC VAL CHR$ STR$ HEX$ UCASE$ LEFT$ RIGHT$ MID$ INSTR STRING$ TIMER PEEK` |
| GPIB | see below |
| Other | `RANDOMIZE`, `

**GPIB in BASIC** (as in HP BASIC):

| Statement | Purpose |
|---|---|
| `OUTPUT 9;"F2";N` | Sends text and numbers to address 9, followed by CR LF. A `;` at the end omits the CR LF. |
| `ENTER 9;A$` | Reads a response (up to 79 characters). For multiple targets—e.g., `ENTER 9;A$,B`—values ​​are separated by commas. |
| `SCALE(A$,3)` | Converts a measured value into an integer multiplied by 10³: `+1.234E+00` becomes 1234. |
| `DEC$(V,3)` | The inverse, for output: 1234 becomes `1.234`. |
| `TRIGGER 9`, `CLEAR 9` | Triggers a measurement; resets the device. |
| `SPOLL(9)`, `SRQ` | Queries the status byte; returns -1 if a device is requesting service. |
| `TIMEOUT 5` | Sets a maximum wait time of 5 seconds for a response (default is 3). |
| `ON ERROR RESUME NEXT`, `ERR` | Continues execution in the event of an error. `ERR` returns the most recent error code: 1 = no response, 2 = cannot open file, 3 = number too large. Reset using `ON ERROR GOTO 0`. |

BASIC rejects disk drives connected to the bus ("GPIB address is a disk drive"). `\DEMO\MEASURE` is a pre-built data logger.

There is no support for floating-point numbers, subroutines with parameters, or `PRINT USING`. A program has approximately 23 KB of space available for code and data.

## 4. GPIB Viewer

`GPIB` launches a dedicated command line. In this mode, the HP 64100A acts as the bus controller.

| Command | Purpose |
|---|---|
| `SCAN` | Scan addresses 0–29 (Identify and Serial Poll; takes up to approx. 20 seconds) |
| `READ n`, `WATCH n` | Read a message; monitor messages continuously |
| `WRITE n text`, `QUERY n text` | Send a command; send a command and read the response (e.g., `QUERY 9 *IDN?`) |
| `POLL n`, `TRIG n`, `CLEAR n` | Query status byte; trigger; reset device |
| `HEX`, `EOL`, `QUIT` | Hexadecimal display; append CR LF (on/off); exit |

Devices are detected, but never read from or written to. The program does not display traffic occurring between other devices;
furthermore, some devices may not respond to `SCAN` but can still be accessed using `READ` and `WRITE`.

## Operation with Real Hardware

### HPDISK.COM – Disk Emulator for the 486

Located in `images/`; runs on 386-based systems or higher under pure DOS (including Windows 95’s "Restart in MS-DOS mode"), requiring no additional drivers.
Emulates an HP 7945 drive using a card equipped with an NEC µPD7210 controller. Start HPDISK first, then power on the HP 64100A. **Press ESC to exit.**

| Option | Meaning |
|---|---|
| `/P:2B8` | I/O address of the card, in hexadecimal (default: 2B8) |
| `/A:0` | HP-IB address, 0–7 (default: 0) |
| `/R` | Read-only mode; the image file remains unchanged |
| `/L:file` | Write a log (triggered after 1 second of inactivity or upon pressing ESC) |
| `/Q` | Report power-on status as a real disk would (for testing purposes only) |
| `/B` | Backup: read real harddisk-drive into image-file (see below) |

The HP 64100A writes directly to the image file, so please use copies. Do not power off the computer before exiting HPDISK by pressing ESC.

#### Backing up a physical disk (`/B`, from version 1.1 onwards)

HPDISK ORIGINAL.HPI /B /L:BACKUP.LOG

1. **Disconnect the HP 64100A from the bus** (remove the cable). Only the 486 PC and the HP 7945 should be connected to the bus, as the 486 PC now acts as the controller itself.
2. If the GPIB card has a "System Controller" switch or jumper, it must be enabled. Remember to reset it afterward for emulation purposes.
3. Power on the disk drive, allow it to spin up, and then execute the command. The `/P:` and `/A:` parameters function as described above; here, `/A:` refers to the address of the disk drive. **Press ESC to abort.**

- HPDISK issues only read, status, and reset commands. There is no write functionality in this part of the program.
- Existing files are never overwritten. The available disk space (approximately 55 MB) is checked beforehand.
- Read errors: The affected section is retried block by block, with up to 4 attempts per block. If a block remains unreadable, its block number is reported, and the corresponding space in the image file is filled with zeros.
- A successful backup is indicated by the message "Backup complete: 55508992 bytes" with no mention of "UNREADABLE BLOCKS." Return codes: 0 = no errors, 1 = aborted, 2 = completed with unreadable blocks.
- The HP-IB interface lacks a checksum mechanism. Therefore, perform the backup twice and compare the results using: `FC /B ORIGINAL.HPI ZWEITE.HPI`.
- If you encounter "No answer" or "cannot take control," check the cables, the address, and the card's switch settings. The log file (`/L:`) records every command issued and every response received. **Stage 4 – Floppy Disk (optional):** Use ImageDisk to write `dos64-floppy.imd` onto a formatted or blank 5¼" DD (double-density) floppy disk
(35 tracks, 2 sides, 16 × 256 bytes) and set the rear-panel switch to boot from the internal drive.
Alternatively, on the HP unit itself, use the `SYSDISK A:` command—this also works with brand-new or PC-formatted disks. Use **only DD (360 KB) floppy disks**; HD (1.2 MB) disks are magnetically unsuitable for these drives.

**Do not reconnect the original disk until a verified backup exists.** DOS/64 will not touch foreign media
(it will report "Not a DOS/64 disk"). The only exception is the `FORMAT` command: it will issue a warning regarding the HP system and require you to enter `YES`.

## Known Limitations

- Only one program can run at a time, with a maximum size of 28 KB. No multitasking.
- Supports ASCII only; no special characters (umlauts, etc.).
- The editor becomes sluggish with large files: jumping to line 890 in a 62 KB file takes 2 to 4 seconds.
- The `FORMAT` command only performs physical formatting for internal 5¼" floppy disks; it does not support 8" floppy disks or hard drives.
- The editor and the `COPY` command utilize switchable memory banks. If the physical hardware has less RAM than the MAME emulation, these banks will be the first to fail.
- HP development tools (assemblers, emulation software) only function on the original hardware.

## Structure

- `src/` Kernel and programs
- `tools/hpc.py` Compiler
- `tools/mkimg.py` Disk images
- `tools/hpibdisk.py` Disk emulator for MAME
- `tools/mk.sh` Builds everything (Git Bash)
- `tests/run_tests.py` Verifies everything in MAME (approx. 7 minutes)
- `images/` Finished disk images
- `build/` Intermediate build files.

Custom programs: use the C compiler `hcc.exe` for Windows; see `..\CC\HANDBUCH.md`.