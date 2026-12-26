# Plan: the MIT CADR Lisp Machine

## Goal

An emulation of the MIT CADR Lisp Machine (Knight, Greenblatt, Moon and
others, 1979) at the microcode level: it runs the original CADR microcode
and a Lisp Machine system band from an original disk image unchanged, with
its display, keyboard and mouse, and can save a band back to disk.

As in `/aux/claude/c65-emulator`, `/aux/claude/eloise` and
`/aux/claude/smalltalk`, there are twin implementations from one set of
library code:

- **Board:** the Olimex ESP32-P4-PC (Rev D): HDMI display, USB keyboard and
  mouse on the hub, the disk image on the microSD card.
- **PC:** the same library in an SDL3 window (Linux first; Windows and macOS
  through the existing `common.*.make` files), with a directory standing in
  for the SD card.

Only the hardware abstraction layer differs. A disk image that runs on one
runs on the other unchanged.

## Rules

- **Code:** code under `/aux/claude` is ours (MIT) and may be copied. Outside
  sources (other CADR emulators such as usim, the FPGA versions, papers, web
  pages) are **reference only**: read for understanding and used to check
  results, never copied. Where an outside source settled a question, say so
  in a comment with the reference, not the code.
- **Reference material** (memos, manuals, schematics, microcode and system
  sources, disk images, outside source trees) is kept outside the tree, in
  `/aux/claude/cadr-sources/`, as in `p-system-sources` and
  `smalltalk-sources`. Only what the build needs (the disk image) is copied
  into `source/runtime/storage`, which git ignores unless its terms allow.
- **Fidelity:** the processor (data paths, microinstruction timing rules
  such as the instruction after a jump, the memory map) is emulated exactly,
  because the microcode depends on it. Peripherals (disk, TV, keyboard,
  mouse, clocks, Chaosnet, the Unibus and Xbus) are emulated **only for
  function**: the registers the microcode and Lisp actually use, behaving
  as they expect. There is no disk timing, rotation, seek, ECC or formatting;
  no sync programs or video timing; no bit-level keyboard protocol. Transfers
  complete at once, or after a short fixed delay where the software needs one.
- **One step at a time:** nothing is downloaded, researched or built until
  the stage is agreed. Each stage ends with a check before the next starts.
- A `files.md` in every directory; the project under local git (`main`, no
  remote).

## Layout

Follows `smalltalk` (itself from `c65-emulator`):

```
cadr/
  documents/        plan.md, status.md, references.md, cadr.md (the machine
                    as the microcode sees it), microcode.md (instruction
                    format), memory.md (maps and paging), devices.md (Xbus and
                    Unibus devices), disk-format.md, hardware.md, limits.md
  source/
    environment/    board/, board.make, emulator.make, common.*.make
                                                   <- from smalltalk
    library/        common, display, usb, hid, keyboard, storage, control
                                                   <- from smalltalk
                    ucpu (microprocessor), mem (maps, physical memory),
                    disk, tv, iob (keyboard, mouse, clock), chaos  <- new
    runtime/        the SDL3 host (PC); storage/ is the PC's "SD card"
    apps/cadr/      the application: make emulator, make run, make test,
                    make upload
    scripts/        Python tools (disk image, microcode disassembler, traces)
  tools/            tools for the reference material (OCR and the like)
  build/
```

## Progress

`[x]` done, `[ ]` to do, `[~]` in progress.

## Stage 1: specification

- [x] Collect the references into `/aux/claude/cadr-sources/` and list them
      in `documents/references.md`:
  - AI Memo 528, *CADR* (Knight, Moon, Holloway, Steele), and the other
    MIT memos on the machine and its microcode;
  - the CADR schematics and the microcode instruction description;
  - the *Lisp Machine Manual* (for the system as the user sees it);
  - the released MIT sources: the microcode (`ucadr`), the PROM, and a
    system (System 46, and System 78/99 if a runnable copy exists), with
    a disk image holding microcode (MCR) and load (LOD) bands;
  - outside emulators, for reference only (Brad Parker's usim, the LM-3
    project's usim, the FPGA CADR);
  - check and record the redistribution terms of the software and images.
- [x] `documents/cadr.md`: the data paths: A and M memories, the PDL buffer
      and its pointer and index, the SPC stack, the Q register, the
      location counter, the ALU and its operations, the shifter and masker
      (byte instructions), the dispatch memory, the functional sources and
      destinations, interrupts and the sequence break.
- [x] `documents/microcode.md`: the 48-bit microinstruction: ALU, BYTE,
      JUMP and DISPATCH formats, every field, timing rules that the
      microcode depends on (the instruction after a jump, popj, and so on).
- [x] `documents/memory.md`: virtual addresses, the level-1 and level-2
      maps, page size, access and status bits, VMA/MD, page faults, the
      physical memory size the system expects.
- [x] `documents/devices.md`: the Xbus and Unibus address spaces, the disk
      controller (Trident), the TV display (its size, expected about 768
      wide), the keyboard and mouse (IOB), the clocks, Chaosnet, the Spy.
- [x] `documents/disk-format.md`: the disk label, the partition table, the
      MCR and LOD band formats.
- [x] `documents/hardware.md`: what the emulator provides, and how the
      board's parts are used (as `smalltalk/documents/hardware.md`),
      including how the Lisp Machine keyboard's extra keys (Rubout, Meta,
      Super, Hyper, Top, Greek, Front, Abort, Break, Call, Network...) map
      to a PC keyboard.

