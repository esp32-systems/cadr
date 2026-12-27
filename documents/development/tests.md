# The tests

`make -j -C source/components/ucpu/test` runs all of the processor's at once, in about 10 seconds. It needs `getroms.py` to have been run.

| | What | Against |
| --- | --- | --- |
| `ucputest` | 104 checks : small programs for each kind of instruction, the instruction stream, page faults and dispatches | What the documents say |
| | The microcode's own MPY and DIV, 4,000 pairs | C |
| | The PROM, to its first use of the disk | 505,079 instructions, as the first core took |
| `comparetest` | 25 million random instructions, with 4 different seeds | `reference.c`, a plain core. Everything in the two is compared |
| `comparesan` | 5 million, with the compiler's checks for bad addresses and overflow | The same |

To look for rarer things : `make -j -C source/components/ucpu/test SEEDS="11 12 13 14" MILLIONS=500`. When it finds something, build `comparetest.c` with `-DONE_BY_ONE=1`, which stops at the very instruction.

**What they can't find** is a mistake that both cores have, as one person read the documents for both.

## Lisp itself

`make -j5 -k -C source/tests/boot test` starts Lisp in six emulators, five at a time, and takes about a minute. It types, and reads the answers from the screen's dots, having learnt the font first. It needs the disk.

| | What |
| --- | --- |
| `lisp` | 14 checks : big numbers, a function, compiling, floating point, ratios, strings, sorting, arrays, flavors, the error handler, the time |
| `windows` | 7 : Zmacs, typing in it and two of its commands, the pointer going where it is put, and the System Menu |
| `files` | 13 : the time from the network, a file written, compiled and loaded, 4,000 lines read, copying text and binary, a list, renaming, deleting, every character, a file that isn't there, and saving from Zmacs |
| `boots` | 2 : a variable is still there after a warm boot, and isn't after a cold one |
| `bands` | 2 : a band that is saved starts by itself, and after a cold boot once it is the current one |
| `repeat` | Two runs leave the same picture and count |

`make -C source/components/trident/test test` (23 checks) and the same in `iob` (21) and `chaos` (191, many of them the same few on each packet) test those by themselves.

## Others

`source/tests/testdisplay` and `source/tests/speed` are programs for the PC and the board : a test picture, and how fast the processor is.

`udis.py build/roms/cadr/ucadr.mcr -check` decodes the real microcode. It reports 13 problems, which are all known : `microcode.md`. `cadrdisk.py <image> check` tests a disk image.
