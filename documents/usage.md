# Using it

**So far it is only the processor.** It runs the boot PROM, which tests it and then waits for a disk. There is no disk, display or keyboard yet, so no Lisp. The screen shows what the processor is doing.

## Building it

```
python3 source/scripts/getroms.py       the microcode : roms.md
make -C source/cadr run                 build it for the PC, and run it
make -C source/cadr compile             build it for the board
make -C source/cadr upload              and put it on
make emulators                          everything, for the PC
```

The PC needs a C compiler, CMake and SDL3. The board needs PlatformIO.

## Options, on the PC

`make -C source/cadr run ARGS="-speed 0"`, or `build/cadr -speed 0`. `--help` lists them all.

| | |
| --- | --- |
| `-memory <words>` | Main memory. 1048576 if not given ; a multiple of 16384 |
| `-speed <n>` | 1 to 16 times a real CADR's, or 0 for as fast as it can |
| `-frames <n>` | Run so many 60ths of a second, then close |
| `-trace <n>` | Log the first so many microinstructions |
| `-screenshot <file>`, `-dump <file>` | Save the picture, or main memory, when it closes |
| `-storage <directory>` | What it uses as the SD card |
| `-headless` | No window |
| `-control` | So that `control.py -r` can control it |

## control.py

`source/scripts/control.py -h` lists its commands. `-r` is the PC's emulator, and without it is the board's.

```
control.py -r regs
control.py -r peek code 540 10          control memory, as microcode
control.py -r peek a 1234 4             A memory
```

Addresses and values are octal, as in all that was written about the CADR.
