# DOS/64 for the HP64100A Logic Analyzer from 1979

I'm a fan of retro-computing, so I developed a DIY BIOS for the Behringer DDX3216 audio-mixing console in 2026 to boot FreeDOS 1.4 and finally MS-DOS 6.22. But in march 2026 I was able to get a development-system officially published in 1979: the HP64100A Logic Analyzer

![alt_text](Doc/HP64100A.jpg)

The system was booting fine using the external hard-disk, but the original operating-system is... well... special. It has nothing to do with the DOS/Linux-command-line we are used to. Since march the system was sitting in a corner. But in december 2026 I asked Claude Code if it is possible to create an alternative operating-system using only the service-manual, the available operating-system disks and the publically available information. Claude implemented a disassembler for the binaries, investigated the hardware and used the emulator-software "MAME" to develop an alternative disk-operating-system for the HP64100A, which is now called DOS/64.

## Booting the system and available applications

I used a 486 DX4-100 system with an GPIB-ISA-card to emulate the created harddisk-image:

![alt_text](Doc/EmulatedDisk.jpg)

The system boots straight into the shell of DOS/64 using GPIB and offers some applications like an editor:

![alt_text](Doc/Editor.jpg)

and games like Pacman and Tetris:

![alt_text](Doc/Pacman.jpg)

![alt_text](Doc/Tetris.jpg)

## C-Compiler for Windows

Additionally to the few games and the editor the system has a Basic-Interpreter that allows compiling basic-programs into native binaries for the HP5061-3011 CPU.

* Language: Standard C, including recursion, pointers, structures, `long` types, and floating-point numbers. Notable omissions include bit fields, `long long` types, and the ability to pass structures as function parameters.
* Library: Includes support for `printf`, `scanf`, file I/O, `malloc`, string manipulation, and mathematical functions.
* Hardware: The `dos64.h` header provides access to the screen, keyboard, RS-232 interface, HP-IB (IEEE-488) bus, and memory banks. Note that disk drives connected to the HP-IB bus are inaccessible.
* Examples: `hello`, `sieve` (prime number generation), `measure` (reading data from an instrument via the HP-IB bus), and `bounce` (demonstrating screen and keyboard interaction)

Write your code using the header-files in this repository. Compile the code using one of these commands:

* Just compile:
`hcc.exe hello.c`

* Compile and test it under MAME
`hcc.exe hello.c -run`

* Compile and copy it into the HPI-Image:
`hcc.exe hello.c -disk dos64-hd.hpi`

* Compile and send it via serial-port:
`hcc.exe hello.c -send COM1`


## Using disk-emulator to boot HP64100A

If you have a CEC488 GPIB-ISA card, you can use HPDISK.COM to emulate the harddisk over GPIB:
`hpdisk.com c:\dos64-hd.hpi`

If you have another GPIB-card, try using the HPDrive-software from https://hp9845.net
`hpdrive -a 0 -port 2b8 -l 1 -nosleep -7945 c:\dos64-hd.hpi`

## Blog post

More pictures and some short video-clips can be found in my blog-post: https://chrisdevblog.com/2026/12/27/second-life-for-a-215-000-e-device-dos-64-for-the-hp64100a-logic-analyzer

## Files in the release

* dos64-hd.hpi - Image for the HP7945 harddisk
* dos64-floppy.img - Image for a single floppy-disk
* HPDISK.com - DOS disk-emulator for the CEC488 GPIB-ISA-Card
* hcc.exe - Windows-C-Compiler for compiling code for DOS/64
