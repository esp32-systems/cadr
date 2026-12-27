# The I/O board : `iob`

The keyboard, the mouse, the microsecond clock, the interval timer and the speaker. Their addresses are in `../development/devices.md`.

- The keyboard is the new one, with key-up codes. Codes wait in a queue until the last has been read.
- The mouse is two counters of 12 bits, and three buttons.
- `IOBKeysWanted()` says if Lisp has turned the keyboard's interrupt on.

Chaosnet, which is on the same board, isn't here yet. `cadr_machine.c` answers for it : it is always ready, nothing ever comes, and the machine's address is 3050. `test/` tests it by itself : `make -C source/components/iob/test test`.
