# HCC – C Compiler for the HP 64100A under DOS/64

`hcc.exe` runs on Windows 10/11 without installation (it utilizes the existing .NET Framework 4) and generates ready-to-use `.PRG` files. The `include\` and `lib\` directories must be located alongside `hcc.exe`.

## Quick Start

```
cd C:\Claude\HP64100A\CC
.\hcc examples\hello.c -run                          Compile and launch in MAME
.\hcc examples\hello.c -disk D:\hp\dos64-hd.hpi      Copy to disk image (into the \BIN directory)
.\hcc examples\hello.c -send COM1                    Send via serial port to the HP 64100A
```

| Option | Effect |
|---|---|
| `-o NAME.PRG` | Specify a different filename (maximum 8 characters) |
| `-disk IMAGE`, `-dir \FOLDER` | Copy the program into a DOS/64 disk image (`.hpi`, `.img`). The target folder must already exist |
| `-send COMx`, `-baud N` | Send via XMODEM (default: 9600 baud, 8N1). On the HP, enter `RECV NAME.PRG` either beforehand or within 60 seconds |
| `-run` | Launch in MAME using a temporary copy of the disk image (requires Python) |
| `-I FOLDER`, `-D NAME=VALUE` | Standard compiler options |
| `-map` | Generate a list of all addresses |

The disk image must not be in use during the copy process (ensure that `HPDISK` is closed on the 486 system beforehand). To compile multiple source files, simply list them all. ## Language

C89, including commonly used features from C99 (`//` comments, declarations anywhere, `for (int i…)`, `{ .x = 1 }` initializers). Recursion, pointers, structures, `union`, function pointers, `long` types, and floating-point numbers are supported.

| Type | Size |
|---|---|
| `char` | 8 bits, **unsigned** (use `signed char` for signed) |
| `int`, `short`, pointers | 16 bits |
| `long` | 32 bits |
| `float`, `double` | Both 32 bits, approximately 7 decimal digits of precision. Calculated via software; slow. |

**Unsupported features:** Bit fields, `long long`, passing or returning structures by value (use pointers instead), `fseek`, simultaneous reading and writing of files, `setjmp`, `time`.

## Library

`stdio.h` (including `printf`, `scanf`, file I/O), `stdlib.h` (`malloc`, `qsort`, `rand`, etc.), `string.h`, `ctype.h`, `math.h`, `stdarg.h`, `stdint.h`, `stdbool.h`, `limits.h`, `float.h`, `stddef.h`, `assert.h`.

`dos64.h` provides direct access to the screen, keyboard, system time, RS-232, HP-IB, memory banks, and I/O registers. The header file is commented. Note that HP-IB functions do not accept drive addresses.

### Drawing

Since the HP 64100A is capable of displaying text only, `dos64.h` simulates a graphical display by composing "pixels" from the characters `'`, `.`, and `:`. This results in an 80 × 50 grid, where `(0,0)` is the top-left corner.

| Function | Effect |
|---|---|
| `plot(x, y)`, `unplot(x, y)` | Setting and deleting points |
| `point(x, y)` | 1 if the point is set |
| `line(x1, y1, x2, y2)` | Draws a line. Parts outside the screen area are omitted. |

Call `cls()` first. Use `vputs(column, row, text)` for text output (where row = y / 2). Example: `examples\curve.c` displays a file—created by `MEASURE`—as a curve (using the command `CURVE filename`).

## Good to know

- You may name your own functions or variables the same as those in the library (e.g., `line`), provided the corresponding header file is not included.

- **CTRL-C does not automatically terminate a C program.** In long loops, include `if (brk()) return 0;`; otherwise, if an infinite loop occurs, the only solution is to power the device off and on again.
- Total memory available for the program, variables, heap, and stack is 14,320 words (28 KB). `printf` consumes approximately 1,200 words, and floating-point support requires an additional 3,000 to 4,000 words. Large datasets can be stored in the memory banks (`bank`, `peek`, `poke`; 2 × 32 KB).
- Excessive recursion will result in a "Stack overflow." There are no bounds checks for arrays or pointers; an error could potentially overwrite the operating system. Therefore, always test new programs using the `-run` option first.
- Command-line flags such as `/X` can be accessed via `option('X')`; they do not appear in `argv`. `argv[0]` contains the name as typed by the user.
- Text files are written using CR LF line endings. For binary data, use `"rb"` and `"wb"`.
- The `-disk` command will reject names that conflict with system programs (e.g., `EDIT`, `BASIC`, etc.).

## Build and Test

`src\build.cmd` builds `hcc.exe` using the Windows C# compiler. Source files include `lexer.cs` (preprocessor), `parser.cs`, `codegen.cs`, `asm.cs`, `runtime.cs` (assembler runtime), and `main.cs`. Testing is performed using the DOS/64 test suite (`python OS\tests\run_tests.py cc_`), while individual programs can be tested using `python tests\lauf.py FILE.c`.