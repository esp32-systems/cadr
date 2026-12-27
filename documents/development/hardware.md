# What the emulator provides, and how the hosts supply it

The facts about the real machine are in five pages. Each says which were checked, and how.

| | |
| --- | --- |
| `processor.md` | The processor : its memories, pipeline, ALU, stacks and instruction stream |
| `microcode.md` | The microinstruction's fields, and the MCR file |
| `memory.md` | The maps, page faults, and the physical addresses |
| `devices.md` | The disk, display, keyboard, mouse, clocks and Chaosnet |
| `disk-format.md` | The disk image |

This page is how the PC and the board do the machine's part. The board itself is as in the other projects.

## The processor's speed

A real CADR does about 5 million microinstructions a second, or 3 to 4 million with its memory waits.

| | Registers only | Memory, stacks, calls | Multiplying |
| --- | --- | --- | --- |
| The PC, now | 720 million | 360 million | 320 million |
| The PC, with the old core | 103 to 115 million in other loops | | |
| **The board, counted : its instructions for each microinstruction, now** | 20 | 27 | 28 |
| The same, with the old core | 158 | 167 | 176 |
| **The board, expected, not measured** | 11 to 13 million | 8 to 10 million | 8 to 9 million |

- `source/tests/speed` has the loops, and logs the figures. **The new core hasn't been run on the board**, as that needs the owner's word.
- The counts are from the board's own compiler, with a small RISC-V simulator that isn't in the repository (26th December 2026). It knows nothing of caches or wrongly guessed jumps.
- The old core was measured on the board on 21st December 2026 : 1.41 and 1.71 million a second, which is 210 to 255 of its cycles. So an instruction took about 1.4 cycles. The expected figures allow 1.4 to 1.6.
- They are for control memory in internal RAM. It is 256K in one piece, so `main.c` asks for it before anything else. If there isn't room it is in PSRAM, and that is logged.

## Memory

| | PC | Board |
| --- | --- | --- |
| Main memory | 1M words (4 MB) by default, `-memory <words>`, multiple of 16K, at most 3,932,160 | In PSRAM (32 MB: up to the maximum fits, with room for the frame buffer) |
| Control memory (16K × 48 bits), dispatch memory, A memory, PDL buffer, SPC stack, maps | Host memory | On-chip SRAM : 256K for control memory, decoded, and 27K for the rest. Control memory as it was written, 128K, is in PSRAM |
| TV memory (32K words, 23,112 shown) | Host memory | On-chip SRAM or PSRAM, decided in stage 7 |

## Disk

The disk image is a file on the storage: the PC's storage directory
(`-storage <dir>`, default `source/runtime/storage`), or the SD card's FAT
file system on the board. The image is opened read-write and accessed a
block (1 KB) at a time, with a small cache of recent blocks. The image is
270 MB (System 100), fine for FAT32 (under 4 GB). `-disk <file>` names it on
the PC; the board takes the first `*.img` on the card unless a menu choice
(stage 10) says otherwise.

**Storage pitfall**: the library opens files for reading *and* writing,
so seeking past the end of a file (FatFS `f_lseek`) extends it. Never find
a file's size by seeking to a large offset; read in chunks until a short
read, or use the directory entry. (Stage 4 did this once and grew two
small files on the card to 2 GB; deleting such a file takes over 10 s.)

## Display

The CADR screen is **768 × 963**, one bit per pixel, bit 0 of each word
leftmost; one bits white on black unless the control register's bit 2
(black on white) is set; the system sets it at start-up.

- **PC**: an SDL3 window at 768 × 963 (resizable; scaled to the window, by
  whole numbers when it fits). Changed lines are copied each frame.
