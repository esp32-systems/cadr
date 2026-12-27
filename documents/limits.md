# What it doesn't do

- **There is no network, so no file server.** Lisp can't load or save files on another machine, and asks for the date when it starts. Zmacs can edit, but has nowhere to save.
- **Saving a band** (`disk-save`) hasn't been tried.
- **None of this has been tried on the board.** `todo.md` says what to look at.
- The serial port, the second disk controller and the Spy aren't there. Something that isn't there reads as 0.
- System 78, the older one, hasn't been tried. Its microcode is different, so the pointer won't follow the PC's exactly.

## What differs

- Every microinstruction takes the same time. A real one's took from 180ns, and memory made it wait.
- A memory cycle is finished at once, and so is the disk. Starting is much quicker than it was.
- The last 8 PCs (functional source 6) read as 0. The microcode never looks.
- Memory has no parity.
- There is no Hold Output key, as Pause is a warm boot.

## Lisp's own ways

These aren't faults of the emulator :

- The Inspector (F2 and I) stops in an error. It is a mistake in System 100, in `window/tscrol.lisp` : the `:SETUP` of FUNCTION-TEXT-SCROLL-WINDOW has `(DOLIST (L LIST)` where it needs `(DOLIST (L (THIRD LIST))`.
- Compiled code is many times quicker than typed code, which is interpreted.
- Numbers are typed in decimal, but addresses are in octal.
- Clicking just outside the System Menu as it goes can give the error "Attempt to select deactivated menu".
- Zmacs flashes the bracket that matches the one at the cursor.
