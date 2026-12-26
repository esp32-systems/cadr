# Microinstructions and microcode files

The instruction formats field by field, and the files the microcode comes
in. What the fields do is in `processor.md`. Sources: AI Memo 528; the
assembler's symbols `sys/sys/cadsym.lisp` (which settles the ALU-op
encoding, where the memo's table is wrong); `sys/doc/mcrdoc.text`; and the
files themselves, read on 2026-12-21. Values in octal.

## The microinstruction (48 bits, plus parity)

### Fields common to every instruction

| Bits | Field |
| --- | --- |
| 48 | Odd parity (not stored in MCR files; never checked by the emulator) |
| 47 | unused |
| 46 | Statistics: count this instruction |
| 45 | ILONG: slow clock (no effect in the emulator) |
| 44–43 | Opcode: 0 ALU, 1 JUMP, 2 DISPATCH, 3 BYTE |
| 42 | POPJ: return after the next instruction |
| 41–32 | A source address (DISPATCH: dispatch constant, and the A source for a dispatch memory write) |
| 31–26 | M source: bit 31 = 0, bits 30–26 M memory address; bit 31 = 1, functional source |
| 11–10 | Misc function: 0 none, 1 HALT-CONS (halt the machine: `cadsym.lisp`; the memo says unused), 2 write dispatch memory (DISPATCH), 3 LC modifies the rotate field |

### ALU (opcode 0)

| Bits | Field |
| --- | --- |
| 25–14 | Destination: bit 25 = 1, bits 23–14 A address; bit 25 = 0, bits 23–19 functional destination, 18–14 M address |
| 13–12 | Output bus: 0 byte extractor (illegal here), 1 ALU, 2 ALU shifted right, 3 ALU shifted left |
| 9 | unused |
| 8–3 | ALU-OP: 00–17 Boolean, 20–37 arithmetic (rows 0–17 of the 74181 table), 40–77 conditional (40 multiply step, 41 divide step, 45 remainder correction, 51 divide first step) |
| 2 | Carry in |
| 1–0 | Q control: 0 none, 1 shift left, 2 shift right, 3 load |

### BYTE (opcode 3)

| Bits | Field |
| --- | --- |
| 25–14 | Destination, as ALU |
| 13 | MR: mask rotate |
| 12 | SR: source rotate |
| 9–5 | Length minus 1 |
| 4–0 | Rotate count (left) |

### JUMP (opcode 1)

| Bits | Field |
| --- | --- |
| 25–12 | New PC |
| 9 | R: return (pop the PC) |
| 8 | P: push (call) |
| 7 | N: don't execute the next instruction if the jump is taken |
| 6 | Invert the condition |
| 5 | 0: test a bit of the M source; 1: internal condition |
| 4–0 | Rotate count (bit test), or condition: 1 M<A, 2 M≤A, 3 M=A, 4 page fault, 5 page fault or interrupt, 6 page fault or interrupt or sequence break, 7 always |

R and P both set: write control memory (`processor.md`, Control).

### DISPATCH (opcode 2)

| Bits | Field |
| --- | --- |
| 25 | With a CALL and N = 1, push this instruction's own address |
| 24 | Advance the instruction stream |
| 23 | unused |
| 22–12 | Dispatch memory address |
| 9–8 | Take the low address bit from the level 2 map at MD (bit 8: map bit 18; bit 9: map bit 19) |
| 7–5 | Byte length (not minus 1), 0–7 |
| 4–0 | Rotate count (left) |

### Dispatch memory word (17 bits, plus parity)

| Bits | Field |
| --- | --- |
| 17 | Odd parity (written; never checked) |
| 16 | R |
| 15 | P |
| 14 | N |
| 13–0 | New PC |

R/P/N are the JUMP's bits 9–7 moved up by 7. Checked on the System 100
MCR1 band: all 2048 entries use only bits 17–0 and have odd parity over
those 18 bits. That the order is R, P, N from the top is from the memo and
`cadsym.lisp`; the stage 3 disassembler confirms it against the source.

## MCR files (microcode bands)

A microcode band (partition MCRn) holds an MCR file: little-endian 32-bit
words, in sections, each starting with a type word:

