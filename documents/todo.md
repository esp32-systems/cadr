# What is left

## To try on the board

It is built for the board, but nothing since the first processor has been run on it.

1. Does the picture come up at 1024 x 1024, sharp and steady, and in the middle ?
2. Does Lisp start from the SD card, and how long does it take ?
3. `source/tests/speed` : how many microinstructions a second. The CADR's own is 5 million.
4. A keyboard and a mouse in the USB sockets, with the wheel, Shift and the left button, and the menu.
5. Do letters appear as they are typed, while the disk's light is on ?
6. The beep : `(beep)`.
7. `control.py cores` : how busy the two cores are.
8. With the network's cable in, does it know the time, or does Lisp ask before the board has found out ?
9. Save a file in Zmacs, turn it off and on, and get it again. Is it there on a PC, in `/cadr/files` ?

## Then

- **Decide where the repository goes.** It has no remote.
- **Decide about the software's licence** : `roms.md`.
- A menu item for the time zone, if anyone wants one. `NETSetZone()` is there.
- System 78.
- Make the text of the scanned documents again, with `tools/ocr_pdf.sh`.
