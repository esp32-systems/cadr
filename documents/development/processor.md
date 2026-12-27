# The CADR processor, as the microcode sees it

What the emulator must do, exactly, for the microcode to run. Instruction
fields are in `microcode.md`; the memory map in `memory.md`; devices in
`devices.md`.

Sources: AI Memo 528 (*CADR*, 1979; the keyed-in text
`cadr-sources/unlambda/memo528.txt`, checked against the scan), the PROM and
microcode sources in `cadr-sources/extract/sys-100/sys/ucadr/`. Numbers are
decimal unless marked octal; field values and addresses are octal, as in
the memo. Bit 0 is the least significant bit.

## Registers and memories

| Name | Size | What |
| --- | --- | --- |
| Control memory (I-MEM) | 16K × 48 bits (plus parity) | The microprogram. Writable (JUMP with R and P set). |
| PROM | 512 × 48 | Replaces the low control memory addresses while enabled (the Spy mode register's PROMDISABLE bit is 0; the memo says the first 1K). Runs at boot. Source `ucadr/promh.text`, assembled `ubin/promh.mcr`; dumps in `bootproms/`. |
| A memory | 1024 × 32 | A-bus source; destination when the destination field's top bit is 1. |
| M memory | 32 × 32 | M-bus source. Writes to M memory also write the same A memory address, so A 0–37 (octal) mirror M 0–37. |
| PDL buffer | 1024 × 32 | Stack cache, addressed by the PDL pointer or the PDL index. |
| PDL pointer | 10 bits | Up/down counter. Decremented after a pop read; incremented before a push write. |
| PDL index | 10 bits | Plain register. |
| SPC stack | 32 × 19 bits | Micro subroutine return stack: bits 13–0 return address, 18–14 software bits (bit 14 is the macroinstruction-fetch flag). |
| SPC pointer | 5 bits | Wraps; no overflow detection. |
| Dispatch memory | 2048 × 17 bits (plus parity) | Each entry: bits 13–0 new PC, 14 N, 15 P, 16 R (see `microcode.md`). |
| PC | 14 bits | Address of the next instruction to fetch. |
| OPCs | 8 × 14 bits | The last 8 PC values; the oldest is readable (functional source 6). |
| Q | 32 | Multiply/divide register. |
| VMA | 32 (24 used) | Virtual memory address. |
| MD | 32 | Memory data. |
| LC | 26 bits | Location counter: byte address of the next macroinstruction unit. |
| Interrupt control | 4 bits | Written by functional destination 2 from bits 29–26: 26 sequence break, 27 interrupt enable, 28 bus reset, 29 LC byte mode. Read in LC source bits 29–26. |
| Dispatch constant | 10 bits | Loaded from IR<41–32> by every DISPATCH; readable as functional source 0. |
| OA register | (pseudo) | Destinations 16/17 OR data into the next instruction (below). |
| Statistics counter | 32 | Counts instructions with IR<46> set; halts on overflow if enabled. |
| Level 1 map, level 2 map | 2048 × 5, 1024 × 24 | Virtual memory map (`memory.md`). |

## The cycle and the pipeline

The CADR fetches the next instruction while executing the current one.
The emulator models this as: each step executes the instruction in IR,
then IR ← the instruction already fetched, and the fetch address is
chosen by what the executed instruction did.

- **The instruction after a transfer is executed** (JUMP, DISPATCH, POPJ),
  unless the transfer's N bit is set, in which case it is fetched but
  executed as a no-op (the cycle is lost). Only a transfer that is taken
  counts: a JUMP whose condition fails continues normally.
- **POPJ bit** (IR<42>, any instruction): a RETURN after the next
  instruction, as if a RETURN without N were executed in this instruction.
  In a DISPATCH, a JUMP or CALL taken from the dispatch memory overrides it.
- A transfer in the instruction that is itself executed under a previous
  transfer takes effect after it: two XCT-NEXT jumps in a row interleave
  (memo, "Timing").
- **CALL** pushes the return address: the address of the instruction after
  the one executed next (PC+2 in straight-line code) when N is 0, or the
  address of the instruction that is skipped (PC+1) when N is 1. A
  DISPATCH with IR<25> set and N **1** pushes its own address, so the dispatch
  is redone on return. (The memo says N 0 in one place and N 1 in another. The
  schematic has N 1, and so do all 183 of UCADR's.) The software bits pushed are 0.
- **RETURN** pops the SPC stack into the PC (low 14 bits). It has a
  pass-around: an instruction may return to an address pushed by the
  instruction before it.
- **Pass-around** for A and M memory: a read of a location written by the
  previous instruction sees the new value. (The emulator writes at once,
  which gives the same result.) The SPC stack read as an M source
  (sources 1 and 14) has **no** pass-around: it sees the stack before a
  push made by the previous instruction. The map has none either: the
  instruction after a map write must not use the map.
- **Delayed writes**: the map is written, and the PDL buffer and SPC stack
  written by functional destinations, in the following cycle (Flag
  Register 2: WMAPD, PDLWRITED, SPUSHD, DESTSPCD). Whether any microcode
  depends on the delay is to be checked in stage 4; the emulator writes at
  once unless it does.

## Sources

The A source is always A memory, IR<41–32>. The M source, IR<31–26>, is M
memory if IR<31> is 0, otherwise a functional source:

| Code | Source |
| --- | --- |
| 0 | Dispatch constant |
| 1 | SPC pointer in bits 28–24, SPC data (top of stack) in 18–0 |
| 2 | PDL pointer (bits 9–0) |
| 3 | PDL index (bits 9–0) |
| 4 | PDL buffer at the index, and the pointer is decremented ("useless") |
| 5 | PDL buffer at the index |
| 6 | OPC (bits 13–0) |
| 7 | Q |
| 10 | VMA |
| 11 | MAP[MD]: 31 write fault on the last cycle, 30 access fault on the last cycle, 29 zero, 28–24 level 1 map, 23–0 level 2 map, for the address in MD |
| 12 | MD. Waits for a read in progress. |
| 13 | LC, with status in the high bits: 31 need-fetch, 30 zero, 29 byte mode, 28 bus reset, 27 interrupt enable, 26 sequence break |
| 14 | SPC pointer and data, then pop |
| 24 | PDL buffer at the pointer, then pop |
| 25 | PDL buffer at the pointer |

Others are reserved; their effect is to be checked against the schematic
only if the microcode uses one.

## Destinations

IR<25–14>. If IR<25> is 1, IR<23–14> is an A memory address. If 0,
IR<23–19> is a functional destination and IR<18–14> an M memory address
(written as well, and so also A memory at the same address):

| Code | Destination |
| --- | --- |
| 0 | none |
| 1 | LC |
| 2 | Interrupt control (bits 29–26) |
| 10 | PDL at the pointer |
| 11 | PDL at the pointer, push |
| 12 | PDL at the index |
| 13 | PDL index |
| 14 | PDL pointer |
| 15 | SPC data, push (low 19 bits) |
| 16 | OA register low: OR bits 25–0 into the next instruction's bits 25–0 |
| 17 | OA register high: OR bits 21–0 into the next instruction's bits 47–26 |
| 20 | VMA |
| 21 | VMA, start read |
| 22 | VMA, start write |
| 23 | VMA, write map |
| 30 | MD |
| 31 | MD, start read |
| 32 | MD, start write |
| 33 | MD, write map |

The Q register is loaded by the ALU instruction's Q control, from the ALU
output (before the output-bus shift), not by a destination.

## ALU

The ALU is a 74181 (with a 74182 for carry look-ahead). The ALU
operation field is IR<8–3>; IR<2> is the carry in. With IR<8> = 0,
IR<7> = 0 selects a Boolean function and IR<7> = 1 an arithmetic one, in
both cases numbered by IR<6–3> as in the memo's table.

**The memo's table header is the wrong way round** (it says Boolean when
IR<7> = 1). The assembler's definitions (`sys/sys/cadsym.lisp`) settle it:
SETZ is ALU-OP 00, AND 01, SETM 03, XOR 06, SETO 17 (Boolean, IR<7> = 0);
ADD is ALU-OP 31 (arithmetic row 11, carry 0: M + A), SUB is ALU-OP 26 with
carry 1 (row 6: M − A), M+1 is 34 with carry 1, M+M is 37. So the ALU-OP
values used below are the 6-bit field IR<8–3>:

| ALU-OP (octal) | Carry | Name | Result |
| --- | --- | --- | --- |
| 00–17 | – | Boolean: SETZ, AND, ANDCA, SETM, ANDCM, SETA, XOR, IOR, ANDCB, EQV, SETCA, ORCA, SETCM, ORCM, ORCB, SETO | as Lisp BOOLE, on M and A |
| 26 | 1 | SUB | M − A |
| 26 | 0 | M−A−1 | |
| 31 | 0 | ADD | M + A |
| 31 | 1 | M+A+1 | |
| 34 | 1 | M+1 | |
| 37 | 0 | M+M | |
| 37 | 1 | M+M+1 | |
| 23 | 0 | M−1 | |

The emulator computes every arithmetic function as the 74181 does (the
memo's table, rows 0–17), so the rarely used ones are right too. The carry
out of bit 31 is kept for the conditional operations and jump conditions.

**Output bus** (IR<13–12>): 1 ALU output; 2 ALU output shifted right one,
with the true sign (bit 32 of the result, regardless of overflow) shifted
in; 3 ALU output shifted left one, with Q<31> shifted in. (0 is the byte
extractor, used by BYTE instructions.)

**Q control** (IR<1–0>): 0 nothing; 1 shift left, Q<0> ← NOT ALU<31>;
2 shift right, Q<31> ← ALU<0>; 3 load from the ALU output.

**Conditional operations** (IR<8> = 1, code in IR<7–3>; the assembler's
names and full encodings from `cadsym.lisp`):

- 0 (ALU-OP 40) MULTIPLY-STEP: ADD if Q<0> = 1, else SETM; assembled with
  output shift right and Q shift right.
- 1 (ALU-OP 41) DIVIDE-STEP, with Q shift left and output shift left: if Q<0> = 1 (not "too much subtracted") subtract A, else
  add A; add and subtract exchange if A is negative; output shift left,
  Q shift left.
- 11 (ALU-OP 51) DIVIDE-FIRST-STEP: as divide step, with the flag forced off.
- 5 (ALU-OP 45) DIVIDE-REMAINDER-CORRECTION-STEP: add if the flag is set, otherwise SETM (with
  the exchange for negative A); no shift, Q unchanged.
- DIVIDE-LAST-STEP is not a separate code: ALU-OP 41 with Q shift left
  and a normal output bus (no left shift).

The exact bit-level behaviour (what selects add or subtract, which bit
feeds the shifts) is taken from the memo's description and checked against
the microcode's multiply and divide routines (`uc-arith.lisp`) by test.

## Byte extractor

Rotate the M source left by 0 (SR = 0) or by the rotation count (SR = 1),
giving R. The mask: right mask index = 0 (MR = 0) or the rotation count
(MR = 1); left mask index = (right index + length−1) mod 32; mask = left
mask[left index] AND right mask[right index], where left mask[i] is ones
in bits i..0 and right mask[i] is ones in bits 31..i. Result = (R AND mask)
OR (A AND NOT mask). A byte that overflows the top of the word gives a
zero mask (the result is the A source), because of the mod 32.

- MR=0 SR=1: LDB (right-justified byte, unmasked bits from A).
- MR=1 SR=0: selective deposit.
- MR=1 SR=1: DPB.

The same rotator serves JUMP (bit test: rotate, test bit 0) and DISPATCH
(rotate, keep the low *length* bits).

## Control

- **JUMP**: condition = bit 0 of the rotated M source (IR<5> = 0), or an
  internal condition (IR<5> = 1): 1 M < A, 2 M ≤ A, 3 M = A, 4 page fault,
  5 page fault or interrupt, 6 page fault or interrupt or sequence break,
  7 always. IR<6> inverts it. If true, the R/P bits give BRANCH, CALL,
  RETURN or I-MEM WRITE (both set). An I-MEM WRITE writes the A source
  bits 15–0 to IR<47–32> and the M source to IR<31–0> at the new PC: it
  acts as a CALL, writes on the next cycle, then returns; the instruction
  after it should have N set.
  **Comparisons are signed** (settled 2026-12-21): the ALU has a 33rd
  bit, so M − A − 1 has the true sign. The microcode depends on it: `DIV`
  tests the dividend's sign with `(JUMP-GREATER-OR-EQUAL M-1 A-ZERO DIV1)`,
  and the emulator's run of `MPY`/`DIV` agrees with C on 4,000 random pairs.
- **DISPATCH**: rotate the M source, keep the low IR<7–5> bits, OR with
  IR<22–12>; read the dispatch memory there for new PC, R, P, N. P=1 R=1
  means fall through ; its N bit still skips the next instruction (40 of UCADR's
  entries do). IR<9–8> non-zero: the low address bit comes from the
  level 2 map at MD (bit 18 if IR<8>, bit 19 if IR<9>, ORed). The memo says 14 and 15 ;
  the schematic, `cadsym.lisp` (DISPATCH-ON-MAP-18, -19) and the transporter say 18 and 19. Misc function
  2 instead writes the dispatch memory from the A source (low 17 bits plus
  parity bit 17). IR<24>: advance the instruction stream.
- **Misc function** (IR<11–10>): 2 write dispatch memory (DISPATCH only),
  3 modify the rotate field from the LC (instruction stream).

## The instruction stream

Macroinstructions are 16 bits (halfword mode) or 8 (byte mode, interrupt
control bit 29).

- A RETURN to an SPC entry with bit 14 set ends a macroinstruction: in the
  next cycle the LC advances by 2 (or 1). If a new word is needed (the LC
  was at the start of a word, or the LC was written since the last fetch),
  VMA ← unadvanced LC / 4 and a read starts; otherwise the return address
  is altered by forcing bit 1 to 1, skipping the two instructions that
  would have handled the fetch.
  **"In the next cycle" matters.** The instruction after the RETURN is still
  done, and has to find VMA, MD and the LC as they were. UCADR has some that
  look, such as `(M-T) ADD VMA 1` at 5753. When the emulator advanced with the
  RETURN itself, that one got the wrong number, and Lisp stopped as soon as
  the System Menu was called (27 December 2026). Where the RETURN goes is
  still decided at once.
- DISPATCH with IR<24> set advances the stream the same way, without
  altering the return address; the microcode tests need-fetch (LC source
  bit 31) itself.
- Misc function 3: in halfword mode IR<4> ^= NOT LC<1>; in byte mode
  IR<4> ^= NOT (LC<1> XOR LC<0>) and IR<3> ^= NOT LC<0>. The memo's formulas have no NOT,
  but its description of the effect needs them, and the schematic has them. In byte mode the
  gates give the bytes in the order 0, 3, 2, 1, which looks odd ; nothing here uses it. So the instruction can be
  coded for the low unit of the word.

## Memory cycles

VMA and MD are loaded at the end of the instruction; the map is read in
the next cycle (the instruction there should test the page fault
condition); if there is no fault the cycle starts. Reading MD (source 12)
or touching VMA, MD or the map while a cycle is in progress waits for it.
The page fault state stays until the next cycle starts. In the emulator a
memory cycle completes at once; only the fault state and the map timing
are kept. A main memory parity error trap (CALL to 0) is never raised.

## Traps and errors

Parity errors are never raised. The trap to location 0 (CALL with the
current and next instructions NOPed) happens only at boot, with the PROM
enabled.

## Diagnostic interface (the Spy)

Unibus 766000–766036. The PROM and the microcode use only the mode
register (766012): the PROM writes 4 (error stop enable) after clearing
the memories, and at the end writes 44 (also PROM disable) while it jumps
to location 6; the PROM and the loaded microcode share a loop at 6, so
once the write takes effect the next fetch comes from control memory and
the microcode runs (`promh.text`, "Turn off the PROM"). The cold boot code
writes 40 and 46 to it around its memory sizing (`uc-cold-disk.lisp`).
Only these are emulated (see `devices.md`); the rest of the Spy is for an
external debugger.
