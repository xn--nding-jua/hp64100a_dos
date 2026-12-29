# CC – C Compiler running on the HP 64100A

`CC` compiles C programs directly within the DOS/64 environment, without the need for a PC. It supports the same language and library as the Windows-based compiler `hcc`. For a description of the language, data types, and `dos64.h`, please refer to: `HP64100A\CC\HANDBUCH.md`.

## Installation

`image\dos64-cc.hpi` is a copy of `dos64-hd.hpi` with the compiler pre-installed. To add it to your own disk image (first create a backup; ensure the image is not currently in use), run:

python tools\install.py D:\hp\mein.hpi

Once installed, the disk will contain `\BIN\CC.PRG` and the `\CC` directory (housing compiler phases, `INCLUDE`, and `LIB` files). The compiler searches for the `\CC` directory first on the boot drive, then on the current drive.

## Usage

EDIT HELLO.C
CC HELLO
HELLO

| Command | Effect |
|---|---|
| `CC A B C.S D.O` | Compiles and links multiple source files. If no extension is provided, `.C` is assumed; the resulting program is named after the first file. |
| `CC A NAME.PRG` | Specifies a custom program name. |
| `CC A /C` | Compiles only; leaves the `A.O` file. Can be followed later by `CC A.O B`. |
| `CC A /M` | Writes all addresses to `A.MAP`. |
| `CC A /R` | Required when functions in different files call each other; the linker will prompt for this if necessary. |
| `CC A /K` | Retains intermediate files (e.g., `CC1.TMP` …, `.O`). |
| `-DNAME=VALUE`, `-IDIRECTORY` | | Define a macro; specify an additional directory for `#include` (case sensitivity is preserved) |

Press CTRL-C to abort. Compilation proceeds until the first error; the error message specifies the file and line number. Intermediate files are created in the current directory, so ensure there is sufficient free disk space.

Duration (measured on MAME):

| Program | Compile and Link |
|---|---|
| Floating-point test (1 KB source code, includes `math.h`) | 26 s |
| Language test with 93 checks, resulting in a 16 KB program | 65 s |
| `CC4` phase of the compiler itself, resulting in a 21 KB program | 130 s |

## Limitations

- Combined program and variables: 14,320 words (same as `hcc`).
- Per function: 160 variables, 24 `goto` labels, 120 `case` labels. Per expression: 300 components. String literal: 1,022 bytes. `#include`: 5 levels of nesting. Macro: 24 parameters. If a limit is exceeded, an error message is displayed.
- Deeply nested expressions may cause the compiler to terminate with a "stack overflow." In such cases, break the expression into smaller parts and delete any remaining `CC?.TMP` files.
- `sizeof` can be used with types and simple variables within constant expressions.
- Floating-point arithmetic is not supported in constant expressions used for array bounds or `case` labels, but it is permitted in variable initializations.
- The following features are missing (as in `hcc`): bit-fields, `long long`, and the use of structures as function parameters or return values.

## Assembler (`.S`)

For implementing individual, high-performance functions. Parameters and local variables are referenced as `%0`, `%1`, etc.; the result is returned in `A` (for `long` types: `B` holds the high-order part, `A` the low-order part). 

// int twice(int x); .func twice 1          // Name, number of parameter words, optional total number of slots
LDA %0
ADA %0
RET 1

- Separated by line breaks or `;`; labels end with `:`, comments begin with `//`.
- Operands: `A B R`, `T0`–`T8`, `=5`, `=0x1F`, `=name+1` (word address), `name` (global variable), `T0,I` (indirect). `JSM name` calls a function; `WORD n` stores a word.
- Examples: `lib\rt.s` and `tests\neu3.s`.

## Structure

Memory is insufficient to hold the entire compiler at once. Therefore, the phases run sequentially, with each phase loading the next one over itself. Names and types remain stored in the memory banks.

| Phase | Source | Task |
|---|---|---|
| `CC` | `cc.c` | Command line |
| `CC1` | `cc1.c` | Preprocessor |
| `CC2` | `cc2.c` | Syntax, declarations |
| `CC3` | `cc3.c` | Type checking, constant arithmetic |
| `CC4` | `cc4.c` | Code generation |
| `CC5` | `cc5.c` | Linker: includes only used elements, overlays local variables, allocates the Base Page |
| `CCA` | `cca.c` | Assembler |

Shared components: `cc.h` (all formats), `cio.c`, `types.c`, `cc.msg` (message texts). Library: `lib\`, `include\`. ## Building and testing (on a PC)

python tools\build.py              builds everything into the `disk\` directory (requires `hcc.exe` from `HP64100A\CC`)
python tests\alle.py               runs 45 tests in the simulator; takes a few seconds
bash tests/selbst.sh disk disk2    the compiler compiles itself into the `disk2` directory
python tests\mame.py 60 examples\hello.c -- CC HELLO -- HELLO        runs in MAME, using a copy of the disk image

`tools\sim.exe` (source code `sim.cs`) executes DOS/64 programs within a Windows folder. It does not support screen memory or HP-IB.

The restriction on drive addresses on the HP-IB (`isdisk` in `lib\dos64.c`) has been retained as is and must not be relaxed.