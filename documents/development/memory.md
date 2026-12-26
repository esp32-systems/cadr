# Memory: the map, physical addresses, and memory size

Sources: AI Memo 528 ("Accessing memory", "The Bus Interface"),
`sys/doc/unaddr.text`, `sys/ucadr/uc-cold-disk.lisp`, `sys/ucadr/promh.text`.
Addresses in octal.

## Virtual addresses and the map

A virtual address is 24 bits (VMA<23–0>; the top 8 bits of VMA are kept
but ignored). Pages are 256 words; 32 pages make a block of 8192 words.

- **Level 1 map**: 2048 entries × 5 bits, indexed by address bits 23–13
  (the block). Its value selects a group of 32 entries in the level 2 map.
- **Level 2 map**: 1024 entries × 24 bits, indexed by (level 1 value << 5)
  | address bits 12–8. Each entry:

| Bits | Field |
| --- | --- |
| 23 | Access permission (1 = may access) |
| 22 | Write permission |
| 21–14 | Software bits (19 and 18 can be dispatched on: `processor.md`) |
| 13–0 | Physical page number |

Physical address = (physical page << 8) | VMA<7–0>: 22 bits of word address.

By convention (not hardware) the last 32 level 2 entries hold "no access"
descriptors and most level 1 entries point to them.

**Which address is mapped.** When a memory cycle starts, the VMA is
mapped. At all other times the map is addressed by **MD** bits 23–0: that is
what functional source 11 (MAP[MD]) reads and what the dispatch map bits
test.

**Writing the map** (destinations 23 VMA-WRITE-MAP and 33 MD-WRITE-MAP):
MD gives the address, VMA the data. VMA<26> = 1 writes the level 1 entry
from VMA<31–27>; VMA<25> = 1 writes the level 2 entry from VMA<23–0> (the
level 1 entry, already written, supplies part of its address). The write
happens in the next cycle; that cycle must not use the map.

**Reading the map** (source 11): bit 31 write fault on the last cycle,
bit 30 access fault on the last cycle, 29 zero, 28–24 the level 1 entry,
23–0 the level 2 entry, for the address in MD.

## Memory cycles and page faults

- Start read: destinations 21 (VMA), 31 (MD). Start write: 22 (VMA), 32
  (MD: the VMA from before, so a read can be followed by a write to the
  same address).
- When the cycle starts, the level 2 entry for the VMA is checked. Read
  needs bit 23; write needs bits 23 and 22. If allowed, the cycle is done
  (in the emulator at once: MD ← memory for a read, memory ← MD for a
  write). If not, the cycle is not done, the page fault condition is set,
  and source 11 bits 31/30 tell which. The fault condition stays until the
  next cycle starts.
- The JUMP conditions 4–6 test it. The microcode tests it in the
  instruction after starting a cycle; its page fault handler
  (`uc-page-fault.lisp`) does the rest in microcode.
- Instruction fetches started by the instruction stream (`processor.md`) are
  reads like any other.

## Physical address space

22-bit word addresses:

| Physical address | What |
| --- | --- |
| 0 – 16777777 | Xbus memory (main memory, as much as is fitted) |
| 17000000 – 17377777 | Xbus I/O: the TV memory at 17000000–17077777, the TV control at 17377760, the disk controller at 17377774–17377777 (`devices.md`) |
| 17400000 – 17777777 | The Unibus: each word address is one 16-bit Unibus word (Unibus byte address = (word − 17400000) × 2), in bits 15–0, with 31–16 read as zero |

Main memory therefore can be at most 17000000 words (3,932,160 words,
15 MB). On the board it is in PSRAM.

**Non-existent memory.** A read of an address with nothing there must not
return what was last written. The microcode relies on this to find the
memory size (below). The emulator returns 0 for a read of unfitted memory
or an unused I/O address, ignores the write, and sets the bus interface's
NXM error bit (Unibus 766044) if the software turns out to look at it.

## How the microcode finds the memory size

The cold boot code (`uc-cold-disk.lisp`, "Determine size of main memory")
writes 37 to physical addresses 40000, 100000, 140000 … (16K-word steps)
and reads each back; the first address that does not read back 37 is the
memory size. It is stored in the system communication area
(%SYS-COM-MEMORY-SIZE), and the page hash table and physical page data
are sized from it.

So **main memory must be a multiple of 16K words**. Proposed default:
1M words (4 MB), as a well-equipped CADR had; selectable from 256K words
up to 3,932,160 words (`-memory` on the PC). The PROM uses the first page
of physical memory and saves it to disk block 1 first (`promh.text`,
SAVE-A-PAGE).

## Virtual address conventions (microcode, not hardware)

From `unaddr.text`; the microcode sets up the map for these itself, the
emulator does nothing special:

| Virtual | What |
| --- | --- |
| 76776000 – 76777777 | A memory 0–1777 (done in microcode) |
| 77000000 – 77377777 | The Xbus I/O space (physical 17000000–17377777) |
| 77400000 – 77777777 | The Unibus (physical 17400000–17777777) |

Lisp's %UNIBUS-READ and %UNIBUS-WRITE use the last.

## Main memory parity

The CADR's memory had parity or ECC, and parity errors could trap to
microcode location 0 (Spy mode register TRAPENB). The emulator never makes
a parity error; the trap is not emulated.
