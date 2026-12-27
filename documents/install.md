# Installing the CADR emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Linux PC. It isn't released yet, so you have to build it : `usage.md` says how.

**It needs three files that don't come with it** : the boot PROM, the microcode, and a disk with Lisp on it. A script fetches them from the project that looks after the Lisp Machine's software. `roms.md` has more about them.

## On a PC

1. Install a C compiler, CMake, SDL3 and Python 3.
2. In the emulator's directory, type :

   ```
   python3 source/scripts/getroms.py -disk
   make -C source/cadr run
   ```

The first time, it makes a copy of the disk in its storage, which takes a moment. What you do in Lisp goes into that copy. The one that was fetched is never changed.

## On the board

1. Fetch the files on a PC : `python3 source/scripts/getroms.py -disk`. They go in `build/roms/cadr`.
2. Take an SD card of 1GB or more, formatted as FAT32. On a PC with a card reader, make these directories, and copy the files :

   | File | To |
   | --- | --- |
   | `promh.mcr`, `ucadr.mcr` | `/roms/cadr` |
   | `disk-sys-100-0.img` | `/cadr` |

   The disk is 270MB. `control.py roms` can send all three over the USB cable, but that is slow.
3. Put the card in the board, and plug in a USB keyboard, a USB mouse, and an HDMI display. **The display has to be able to show 1024 x 1024 at 60Hz.**
4. Plug a USB cable into the PC and the board's USB-C socket, and type `make -C source/cadr upload`. That needs PlatformIO.

**This hasn't been tried on the board yet.**

## If it doesn't work

**It says that there is no disk, or the screen stays black.** The disk's name has to end in `.img`, and it has to be in `/cadr`, in `/roms/cadr`, or at the top of the card. Print Screen gets the menu, where another can be chosen.

**The display stays blank.** It may not be able to show 1024 x 1024. Try another.

**Lisp stops, and nothing that you type does anything.** Press Pause, which is a warm boot. If that doesn't help, Ctrl-Escape is a cold one.

**Lisp won't start any more.** Its disk may be spoilt, for example if the power went off as a band was saved. Copy the original again.

## What now?

Type the date, such as `12/27/86 14:00`, and Return, then `y`. `usage.md` has the rest.
