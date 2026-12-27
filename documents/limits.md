# What it doesn't do

- **The network has one other machine, OZ, which is part of the emulator.** It has files and the time, and nothing else : no mail, no printer, no other Lisp Machines, and no way to the PC's real network.
- Files have no versions, author or other properties of their own, and `copy-file` can't keep a file's date. The whole name, with the directories, can be about 110 characters.
- `copy-file` takes a file to be binary by its type : `qfasl`, `mcr`, `bin` or `img`.
- On the board the date comes from the network, and the time is Britain's. There is nothing in the menu to change that.
- On the board the display is 1024 x 1024 at 50Hz, and some can't show that. Lisp itself goes at 60 frames a second.
- On the board Lisp takes about 26 seconds to start, as it copies 20MB of itself on the card.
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
- When it finishes a file's name for you (Alt Mode, when Zmacs asks for one) it gets `NIL`. `COMPLETE-CHAOS`, in `network/chaos/qfile.lisp`, has STRING among its arguments and again after `&AUX`, so what was typed is lost. Type the whole name.
- `readline` on a file is slow, about 50 lines a second. `(send stream :line-in)` is four times as quick.
- Compiled code is many times quicker than typed code, which is interpreted.
- Numbers are typed in decimal, but addresses are in octal.
- Clicking just outside the System Menu as it goes can give the error "Attempt to select deactivated menu".
- Zmacs flashes the bracket that matches the one at the cursor.