- **Board**: the HDMI output is 1280 × 720 (the library's only mode,
  Olimex's timing). 963 lines do not fit. **Decided by the owner (2026-12-27):
  a 1024 × 1024 HDMI mode**, seen working on the board and the owner's
  monitor with a test picture, so the whole screen is shown at 1:1. Not
  written yet. The timing: 80 MHz pixel clock, 1248 × 1068 in all
  (60.02 Hz); across, front 32, sync 96, back 96; down, front 1,
  sync 3, back 40; horizontal polarity 1, vertical 0; 24 bits, two lanes at
  1500 Mbit/s. It reads 189 MB/s from the PSRAM, against 166 for
  1280 × 720. It replaces panning, decided on 2026-12-21 (choice 2 below).
  The choices then were:
  1. **A 1280 × 1024 HDMI mode** (SXGA, 108 MHz pixel clock): the screen at
     1:1, centred. Needs a new timing for the DSI and the LT8912B (2 lanes
     at 1500 Mbit/s carry about 125 Mpixel/s at 24 bits, so it should fit)
     and a monitor that takes it. Best if it works.
  2. **Pan**: 768 × 720 of the 963 lines at 1:1, the view following the
     mouse vertically, with the who-line (the status line at the bottom)
     always shown.
  3. **A shorter CADR screen**: the system can be told a smaller screen
     (`window/shwarm.lisp` has code to change the height and the sync
     program); 768 × 720 at 1:1, by a patch loaded at start-up. Changes
     the system, so the last resort.
  4. Scaled to 720 lines (× 0.75): every pixel visible, but 1-bit text
     scaled that way is hard to read. Not proposed.

## Keyboard

The emulator sends the system **new keyboard** characters (source ID 1):
a key-down code when a key is pressed and a key-up code when it is
released; the system does all the shifting. Key codes come from the
system's table (KBD-NEW-TABLE, stage 7).

The Lisp Machine keyboard has keys the PC keyboard lacks. Proposed map
(PC key → Lisp Machine key), to be completed in stage 7:

| PC key | Lisp Machine key |
| --- | --- |
| letters, digits, punctuation | the same |
| Shift, Control | Shift, Control |
| Left Alt | Meta |
| Right Alt (AltGr) | Super |
| Left Windows/GUI | Hyper |
| Right Windows/GUI, Menu | Top, Greek |
| Caps Lock | Caps Lock |
| Backspace | Rubout |
| Return | Return |
| Tab | Tab |
| Escape | Escape (Alt Mode) |
| F1 | Terminal |
| F2 | System |
| F3 | Network |
| F4 | Abort |
| F5 | Clear Input |
| F6 | Help |
| F7 | Macro |
| F8 | Call |
| F9 | Break |
| F10 | Resume |
| F11 | Status |
| F12 | End |
| Insert | Line |
| Delete | Clear Screen (Page) |
| Home, End, Page Up, Page Down | Hand left, Hand right, Hand up, Hand down |
| Pause | Hold Output |
| Scroll Lock | Mode Lock |

Escape goes to the machine, so the PC runtime does not quit on Escape (as
in the Smalltalk project). The window's close button, or a host-only key
combination, quits.

Booting from the keyboard: on the CADR, both Control and both Meta keys
held with another key boot the machine (the memo, "Self Bootstrapping";
the new keyboard sends a boot character, 46 octal for a cold boot and 62
for a warm boot, `kbds.text`). The
emulator provides the same through its own menu (stage 10) instead of
sending boot characters.

## Mouse

Three buttons: left → head (bit 14 of 764104), middle → middle (bit 13),
right → tail (bit 12). The system uses all three often (and clicks them
twice), so a three-button mouse is best; the middle
button is also Shift and the left button, or a turn of the wheel, as in
oberon (the owner, 2026-12-27). Whether the system itself gives a meaning
to Shift held with a click is to be checked. The position counters move by
the host mouse's motion (relative), and the host pointer is hidden over
the CADR screen.

## Clocks

The microsecond clock and the 60 Hz TV interrupt are taken from host time,
not from the count of microinstructions, so time keeps step with the real
world whatever the emulator's speed. The time of day is set from the host
clock through the network time service (stage 8), so the user is not
asked for it at boot.

## Sound

The keyboard speaker (toggled by any access to 764110) is the beep. The PC
plays a short tone through SDL audio; the board through its codec, as
`c65-emulator` does. Done when everything else works.