**Check:** the documents agree with the microcode source and the disk
image, as read by the stage-3 tools.
**Partly passed (2026-12-21):** checked so far with throw-away scripts,
not the stage-3 tools: both disk labels and partition tables read as
documented; the MCR sections of all four microcode files parse as
documented (and the `ubin/` copies are halfword-swapped); all 2048
dispatch words use bits 17–0 with odd parity; the system communication
areas of three load bands read as `qcom.lisp` says. The ALU-op encoding
in the memo was found wrong and corrected from `cadsym.lisp`. The full
check (disassembly against the source) is repeated with the stage-3 tools.
Open questions carried forward: how JUMP compares M and A (signed or not;
from the schematic, stage 4); the TV interrupt enable bit (stage 7); the
new keyboard's key code table (stage 7). (The 963-line screen on the
720-line HDMI output: decided, pan.)

## Stage 2: the framework (twin builds)

- [x] Copy from `smalltalk`: `environment/`, `runtime/`, and the library
      parts `common`, `display`, `usb`, `hid`, `keyboard`, `storage` (and
      later `control`). Remove what is Smalltalk-specific. One include,
      `cadr.h`. (`sound` came too; the window is titled CADR; Escape goes
      to the application, as in Smalltalk.)
- [x] `apps/cadr`: open the display, read the keyboard and mouse, list the
      storage, on both the PC and the board. The test picture is the CADR
      screen area (768 wide, the top 720 of its 963 lines) on grey.
      PC: checked with `-shot`. Board (2026-12-21): uploaded; its log shows
      the SD card listed and the USB keyboard, mouse and gamepad mounted.
