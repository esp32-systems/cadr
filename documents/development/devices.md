# Devices

Every device is emulated **for function only** (plan.md, Rules): the
registers the PROM, the microcode and Lisp use, behaving as they expect,
with no timing beyond what the software needs. Transfers complete at once.
Addresses are octal: Xbus addresses are physical word addresses, Unibus
addresses are Unibus byte addresses (physical word = 17400000 + byte / 2;
`memory.md`).

Sources: AI Memo 528 (bus interface, Spy, disk), `sys/doc/unaddr.text`,
`sys/doc/iob.text`, `sys/doc/disk.text`, `sys/doc/kbds.text`, and the
microcode that drives them (`sys/ucadr/uc-interrupt.lisp`, `uc-disk.lisp`,
`uc-cold-disk.lisp`, `uc-chaos.lisp`, `uc-track-mouse.lisp`).

## Interrupts

The processor sees one interrupt line; a JUMP can test it (conditions 5
and 6) when interrupt control bit 27 (interrupt enable) is set. It is the
OR of the Unibus interrupt (bus interface status bit 15) and the Xbus
interrupt line (bit 14).

**Bus interface interrupt status, Unibus 766040** (the microcode reads it
at the start of every interrupt, `uc-interrupt.lisp`, INTR):

| Bit | Read |
| --- | --- |
| 0 | Disable interrupt grant |
| 1 | Local enable: **always 1** (no PDP-11 on the bus) |
| 9–2 | Vector of the last Unibus interrupt accepted |
| 10 | Enable Unibus interrupts |
| 11 | Interrupt stops grants (sets bit 0 when an interrupt is accepted) |
| 13–12 | Interrupt level |
| 14 | Xbus interrupt (read only): any Xbus device requesting |
| 15 | Unibus interrupt accepted, awaiting the processor |

Writing 766040 sets bits 0 and 10–13 (mask 36001); writing 766042 sets bits
2–9 and 15 (mask 101774: the microcode clears bit 15 there). When a Unibus
device (keyboard, interval timer, Chaosnet) requests an interrupt and bit
10 is set and bit 0 clear, its vector goes to bits 9–2 and bit 15 sets (and
bit 0, if bit 11 is set). Vectors: keyboard 260, Chaosnet 270, interval
timer 274, serial 264.

The microcode then: Unibus interrupt with vector 270 → Chaosnet handler;
274 → interval timer; otherwise looks the vector up in its table of
buffered devices (the keyboard). Xbus interrupt → reads the TV control
register (bit 4: the 60 Hz clock), then the disk status (bit 3).

**Bus interface error status, Unibus 766044**: reads accumulated bus
errors (1 Xbus NXM, 10 Unibus NXM, ...); a write clears them. Emulated as
reading 0, unless NXM reporting turns out to be needed.

**Unibus map, 766140–766176**: 16 registers mapping Unibus 140000–177777
to Xbus pages, for Unibus DMA devices. No emulated device does DMA, so the
registers are only stored and read back.

## The Spy (diagnostic interface), Unibus 766000–766036

Only the mode register is emulated (written by the PROM and the cold boot
code, `processor.md`). Bit layout from the CC debugger's description
(`sys/cc/lcadrd.lisp`, CC-MODE-REG-DESC), which agrees with the PROM
(writes 4, then 44) and the cold boot code (40, then 46):

| Write 766012 bits | |
| --- | --- |
| 1–0 | Speed: 0 ultra slow, 1 slow, 2 normal, 3 fast. Ignored. |
| 2 | Error stop enable. Ignored (there are no parity errors). |
| 3 | Statistics stop enable. Ignored. |
| 4 | Parity trap enable. Ignored. |
| 5 | PROM disable: 1 = fetch from control memory; 0 = the PROM over the low addresses. |
| 6 | Reset. |
| 7 | Boot: reset and start in the PROM (a cold boot). |

The other Spy registers read 0; the statistics counter is not emulated.

## Disk controller, Xbus 17377774–17377777

One Trident T-300 unit, the disk image file on storage. Geometry from the
image's label (815 cylinders, 19 heads, 17 blocks per track, 1024-byte
blocks); `disk-format.md`.

**Read registers**

| Offset | |
| --- | --- |
| 0 STATUS | Bit 0 not active (1 = idle), bit 3 interrupt request, bit 8 not on cylinder (0), other error bits 0. Block counter (bits 31–24) counts up on each read, for software that waits for a rotational position. |
| 1 MEMORY ADDRESS | Bits 21–0: the last memory address used; bits 23–22: 0 (Trident). |
| 2 DISK ADDRESS | As written; after a transfer, the address of the last block transferred. Bits 30–28 unit, 27–16 cylinder, 15–8 head, 7–0 block. |
| 3 ECC | 0 |

**Write registers**

| Offset | |
| --- | --- |
| 0 COMMAND | Bits 3–0 command: 0 read, 10 read-compare, 11 write; 4 seek, 5 at ease (with 400 fault clear, 1000 recalibrate), 6 offset clear, 16 reset: all done at once and do nothing else. Bit 11 done interrupt enable, bit 10 attention interrupt enable. Clears the error bits. |
| 1 COMMAND LIST POINTER | Physical address of the CCW list. |
| 2 DISK ADDRESS | |
| 3 START | Do the command. |