| Type | Section |
| --- | --- |
| 1 | Control memory: start address, count, then count pairs of words: the high word (instruction bits 47–32, in its low 16 bits) and the low word (bits 31–0) |
| 2 | Dispatch memory: start address, count, then count words (17 data bits and the parity bit) |
| 3 | Main memory: number of 256-word blocks, block number of the data relative to the start of the band, physical address. The data is not inline: the PROM reads the blocks from the band to that address with the disk controller. A count of 0 is ignored. |
| 4 | A/M memory: start address, count, then count words. The PROM treats this section as the end of the file. |

Checked on the four files we have (`stage 3: scripts/mcr.py` will do this
properly):

| File | I | D | Main | A |
| --- | --- | --- | --- | --- |
| System 100 disk, MCR1 (UCADR 323) | 0, 12449 words | 0, 2048 | 4 blocks from band block 110 to 1400 | 0, 1024 |
| `ubin/ucadr.mcr` (the same) | same | | | |
| `ubin/promh.mcr` (the PROM, assembled for RAM) | 0, 454 | 0, 2048 | 4 from 16 to 1400 | 0, 1024 |
| System 78 disk, MCR1 (microcode 841) | 0, 10437 | 0, 2048 | 2 from 94 to 1400 | 0, 1024 |

The files in `sys/ubin/` are stored with the two 16-bit halves of each
word swapped (the Lisp Machine's 16-bit file words); the bands on disk are
not. The main memory section at physical 1400 is the micro-code symbol
area, which the microcode later uses.

## The PROM

The boot PROM's program is `sys/ucadr/promh.text`: 454 instructions.
`ubin/promh.mcr` is assembled **as the PROM** (PROM = T): it starts at 0
with `(JUMP GO)` and has the PROM-only code at 6–11 (the loop at 6 shared
with the RAM microcode, and the HALT-CONS at 10 if the jump into RAM
fails); the RAM version would start at 27000 (`promh.text`, lines 77–91).
So its control memory section is the PROM image, used as it is. Its
dispatch and A memory sections are what the PROM writes itself and are
not needed. The Bitsavers dumps (`bootproms/cadr_1-6.bin`, 6 × 512 bytes)
are a PROM of some other date; their bit order was not worked out (only a
third of the words match `promh.mcr` in the obvious arrangement), and they
are not needed.

## Symbol files

`ubin/ucadr.sym` lists the assembler's symbols (for the disassembler and the
trace), `ucadr.tbl` the microcode error table, `ucadr.locs` the memory used
(I-MEM 30241, D-MEM 3615, A-MEM 1176, M-MEM 40, octal).

## What the microcode uses (`scripts/udis.py -check`)

Run on 2026-12-21 over the three microcode files; counts for System 100's
UCADR 323 (12,449 instructions): ALU 5469, JUMP 4257, BYTE 2179,
DISPATCH 544; 435 with the POPJ bit; every functional source and
destination in `processor.md` except source 4; all seven jump conditions;
dispatch map bits 1 and 2; misc functions 1 (3 times), 2 (once, writing
the dispatch memory) and 3 (65). One I-MEM-WRITE.

Things the check found:

- **All-zero words** (UCADR 3–5, 161–163 and others; the PROM 1–5): an
  ALU instruction with output select 0 (the byte extractor). As executed,
  the byte extractor with a zero rotate, zero length (1 bit) and MR = SR =
  0 gives (M AND 1) OR (A AND NOT 1) into M-GARBAGE: harmless. Treated as a
  no-op.
- **Misc function 1, HALT-CONS**: in the PROM's error loops, and 3 times
  in UCADR (its halt routines). The emulator stops and reports the PC.
- **Functional sources 15 and 26** (UCADR 20535 and 20705, in
  `uc-stack-closure.lisp`): bugs in the source, where both operands are
  M-side (`((M-2) SUB VMA M-A)`, `(JUMP-NOT-EQUAL PDL-INDEX M-2 ...)`), so
  the assembler ORed the two M fields together. The hardware's result for
  these unused codes is not documented; the emulator returns 0 and logs
  the first use. Both are on rarely taken paths.
- The multiply and divide routines (`MPY`, `DIV`, `uc-arith.lisp`)
  disassemble instruction for instruction as the source; `DIVIDE-LAST-STEP`
  appears as ALU-OP 41 without the output shift, as `cadsym.lisp` says.
