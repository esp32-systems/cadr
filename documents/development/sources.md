# Where the facts, code and ROMs came from

Everything here is kept outside the tree, in `/aux/claude/cadr-sources/`.
Outside material is reference only: read, and used to check results, never
copied into the project. Downloaded 2026-12-21, lost, and downloaded again on
2026-12-26. `bitsavers.org` refuses scripts now, so the PDFs came from its mirror,
`https://bitsavers.trailing-edge.com`. The disk image and the PROM are the same,
byte for byte, as those of the 21st.

**Not there again yet :** `ocr/` (`tools/ocr_pdf.sh` makes it) and `pdf/cons/`.

## Hardware documents (`pdf/`, from Bitsavers, `https://www.bitsavers.org/pdf/mit/cadr/`)

| File | What |
| --- | --- |
| `AIM-528_CADR.pdf` | Knight, Moon, Holloway, Steele, *CADR*, AI Memo 528 (May 1979). 121 pages, scan only (OCR in `ocr/`). The processor, the microinstruction formats, the memory map, the bus interface, the Spy, the disk controller, the CONSLP assembler. **The main specification.** A keyed-in HTML version is `unlambda/memo528.html` (text: `unlambda/memo528.txt`); its figures are missing and a few bit numbers were lost, but it is easier to search. |
| `CADR_schematic.pdf`, `CADR4_wirelistPt1/2_Feb80.pdf` | The processor schematics and wire lists (scans). For questions the memo leaves open. |
| `BUSINT_schematic.pdf`, `BUSINT_wireList.pdf` | The bus interface (scans). |
| `LM-2/01_block.pdf` … `06_chaos.pdf` | Symbolics LM-2 (the CADR as sold) prints: block diagram, bus interface, I/O board, disk, TV, Chaosnet (scans). |
| `LM-2/symbolics_cadr_docs.pdf` | Symbolics' 300-page CADR documentation set (scan; OCR in `ocr/`). |
| `Knight-Lisp_Machine_Internal_Storage_Formats-1979.pdf` | Data types, Q format, storage layout (text layer). |
| `Knight-LISP_Machine_Macro_Instruction_Set-1979.pdf` | The 16-bit macroinstruction set (text layer). |
| `ldbg.pdf`, `praid.pdf` | The microcode debugger (LDBG) and PRAID diagnostics (scans). |
| `Greenblatt-The_LISP_Machine-1975.pdf`, `cons/` | Background: the CONS machine and the 1974–75 design papers. |
| `chinual_4thEd_Jul81.pdf`, `LISPM_WindowSystem_Aug83.pdf` | The *Lisp Machine Manual* (4th edition) and the window system manual (scans). The 6th edition (June 1984, which pairs with System 100) is on Bitsavers in parts, not downloaded. |
| `keyboard/` | The keyboard's 8748 firmware dump and photographs of the keyboard and its interface. |

`bits/CADR_bootProms.tar.gz` (Bitsavers `bits/MIT/cadr/`) holds dumps of the six
512 × 8 boot PROMs (unpacked: `extract/bootproms/cadr_1.bin` … `cadr_6.bin`).

## Software

### LM-3 project: System 100 (`lm3/system-100-0-release/`)

From `https://tumbleweed.nu/system-100-0-release/` (`getroms.py`
fetches from there). System 100 is the restored System 99.32 from MIT's
last CADR backup tape (TID/671), with typos fixed; microcode version 323.
**Licence:** its README says it is the GNU Affero GPL v3. See Redistribution,
below, for what that does and doesn't settle.

| File | What |
| --- | --- |
| `disk-sys-100-0.img.gz` | The disk image (unpacked: `extract/disk-sys100/disk-sys-100-0.img`, 269,562,880 bytes): a Trident T-300 (815 cylinders, 19 heads, 17 blocks per track). Label "MIT-LISPM-1, System 100 Distribution Tape": MCR1 (UCADR 323), PAGE (65,536 blocks), LOD1 (cold load), LOD2 (System 100.0, current), FILE. **The primary target.** |
| `sys-100-0.tar.gz` | The complete system sources (unpacked: `extract/sys-100/sys/`). Includes the microcode (`ucadr/uc-*.lisp`), the PROM source (`ucadr/promh.text`), the assembled microcode and PROM with symbol tables (`ubin/ucadr.mcr`, `promh.mcr`, `*.sym`), and the documentation in `doc/` (below). |
| `LOD1-cold-3-23-23.gz`, `LOD2-Exp-100-0.gz` | The two load bands as separate files. |
| `usim-2023-03-24.tar.gz`, `usim-100-0.ini`, `README.usim-*` | The LM-3 usim emulator (BSD licence, Brad Parker and others). **Reference only.** |