**A transfer**: for each CCW (word at the CLP, CLP + 1, …): bits 23–8 are
the memory page, bit 0 "more". Transfer one 256-word block between that
page and the disk block at the disk address, then advance the disk address
(block, then head, then cylinder). Stop after the CCW with bit 0 clear.
Read-compare reads and compares, setting status bit 22 on a difference.
The controller is then idle; if bit 11 of the command is set it requests
an Xbus interrupt, which stays until the command register is rewritten
(the hardware's "idle interrupt").

Disk block number = (cylinder × 19 + head) × 17 + block; byte offset =
block number × 1024. The 32-bit words are little-endian in the image.

The PROM and the microcode wait for "not active" by polling or by the
interrupt; a transfer that completes before the next read of STATUS
satisfies both.

## TV, Xbus 17000000–17077777 and control at 17377760

- **Memory**: 768 × 963 pixels, one bit each, 24 32-bit words per line
  (`window/shwarm.lisp`: MAIN-SCREEN-WIDTH 768, MAIN-SCREEN-HEIGHT 963,
  LOCATIONS-PER-LINE 24). Within a word, bit 0 is the leftmost pixel ("bits
  numbered right-to-left", `uc-tv.lisp`). 963 × 24 = 23,112 words of the
  32K-word window are visible. Ordinary memory to the processor; the
  emulator copies changed lines to the host's frame buffer.
- **Control register, 17377760**:

| Bit | |
| --- | --- |
| 2 | Black on white: 1 = one bits are black (`shwarm.lisp`, BLACK-ON-WHITE) |
| 3 | Thought to enable the interrupt, but the system never sets it, and needs the interrupt (seen running, 27 December 2026). So the emulator interrupts whatever it is |
| 4 | Vertical retrace interrupt flag: set 60 times a second, cleared by writing it 0 (`uc-interrupt.lisp`, INTRX0) |

The 60 Hz interrupt is the microcode's clock: it polls the mouse, counts
disk idle time, and triggers the scheduler's sequence breaks. The sync
program RAM (the other control registers, 17377761–17377767) is written
by the system to set the video timing: stored and ignored.

## I/O board (Unibus 764100–764166)

**Keyboard**

| Address | |
| --- | --- |
| 764100 read | Low 16 bits of the last character; reading clears CSR bit 5 |
| 764102 read | High 8 bits in bits 7–0 (bits 18–16: source ID) |
| 764110 any | Toggle the speaker (beep): may drive host sound later |

Characters are 24 bits. The system supports both the old keyboard (source
ID 7: key code in 5–0, shift, top, control, meta bits) and the **new
keyboard** (source ID 1: bit 8 key up, bits 6–0 key code, both up and down
sent, a reset code with bit 9). The emulator sends **new keyboard** codes
(the CADR's later standard, with Hyper, Super and the other keys), built
from host key presses and releases. The key code table (which key is which
code) is the system's KBD-NEW-TABLE; its source file is not in the System
100 tree (only uses of it are), so in stage 7 it is read from the running
band or from the keyboard firmware listing `io1/ukbd.lisp`. (Done: the
table is in `source/components/cadr/src/cadr_keyboard.c`.)

**Mouse**

| Address | |
| --- | --- |
| 764104 read | Bits 11–0 Y position, 12 left button, 13 middle, 14 right; clears CSR bit 4. (Seen running: bit 12 arrives in Lisp as the left one, `#/MOUSE-1-1`. The page said the reverse until 27 December 2026.) |
| 764106 read | Bits 11–0 X position (only differences matter) |

The microcode polls these on the 60 Hz interrupt (`uc-track-mouse.lisp`).
The emulator moves the counters by the host mouse's motion. (usim moves
the mouse to where the host pointer is; how the system's mouse
acceleration and the warping of the cursor interact is a stage 7 detail.)

**CSR, 764112**: bits 0–3 read/write (0 remote mouse, 1 mouse interrupt
enable, 2 keyboard interrupt enable, 3 clock interrupt enable); 4 mouse
ready, 5 keyboard ready, 6 clock ready (read only). A keyboard character
sets bit 5 and, if bit 2 is set, interrupts with vector 260.

**Clocks**

| Address | |
| --- | --- |
| 764120 read | Microsecond clock low 16 bits (latches the high half) |
| 764122 read | Microsecond clock high 16 bits |
| 764124 read | 60 Hz counter, 16 bits |
| 764124 write | Interval timer: interrupt (vector 274, if CSR bit 3) after n × 16 µs; clears CSR bit 6, which sets when it expires |

The microsecond clock follows host time. The real time of day comes from
the network (OZ's TIME service) or is typed at boot; `io/rtc.lisp` is for an
optional battery clock, not emulated unless the system needs it.

**General-purpose I/O, 764126**: reads 0.

**Chaosnet, 764140–764152** (vector 270): the `chaos` component. The other
machine is inside the emulator, so a packet is delivered as soon as it is sent.

| Address | |
| --- | --- |
| 764140 | CSR. Bit 15 receive done, 7 transmit done, 4 and 5 their interrupt enables; written, 3 clears the receiver, 13 resets it |
| 764142 read | This machine's address: 3050, MIT-LISPM-1 in System 100's table of hosts. With 0, Lisp stops in an error as it starts |
| 764142 write | The next word to send. The last is the address of the machine it is for |
| 764144 read | The next word received |
| 764146 read | How many bits are left, less one |
| 764152 read | Send it |

After what was sent, the receiver has three more words: who to, who from, and
the check.

A packet is 8 words and then up to 488 bytes: opcode (high byte), length, to,
its connection, from, its connection, packet number, and the last that was
read. AI Memo 628 has the protocol, `sys/doc/chfile.text` the FILE service, and
`network/chaos/qfile.lisp` what Lisp really sends, which isn't quite the same:
OPEN's answer has no version number, LOGIN's words are on one line, and
CREATE-DIRECTORY has a file's name on the end of the directory's.

## Not emulated

The serial port (764160), the Unibus map's DMA, the second disk controller,
the colour and grey TVs, the convolution box and the other lab devices in
`unaddr.text`. Reads of them return 0 and writes are ignored.
