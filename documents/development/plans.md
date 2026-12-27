# Plan : the MIT CADR Lisp Machine

## What the owner asked for

- An emulation of the MIT CADR (Knight, Greenblatt, Moon and others, 1979) at the microcode level. It runs the original microcode and a Lisp Machine system from an original disk image, unchanged, with its display, keyboard and mouse, and can save a band back to disk.
- 26th December 2026 : restore the references, put it under git, put DISPATCH right, redesign the core, and make it as `/aux/systems/common/reference.md` says. Done, but for trying it on the board.

## Decisions

- **The processor is exact**, as the microcode depends on it : data paths, the instruction after a jump, the maps. **The devices are only for function** : the registers that the microcode and Lisp use, behaving as they expect. No seek times, ECC, formatting or sync programs. A transfer is done at once, or after a short fixed time where the software needs one.
- **Memory cycles are done at once.** No place in UCADR reads MD straight after starting a read and expects the old one.
- The display is 963 lines : the board's is to be 1024 x 1024 at 60Hz, which it can show, so all of it is seen, dot for dot (the owner, 27th December 2026 ; it was to be panned). The timing is in `hardware.md`.
- The mouse's middle button is also Shift and the left button, and a turn of the wheel, as in oberon (`source/oberon/input.c` there), as most mice now don't middle click well (the owner, 27th December 2026).
- System 100 is the main target, and System 78 the second.
- The microcode, PROM and disk image are fetched by `getroms.py`, and aren't in the repository, whatever their licences allow.
- The processor stays on core 0, in the main loop, as in the reference. The plan of the 21st gave it a task on core 1. That was to get 2 million a second from the old core, and shouldn't be needed now.

## Put off till later

- **Where should the repository go ?** It has no remote. It is only on this PC.
- **May the board be used**, to run `source/tests/speed` ? Until then the speed is only an estimate : `hardware.md`.
- **Is the licence of System 100 good enough to publish it with the emulator ?** `sources.md` says what was found. Until the owner says so it isn't in the repository, and `getroms.py` fetches it.
- Pause is a warm boot, as it is a reset in the other emulators, so there is no Hold Output key.
- The old PCs (functional source 6). UCADR never reads them, so nothing keeps them.
- `/aux/claude/old/cadr` is as it was. It can go when the owner is happy with this.

## Progress

`[x]` done, `[ ]` to do. Stages 1 to 3, and the first core, are from 21st December 2026.

- [x] **1. Specification** : the pages in this directory.
- [x] **2. The framework**, for the PC and the board.
- [x] **3. Tools** : `cadrdisk.py`, `udis.py`, `lod.py`.

## Stage 4: the microprocessor

- [x] Control memory (16K microinstructions), A memory, M memory, PDL
      buffer, SPC stack, dispatch memory, Q, LC.
- [x] The four instruction formats, the ALU (Boolean and arithmetic, with
      carry), byte extract and deposit, conditional jumps, call and return,
      dispatch with its R, P and N bits, the functional sources and
      destinations.
- [x] The PROM: start from it as the hardware does. (`ubin/promh.mcr` is the
      PROM image; it runs 505,079 instructions to its first disk access.)
- [x] Trace output: micro PC, instruction, sources and result (`-trace`).

- [x] `control.py` and the library's `control` part (from `c65-emulator`,
      the file commands only: list, put, get, delete, rename): to put the
      disk image on the board's SD card over the USB-C port, or on the
      PC's TCP port. Brought in here because the speed probe is the first
      thing that needs the image on the board (a card reader also works).
- [x] Speed probe on the board: the core in a tight loop over real
      microcode from the MCR band (control memory, A memory, PDL, dispatch
      and SPC in on-chip SRAM; main memory in PSRAM), counting
      microinstructions per second on one core. Also on the PC.

- [x] DISPATCH as the schematics have it, and what the comparison of memo, schematics and microcode found besides : `processor.md`.
- [x] The core redesigned : decoded once, and threaded. `../components/ucpu.md`.
- [x] The old one, corrected, as a reference to test it against with random programs.
- [x] In the reference's layout, building for the PC and the board.
- [ ] Measured on the board, with `source/tests/speed`. It needs the owner's word.

**Check :** small programs give the results that the documents predict, the two cores agree, and the PROM gets to the disk after 505,079 instructions. **Passed on the PC, 26th December 2026.** The target on the board is 2 million a second.

## Stage 5: memory system

- [x] Physical memory (on the board in PSRAM).
- [x] The level-1 and level-2 maps, VMA and MD, page faults, the
      write-protect and status bits.
- [x] The microcode's page fault handling, running.
- [x] The Xbus and Unibus mapping, with stubs for the devices.

**Check:** the PROM and the start of the microcode run through their
memory tests and map setup. **Passed, 27th December 2026.**

## Stage 6: disk and booting

- [x] The disk controller: commands, the command list in memory, status,
      interrupts; the disk image as a file on storage.
- [x] Boot: PROM loads the microcode band; the microcode loads the system
      from the load band and Lisp starts.

**Check:** the machine boots to the Lisp listener (headless, its text read
from the TV memory). If outside emulators are used as a check, compare
micro-PC traces of the boot with one, run but not copied (decided at this
stage). **Passed on the PC, 27th December 2026.** No other emulator was needed.

## Stage 7: display, keyboard, mouse and clocks

- [x] The TV: its bitmap memory copied to the frame buffer, the changed
      lines only, each frame; placed on a 1024×1024 HDMI output, all
      of it at 1:1 (the owner, 2026-12-27; the timing is in `hardware.md`).
- [x] Keyboard: PC keys to Lisp Machine key codes, as `hardware.md`.
- [x] Mouse: position and the three buttons, the middle one by Shift-left and the wheel too.
- [x] The microsecond clock and the 60 Hz interrupt. There is no real-time clock: Lisp asks the network for the date.

**Check:** the system is usable: the listener evaluates forms, Zmacs edits
a buffer, windows can be selected with the mouse. **Passed on the PC, 27th December 2026** : `source/tests/boot`.

## Stage 8: files and saving

- [x] A file service: the Chaosnet interface, with a small file and time server
      inside the emulator, on the storage library (a directory on the PC, FAT
      on the SD card). It isn't joined to a real network.
- [x] Saving a band (`disk-save`) to the disk image, and booting from it.

**Check:** write a file, read it back; save a band, reboot from it, and the
change is there; the saved disk image also boots in the other build. **Passed on the PC, 27th December 2026** :
the `files` and `bands` parts of `source/tests/boot`. The other build waits for the board.

## Stage 9: the board, and speed

- [ ] Run on the ESP32-P4-PC from the SD card. The microprocessor on one
      core; USB and the display copy on the other, as in `c65-emulator`.
- [ ] Measure microinstructions per second on both builds, running the
      whole system, against the stage-4 probe and the CADR's own speed
      (about 5 million a second).
- [ ] Speed-ups as measurements show.

**Check:** the board runs the system at a usable speed, with the same
results as the PC.

## Stage 10: tools and finishing

- [x] `control.py` (extended from stage 4): type into the machine, and use its mouse.
- [x] A menu on Print Screen: the disk, cold and warm boot, colours, turbo and speed.
- [x] A debugger for the microcode on Scroll Lock, as the reference has.

## Testing

- **Disassembly check:** the MCR band against the microcode source.
- **Microprogram tests:** small microprograms for each instruction format.
- **Boot test** (`make test`): the PC build boots headless to the listener,
  types forms in through the keyboard, and reads the results from the TV
  memory as text.
- **Twin check:** every test that can runs on both builds and gives the same
  answer.
