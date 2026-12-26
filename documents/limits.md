# What it doesn't do

- **There is no disk, display, keyboard, mouse, clock or network yet**, so it can't start Lisp : `development/plans.md`.
- No menu or debugger yet.
- **The new processor hasn't been tried on the board.** It is expected to be faster than a real CADR there. `development/hardware.md` has the figures, and how they were got.

## What differs in the processor

- Every microinstruction takes the same time. A real one's took from 180ns, and memory made it wait.
- A memory cycle is finished at once.
- The last 8 PCs (functional source 6) read as 0. The microcode never looks.
- Memory has no parity.
