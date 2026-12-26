# What the emulator provides, and how the hosts supply it

The machine side is in `devices.md`. This is how the PC and the board
provide it. The board's own parts (processor, PSRAM, HDMI bridge, USB hub,
SD card) and how the library drives them are as
`/aux/claude/c65-emulator/documents/hardware.md` and
`/aux/claude/smalltalk/documents/hardware.md`. The library comes from there
(stage 2), so only what is different for the CADR is here.

## Effective CPU speed

Measured 2026-12-21 with the stage 4 speed probe (`apps/cadr/main.c`),
in microinstructions a second. A real CADR does about 5 million (3–4
million with memory waits).

| | MPY/DIV loop | Mixed loop | PROM to the disk | vs a real CADR |
| --- | --- | --- | --- | --- |
| Board (ESP32-P4, 360 MHz, one core) | 1.71 million | 1.41 million | 505,079 in about 0.2 s | about 30–45% |
| PC (`make run`) | 103 million | 115 million | – | about 20–30 times |

- *MPY/DIV loop*: the microcode's own `MPY` and `DIV` (`uc-arith.lisp`),
  called over and over from UCADR 323 loaded from `ucadr.mcr`.
- *Mixed loop*: ALU, LDB, a main memory read (PSRAM on the board), a PDL
  push and pop, and a DISPATCH.
- Control memory is in internal SRAM; putting the core's code in IRAM
  made no difference (1.83/1.48 million from flash, 1.71/1.42 from IRAM,
  within noise). A calibration loop (100 million multiply-adds in 1.12 s,
  about 4 cycles each) shows the task has the whole core, so the core
  costs about 200 CPU cycles a microinstruction on the board (about 40
  on the PC).
- Where things run: in this measurement the processor was in the main
  task on core 0, with USB and sound on core 1. The processor can only
  use one core (one microinstruction after another), so moving work to
  the other core does not raise these figures; it keeps them as the
  devices arrive. The layout from stage 4 on: the processor alone on core
  1, everything else on core 0 (`plan.md`).
- **Below the 2 million target**: the core is redesigned (pre-decoded
  microinstructions, 32-bit fields, fewer unpredictable branches) before
  stage 5 (`plan.md`, stage 4). This table is updated after.

## Memory

| | PC | Board |
| --- | --- | --- |
| Main memory | 1M words (4 MB) by default, `-memory <words>`, multiple of 16K, at most 3,932,160 | In PSRAM (32 MB: up to the maximum fits, with room for the frame buffer) |
| Control memory (16K × 48 bits), dispatch memory, A memory, PDL buffer, SPC stack, maps | Host memory | On-chip SRAM, decoded form, as far as it fits (about 570K free); sized in the stage 4 speed probe |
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
  Olimex's timing). 963 lines do not fit. **Decided (2026-12-21): pan, for
  now** (choice 2 below); the others stay open for later. The choices were:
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
twice), so a three-button mouse is best; with two buttons, the middle
button is left and right pressed together. The position counters move by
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