- [x] PC command line: `-disk <file>`, `-memory <words>`, `-trace <n>`
      (the application's), `-storage <dir>`, `-headless`, `-shot <file> <ms>`
      (the runtime's).

**Check:** `make emulator` and `make upload` both build; the same test
picture and input echo on the PC window and on HDMI.
**Passed except by eye (2026-12-21):** both build; the PC picture is right
(`-shot`); the board runs and echoes input in its log. The HDMI picture
and mouse box are still to be confirmed by looking at the monitor.

## Stage 3: disk image and microcode tools

- [x] `scripts/cadrdisk.py`: read the label and partitions, list the bands,
      extract a band; `check` tests the label against the file.
- [x] `scripts/udis.py`: disassemble a microcode band (and the PROM) into a
      readable listing, checked against the `ucadr` source; `-dmem` the
      dispatch memory, `-check` decodes everything and reports what the
      documents do not describe. Shared code in `scripts/cadrlib.py`.
- [x] `scripts/lod.py`: list a load band's system communication area and
      format (the area table is left until the memory system needs it).

**Check:** the disassembly of the MCR band matches the microcode source;
the tools agree with the stage-1 documents.
**Passed (2026-12-21):** both labels check with no problems; `MPY` and `DIV`
disassemble instruction for instruction as `uc-arith.lisp`, and the PROM
as `promh.text`; dispatch words decode with R, P, N in bits 16–14. The
`-check` run found three things, now in `microcode.md`: all-zero words
(harmless), misc function 1 is HALT-CONS (not "unused"), and two bugs in
the microcode source that use undefined functional sources 15 and 26.
`ubin/promh.mcr` turned out to be the PROM version itself, so the PROM
image needs no work. **Stage 3 complete.**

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

**Check:** small hand-written microprograms give the results the
documents predict; the PROM runs as far as its first disk access; the
board's speed probe reaches at least 2 million microinstructions a second
(a real CADR does about 5 million, 3–4 million with memory waits). If it
does not, the core is redesigned (pre-decoded microinstructions, threaded
dispatch, what the profile shows) before stage 5 builds on it.
**Partly passed (2026-12-21):** 61 microprogram checks pass, including the
microcode's `MPY`/`DIV` against C on 4,000 pairs; the PROM runs 505,079
microinstructions to its first disk access. **The board's speed is 1.4–1.7
million a second, below the target** (`hardware.md`, "Effective CPU
speed"); the PC does 100 million or more. So:

- [~] Redesign the core for speed: pre-decoded microinstructions (fields
      unpacked once, when control memory is written), 32-bit operations
      only, the ALU without 64-bit arithmetic, fewer indirect jumps; then
      the probe again, and the table in `hardware.md` updated.
- [~] Core layout on the board: the processor in its own task, pinned to
      core 1 and alone there; the USB host and sound tasks moved to core 0
      with the main task and the system interrupts. Everything else (the
      screen conversion, the disk image, keyboard, mouse, control.py) runs
      on core 0 and talks to the processor through small shared queues and
      flags, never by calling into it. The probe is run in that task, so
      its figure is the one the machine will get. (The PC keeps one
      thread; the same code paths.)

## Stage 5: memory system

- [ ] Physical memory (sized from stage 1: on the board in PSRAM).
- [ ] The level-1 and level-2 maps, VMA and MD, page faults and the
      microcode's page fault handling, the write-protect and status bits.
- [ ] The Xbus and Unibus mapping, with stubs for the devices.

**Check:** the PROM and the start of the microcode run through their
memory tests and map setup.

## Stage 6: disk and booting

- [ ] The disk controller: commands, the command list in memory, status,
      interrupts; the disk image as a file on storage.
- [ ] Boot: PROM loads the microcode band; the microcode loads the system
      from the load band and Lisp starts.

**Check:** the machine boots to the Lisp listener (headless, its text read
from the TV memory). If outside emulators are used as a check, compare
micro-PC traces of the boot with one, run but not copied (decided at this
stage).

## Stage 7: display, keyboard, mouse and clocks

- [ ] The TV: its bitmap memory copied to the frame buffer, the changed
      lines only, each frame; placed on the 1280×720 HDMI output (the
      CADR screen is taller than 720: **panned**, decided 2026-12-21: 720 of
      the 963 lines at 1:1, following the mouse, the who-line always shown).
- [ ] Keyboard: PC keys to Lisp Machine key codes, as `hardware.md`.
- [ ] Mouse: position and the three buttons.
- [ ] The microsecond clock and the 60 Hz interrupt; the real-time clock.

**Check:** the system is usable: the listener evaluates forms, Zmacs edits
a buffer, windows can be selected with the mouse.

## Stage 8: files and saving

- [ ] A file service: the CADR used Chaosnet to reach a file server. Proposed:
      the Chaosnet interface emulated, with a small built-in file server
      on the storage library (a directory on the PC, FAT on the SD card),
      so the system can load and save files. Real networking is optional.
- [ ] Saving a band (`disk-save`) to the disk image, and booting from it.

**Check:** write a file, read it back; save a band, reboot from it, and the
change is there; the saved disk image also boots in the other build.

## Stage 9: the board, and speed

- [ ] Run on the ESP32-P4-PC from the SD card. The microprocessor on one
      core; USB and the display copy on the other, as in `c65-emulator`.
- [ ] Measure microinstructions per second on both builds, running the
      whole system, against the stage-4 probe and the CADR's own speed
      (about 5 million a second).
- [ ] Speed-ups as measurements show: decoded microinstruction cache,
      hot memories in on-chip SRAM, faster dispatch.

**Check:** the board runs the system at a usable speed, with the same
results as the PC.

## Stage 10: tools and finishing

- [ ] `control.py` (extended from stage 4): type into the
      machine, screenshot, reset.
- [ ] A microcode debugger in the spirit of the Spy: stop, show registers,
      step a microinstruction.
- [ ] A system menu: choose a disk image, reset, cold or warm boot.
- [ ] `README.md` and `documents/limits.md`: what works and what does not.

## Testing

- **Disassembly check:** the MCR band against the microcode source.
- **Microprogram tests:** small microprograms for each instruction format.
- **Boot test** (`make test`): the PC build boots headless to the listener,
  types forms in through the keyboard, and reads the results from the TV
  memory as text.
- **Twin check:** every test that can runs on both builds and gives the same
  answer.