Documents in `extract/sys-100/sys/doc/` used for the specification:
`unaddr.text` (Unibus and Xbus address map), `iob.text` (the I/O board:
keyboard, mouse, clocks, Chaosnet), `disk.text` (the disk controller),
`mcrdoc.text` (the MCR file format), `tvdoc.text` (TV software, CONS era),
`kbds.text`, `mouse.text`, `nboot.text`, `paging.text`, `cadr.text`.
The screen size, 768 × 963, is in `window/shwarm.lisp`; the TV control
registers are at Xbus 17377760 (`ucadr/uc-cadr.lisp`).

### Brad Parker's 2004–2006 release (`unlambda/`)

From `http://www.unlambda.com/cadr/` and `http://www.unlambda.com/mit/`.

| File | What |
| --- | --- |
| `disk.img.tar.gz` | A disk image (unpacked: `extract/disk-sys78/disk.img`, 85,808,128 bytes): T-300 geometry, MCR1 (microcode 841), PAGE, LOD1 (System 78.48). **The secondary target**: an older, original MIT system. |
| `mit/LICENSE` | MIT's licence for the CADR software (3-clause BSD, "Copyright (c) 1980, Massachusetts Institute of Technology"), as cleared by MIT's patent office for this release. |
| `caddr.tar.z` | The `caddr` tools. |
| `usim.tar.gz`, `chaos-cadr.tar.gz` | usim 0.9 and the chaosd file server (BSD licence). **Reference only.** |
| `cadr_orig_verilog.tar.gz` | A Verilog model generated from the schematics. **Reference only.** |
| `memo528.html` | AI Memo 528 keyed in as HTML (see above). |

## Redistribution

What the files themselves say, read on 27th December 2026. This isn't a lawyer's opinion.

**MIT's own release (`unlambda/mit/LICENSE`).** A BSD licence with three clauses, "Copyright (c) 1980, Massachusetts Institute of Technology". The README beside it says that Tom Knight got MIT's permission. It is for four backup tapes of October 1981, with the sources of System 46. **So MIT did release the CADR's software, but what the licence comes with is that version**, which isn't the one used here. No licence was found beside the System 78 disk image.

**System 100 (`lm3/system-100-0-release/README`).** "Everything is now licensed under the terms of the GNU Affero General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version." That is what the LM-3 project says. It doesn't say who gave it the right to. System 100 is MIT's System 99.32, of 1984, with mistakes put right.

**The notices in System 100's sources** aren't all MIT's :

| Whose | Files |
| --- | --- |
| MIT, 1980 to 1984 | About 160 |
| Lisp Machine Incorporated, 1983 and 1984 | `io/format-macro.lisp`, and in `tape/` : `ddoc.text`, `fdump.lisp`, `fdump-def.lisp`, `fdump-r.lisp`, `tm.lisp`, `tmdefs.lisp`, `new/mtdefs.lisp`, `new/mtrqb.lisp`, `new/mtstr.lisp`, `new/tmunit.lisp`, `new/weunit.lisp` |
| Symbolics, 1981 and 1982 | `cc/ccwhy.lisp`, `io/stream.lisp`, `io/unibus.lisp`, `io1/serial.lisp`, `doc/nes.text` |
| Others | Glenn Burke with MIT, Cliff Lasser, and Devon McCullough ("all rights reserved") |

Nothing was found from Symbolics or LMI that agrees to the AGPL. Some of those files, such as `io/stream.lisp`, are part of the system on the disk.

**So** :

- The software can be had from the LM-3 project, which has published it, and `getroms.py` gets it from there.
- None of it is in this repository or in what is built from it. The owner has to decide whether it ever is.
- usim, chaosd and the Verilog model are BSD, but **aren't copied** (a rule of the project).
- The scanned documents are kept outside the tree.

## OCR (`ocr/`)

Text from the scanned PDFs, made with `tools/ocr_pdf.sh` (tesseract, one
`==== page N ====` line per PDF page): `AIM-528_CADR.txt`,
`symbolics_cadr_docs.txt`, `ldbg.txt`, `praid.txt`, the LM-2 board prints,
`CONS_Nov1974.txt`.

## Code

| | From |
| --- | --- |
| `source/components` : common, display, hid, keyboard, network, roms, sound, storage, usb | `/aux/systems/components`, the shared masters, 26th December 2026 |
| `source/runtime`, `source/environment`, `testdisplay`, `flash.py`, `boardlog.py` | `commodore-128`, commit 120e6df |
| `control` and `control.py` | `gametank` 1.0. The machine's commands are new |
| `source/cadr/input.c`, `menu.c`, `settings.c`, `cadr_run.c`, `cadr_video.c`, and the debugger | `oberon`, 27th December 2026, changed for this |
| `ucpu`, `cadr`, `source/cadr`, `source/tests/speed`, `getroms.py`, and the disk and microcode scripts | Written for this |
