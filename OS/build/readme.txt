DOS/64 - a command line system for the HP 64100A
================================================

First steps
  HELP                 list of commands
  DIR  or  LS          list files, DIR \BIN shows the programs
  EDIT NOTES.TXT       text editor (softkeys below the screen, SK8 = quit)
  DATE 24.12.2026      set the date (the machine has no clock chip)
  DRIVES               show all disk drives found
  A:                   change to the first internal floppy

Exchange files with a PC (serial port, settings by the rear switches)
  RECV FILE.TXT        then start "send file / XMODEM" in the terminal program
  SEND FILE.TXT        then start "receive file / XMODEM"
  TERM                 terminal, SK2 = write everything received to a file

Prepare a floppy
  FORMAT A:            for data (formats tracks, about 1.5 minutes; /Q = quick)
  SYSDISK A:           bootable system disk with all programs
  FORMAT A: /S         bootable, but without the programs

More programs
  BASIC \DEMO\PRIMES   compile a BASIC program, start it with \DEMO\PRIMES
  GPIB                 look at the devices on the HP-IB
  HWTEST               test memory, keyboard, screen, ports and disks
  SNAKE  PACMAN  ASTEROID  TETRIS

CTRL-C or RESET stops a command. Switch off whenever the prompt is shown,
nothing stays unwritten in memory.
