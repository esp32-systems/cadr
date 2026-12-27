# The machine : `cadr`

| | |
| --- | --- |
| `cadr_machine.c` | Main memory, the bus and the interrupts, with the processor compiled in |
| `cadr_run.c` | A frame at a time, at the right speed |
| `cadr_disk.c` | The disk's image, a file on the storage |
| `cadr_video.c` | The screen, copied to the display |
| `cadr_keyboard.c` | The PC's keys as the CADR's, typing, and putting the pointer somewhere |

The chips round it have their own pages : `trident.md`, `tv.md` and `iob.md`.

## Time

A frame is a 60th of a second : 83,333 microinstructions, at 5 million a second. The real one's cycles aren't all as long as each other, and this ignores that. A frame is done in slices, and the clocks go by those, not by the PC's. So each run is the same as the last, whatever else the PC is doing. In turbo a frame has as many microinstructions as there is time for, and the clocks stay right.

## The disk's file

Transfers are done at once. On the board the other core writes, so that the machine doesn't wait for the SD card. What is waiting to be written is written before the disk is changed, or the machine restarts.

**What Lisp writes goes into the image.** It uses part of the disk as its virtual memory, so it writes all the time. That part means nothing after a cold boot. The bands, which it starts from, only change if one is saved.

## The screen

768 x 963 dots, in the middle of 1024 x 1024. Each frame is compared with what was last drawn, 32 dots at a time, and only what changed is drawn.

## The pointer

The CADR's mouse only says how far it has moved, and the microcode scales that by the speed. The PC's pointer is somewhere, though. So `KEYPlaceMouse()` looks at where the microcode has put its own, in A memory, and moves the mouse until it is there, or within a dot. The places in A memory are UCADR 323's. With other microcode it moves by the difference instead.

## Typing

Keys go to Lisp only after it has turned the keyboard's interrupt on. Before that, the microcode would take a key as an order to start warm.
