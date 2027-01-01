# What was tried

On the PC and the board, 27th December 2026.

## The tests

`development/tests.md` says what they are. None was wrong.

| | |
| --- | --- |
| The processor by itself | 104 checks |
| The PROM | 505,079 instructions, and then the disk, as before |
| The quick core against the plain one | 100 million random instructions, 5 million with the compiler's checks, and 40 million compared after each one |
| The disk's controller, and the I/O board | 23 and 21 checks |
| The Chaosnet | 191 checks |
| Lisp itself | 39 checks |

The processor's test does about 670 million microinstructions a second. Running Lisp in turbo it is 158 million, which is 31 CADRs.

## Lisp

By `control.py` and scripts, with pictures looked at :

- System 100.0 starts, with microcode 323, and takes the date from the PC, or asks if it isn't told. The year 2026 is no trouble to it. The clock at the bottom keeps time.
- Functions were typed, compiled and run. Big numbers, floating point, strings, flavors, and the error handler.
- Zmacs : typing, its commands, its menu, and Ctrl-Shift-C, after which Lisp could call the function.
- The System Menu, Peek, the lists that System and Terminal give with Help. The Inspector stops in an error, which is Lisp's own : `limits.md`.
- The pointer goes where the PC's is. The three buttons.
- A band was saved, started from, and made the usual one.
- Files : `development/tests.md` has the list. The system's own files were put in `/software/cadr/files/tree`, and Lisp loaded all of its demonstrations from there. Qix was run, from their menu. Zmacs read the source of one.
- Reading a file goes at about 31K a second, at a real CADR's speed.
- A warm boot keeps what was defined, and a cold one doesn't.

## The emulator

- The menu, the list of disks, the colours, turbo, and the settings after a restart.
- The debugger : stopping, running on, stepping, stepping over a call that was made and one that wasn't, a breakpoint, a restart, and each of the memories.

## The board

With an Olimex ESP32-P4-PC, a USB keyboard and mouse, the network, and an SD card :

- Lisp starts from the card in about 26 seconds, and has the right date and time from the network.
- It keeps up with a real CADR : 5.0 million microinstructions a second, 60 frames a second, with 69% of one core and 2% of the other. Its processor by itself does 10.7 to 14.5 million.
- Lisp was typed, and a file that was saved could be read after the board was restarted.
- The beep, and the middle button by the wheel and by Shift with the left button.
- The picture is steady at 1024 x 1024 and 50Hz. At 60Hz it flickered.
- With no files on the card, it says which it needs.

## Not tried

- System 78's disk. The Windows version was only started under Wine, where Lisp starts too.
