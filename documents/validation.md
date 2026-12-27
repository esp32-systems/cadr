# What was tried

On the PC, 27th December 2026. **Nothing here has been tried on the board**, but it is built for it, without warnings.

## The tests

`development/tests.md` says what they are. None was wrong.

| | |
| --- | --- |
| The processor by itself | 104 checks |
| The PROM | 505,079 instructions, and then the disk, as before |
| The quick core against the plain one | 100 million random instructions, 5 million with the compiler's checks, and 40 million compared after each one |
| The disk's controller, and the I/O board | 23 and 21 checks |
| Lisp itself | 26 checks |

The processor's test does about 670 million microinstructions a second. Running Lisp in turbo it is 158 million, which is 31 CADRs.

## Lisp

By `control.py` and scripts, with pictures looked at :

- System 100.0 starts, with microcode 323, and asks for the date. The clock at the bottom keeps time.
- Functions were typed, compiled and run. Big numbers, floating point, strings, flavors, and the error handler.
- Zmacs : typing, its commands, its menu, and Ctrl-Shift-C, after which Lisp could call the function.
- The System Menu, Peek, the lists that System and Terminal give with Help. The Inspector stops in an error, which is Lisp's own : `limits.md`.
- The pointer goes where the PC's is. The three buttons.
- A band was saved, started from, and made the usual one.
- A warm boot keeps what was defined, and a cold one doesn't.

## The emulator

- The menu, the list of disks, the colours, turbo, and the settings after a restart.
- The debugger : stopping, running on, stepping, stepping over a call that was made and one that wasn't, a breakpoint, a restart, and each of the memories.

## Not tried

- The board, and so the picture on a display, a real mouse and keyboard in somebody's hands, and the beep.
- System 78's disk. The Windows version was only started under Wine, where Lisp starts too.
