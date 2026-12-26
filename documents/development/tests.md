# The tests

`make -j -C source/components/ucpu/test` runs all of the processor's at once, in about 10 seconds. It needs `getroms.py` to have been run.

| | What | Against |
| --- | --- | --- |
| `ucputest` | 99 checks : small programs for each kind of instruction, the instruction stream, page faults and dispatches | What the documents say |
| | The microcode's own MPY and DIV, 4,000 pairs | C |
| | The PROM, to its first use of the disk | 505,079 instructions, as the first core took |
| `comparetest` | 25 million random instructions, with 4 different seeds | `reference.c`, a plain core. Everything in the two is compared |
| `comparesan` | 5 million, with the compiler's checks for bad addresses and overflow | The same |

To look for rarer things : `make -j -C source/components/ucpu/test SEEDS="11 12 13 14" MILLIONS=500`. When it finds something, build `comparetest.c` with `-DONE_BY_ONE=1`, which stops at the very instruction.

**What they can't find** is a mistake that both cores have, as one person read the documents for both.

`source/tests/testdisplay` and `source/tests/speed` are programs for the PC and the board : a test picture, and how fast the processor is.

`udis.py build/roms/cadr/ucadr.mcr -check` decodes the real microcode. It reports 13 problems, which are all known : `microcode.md`. `cadrdisk.py <image> check` tests a disk image.
