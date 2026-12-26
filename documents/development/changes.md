# Changes

## Not released yet

- 26th December 2026 : **the processor is about nine times quicker on the PC**, in its test's loop : 684 million microinstructions a second, from 75. It should be five or more times quicker on the board, where it hasn't been tried. Each microinstruction is decoded once, when it is written.
- DISPATCH pushes its own address when N is set, and not when it isn't. When it falls through with N, the next instruction is skipped. It tests map bits 18 and 19, not 14 and 15.
- The right half of the word is taken from the macroinstruction stream.
- `-speed`, `-frames`, `-screenshot` and `-dump`. `-memory` refuses a size that can't be. It runs at a real CADR's speed.
- `control.py` can show and change the registers, any of the processor's memories, and control memory as microcode. `get` no longer slows down as a file gets longer.
- `getroms.py` fetches the microcode, and the disk image.
- The layout, and the framework, are as in the other emulators.
- 21st December 2026 : the processor, and the PROM running as far as the disk.
