# Changes

## 1st January 2027 : version 1.4

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.3

- **On the SD card, everything but the ROMs is in `/software/cadr`**, which was `/cadr`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/cadr`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.2

- **On the SD card, the ROMs go in `/systems/roms/cadr`**, which were in `/roms`. **Everything else is in `/cadr`**. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/cadr`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The network code follows a page that has moved on the PC too**, as it does on the board. Nothing here opens pages yet.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.

## Version 1.0, 27th December 2026

The first release.

- **It has been tried on the board**, and Lisp runs there at a real CADR's speed. The display is 1024 x 1024 at 50Hz, as 60Hz flickered.
- What is written to the disk goes on the card many blocks at a time, so Lisp starts in 26 seconds there, not 57.
- `getroms.py` is in the downloads.
- 27th December 2026 : **Lisp can load and save files.** The Chaosnet is there, with one other machine on it, called OZ. That keeps files in `/cadr/files` on the storage, and tells Lisp the date and time, so it doesn't ask. `-date` gives it another.
- 27th December 2026 : **it starts Lisp.** System 100 starts from its disk, and can be typed at. It has the disk, the display, the keyboard, the mouse and the clocks.
- The display is 1024 x 1024, with all of the CADR's 768 x 963 in the middle, dot for dot.
- The mouse's middle button is also Shift and the left button, or a turn of the wheel.
- A menu, on Print Screen : cold and warm boot, the disk, the colours, turbo and the speed. What is chosen is kept in `cadr.cfg`.
- A debugger for the microcode, on Scroll Lock.
- `make emulators` works again.
- When the microcode stops the processor, that is logged.
- `control.py` can type, point, click, start with another disk, and save the screen.
- The instruction after a return to the main loop sees VMA, MD and the LC as they were. The System Menu stopped the machine before.
- `-disk`, `-turbo`, `-type` and `-panel`. Main memory is 2M words if `-memory` isn't given, and was 1M.
- 26th December 2026 : **the processor is about nine times quicker on the PC**, in its test's loop : 684 million microinstructions a second, from 75.  Each microinstruction is decoded once, when it is written.
- DISPATCH pushes its own address when N is set, and not when it isn't. When it falls through with N, the next instruction is skipped. It tests map bits 18 and 19, not 14 and 15.
- The right half of the word is taken from the macroinstruction stream.
- `-speed`, `-frames`, `-screenshot` and `-dump`. `-memory` refuses a size that can't be. It runs at a real CADR's speed.
- `control.py` can show and change the registers, any of the processor's memories, and control memory as microcode. `get` no longer slows down as a file gets longer.
- `getroms.py` fetches the microcode, and the disk image.
- The layout, and the framework, are as in the other emulators.
- 21st December 2026 : the processor, and the PROM running as far as the disk.
