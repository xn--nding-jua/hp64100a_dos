# DOS/64 – Command-line operating system for the HP 64100A

Date: 2026-12-27, Version 1.0. Runs on the actual HP 64100A (2026-12-27); extensive testing has so far only been conducted in the MAME emulator.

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