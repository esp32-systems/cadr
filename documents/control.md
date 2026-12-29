# control.py

`source/scripts/control.py` controls the emulator from a PC, while it runs. It is the same for all of these emulators. What is only for this one is in `machine.py`, beside it.

- **The board** is controlled through its USB-C port, the one that it is programmed by. It needs pyserial (`pip install pyserial`). `--port` is for a port that isn't /dev/ttyACM0. The board's log is off while it talks.
- **The PC version** has to have been started with `-control`. Then use `-r`, or `--port tcp:localhost:<port>` for another port.

```
python3 source/scripts/control.py <command> ...         the board
python3 source/scripts/control.py -r <command> ...      the PC version
```

`-h` lists the commands. `-t <seconds>` is how long `run` waits, and `-v` shows what is sent.

Addresses and values are in octal (`$` or `0x` before one is for hex), as in all that was written about the CADR. Counts of frames and seconds are in decimal.

## Files

| Command | What it does |
| --- | --- |
| `ls [dir]` | list the storage (SD card) |
| `get <file> [local]` | copy a file from the storage |
| `put <local> ... [file\|dir/]` | copy a file to the storage, or several into a directory |
| `rm <file> ...` | delete files, or empty directories |
| `mv <old> <new>` | rename a file |
| `mkdir <dir>` | make a directory |
| `roms [local dir]` | put the ROMs in /systems/roms/cadr (from build/roms/cadr) |

## Disks, tapes and cartridges

| Command | What it does |
| --- | --- |
| `busy` | if something is still to be written on the disk |
| `disk [drive] [name \| -]` | what is in the drives (0), or change it |
| `eject [drive]` | take a disk out |
| `start <file>` | start a file that is on the storage |

## The machine

| Command | What it does |
| --- | --- |
| `reset` | turn it off and on |
| `pause` | stop it |
| `resume` | and let it go on |
| `run <frames>` | run that many frames (in decimal), then pause |
| `status` | paused or not, and the frame count |
| `speed [n]` | show or set the speed : 1-16 times, 0 flat out |
| `bench [seconds]` | run flat out for a time (default 10) : its speed |
| `cores [seconds] [speed]` | what each core is doing (default : 10 seconds, real speed) |
| `warm` | a warm boot : what is in the memory stays |
| `turbo [0 \| 1]` | the CPU faster than the real one |
| `network` | its state, and its address |
| `profile [core] [lines]` | where the board's time goes, by function or line, over 2 seconds |

## Memory and registers

| Command | What it does |
| --- | --- |
| `peek [which] <address> [count]` | show memory, in words : the bus, or if which is given a m pdl spc dispatch map1 map2 virtual (as Lisp sees it), or code, which is disassembled. For the CADR addresses and values are octal ($ or 0x before one for hex) |
| `poke <address> <word> ...` | change memory, on the bus |
| `regs [reg=value ...]` | show the processor's registers, or change them : those shown, or m7, or a1234 |

## Keys and joysticks

| Command | What it does |
| --- | --- |
| `key <keys> ...` | press keys, one after another. Those joined with + go together (ctrl+shift+a) ; scroll is the debugger's |
| `point [x y] [buttons]` | where the pointer is, or put it at a place in the CADR's picture, from the top left, and hold buttons : left, middle, right, or left+middle ; 0 is none |
| `click <x> <y> [button] [times]` | press a button there, and let go |
| `type <text>` | type it ; \n is RETURN |
| `mouse <across> <down> [buttons]` | move the mouse, with buttons down (1 left, 2 right, 4 middle) |

## The picture

| Command | What it does |
| --- | --- |
| `shot [local]` | save the display, as a PNG file (default shot.png), or a .ppm |
| `colours [n]` | the picture's : 0 white on black, 1 paper, 2 amber, 3 green |
| `menu` | the emulator's menu, as text |

Old words that still work : `program` (start).

A script can use it too : `import control`, `link = control.Link("tcp:localhost:6565")`, then `control.Run(link,[ "type","hello\n" ])`.
