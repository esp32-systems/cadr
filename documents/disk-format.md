# The disk image

The emulator's disk is a file holding the disk's blocks in order: block n
at byte n × 1024, each block 256 little-endian 32-bit words. Sources:
`sys/io/disk.lisp` (READ-DISK-LABEL, FIND-DISK-PARTITION), `sys/io/dledit.lisp`,
`sys/ucadr/promh.text`, `sys/cold/qcom.lisp`; checked by reading both images
(2026-12-21). Numbers decimal unless marked octal.

## Geometry and block numbers

Both images are Trident T-300s: 815 cylinders, 19 heads, 17 blocks per
track, 323 blocks per cylinder, 263,245 blocks (269,562,880 bytes; the
System 100 image is exactly this size, the System 78 image stops after its
last partition, 85,808,128 bytes). The disk controller's address (cylinder,
head, block) is block number (cylinder × 19 + head) × 17 + block. The
geometry is read from the label, so another size of image would also work.

## The label (blocks 0–2)

Block 0 holds the label (the label is written as blocks 0, 2 and 4, each
half of a 2-block buffer, by WRITE-DISK-LABEL; the PROM and microcode read
block 0). Block 1 is where the PROM saves physical page 0 before it boots.
Word offsets in octal; strings are packed four 8-bit characters to a word,
first character in the low byte, padded with zeros.

| Word | Contents |
| --- | --- |
| 0 | "LABL" |
| 1 | Label version: 1 |
| 2 | Cylinders |
| 3 | Heads |
| 4 | Blocks per track |
| 5 | Blocks per cylinder |
| 6 | Name of the current microcode band (e.g. "MCR1") |
| 7 | Name of the current load band (e.g. "LOD2") |
| 10–17 | Pack name (32 characters) |
| 20–37 | Comment (96 characters) |
| 200 | Number of partitions |
| 201 | Words per partition entry (7 in both images) |
| 202 … | The entries: word 0 name (4 characters), 1 first block, 2 length in blocks, 3–6 comment (16 characters) |

The PROM boots the band named in word 6 and the microcode then loads the
band named in word 7 (the boot can select others: `nboot.text`).

## The two images

System 100 (`disk-sys-100-0.img`; pack "Trident T-300", comment
"MIT-LISPM-1 System 100 Distribution Tape"; current MCR1, LOD2):

| Partition | First block | Blocks | Comment |
| --- | --- | --- | --- |
| MCR1 | 17 | 148 | UCADR 323 |
| MCR2 – MCR8 | 165 … 1053 | 148 each | empty |
| PAGE | 1292 | 65536 | |
| LOD1 | 66828 | 24225 | cold 3/23/23 |
| LOD2 | 91053 | 24225 | Exp 100.0 |
| LOD3 – LOD8 | 115278 … 236403 | 24225 each | empty |
| FILE | 260628 | 2617 | the local file system (LMFS) |

System 78 (`disk.img`; comment "CADR diskmaker image ucadr.mcr.841";
current MCR1, LOD1): MCR1 17/148, MCR2 165/148, PAGE 340/32768,
LOD1 33108/25344, LOD2 58452/25344.

## Partitions

- **MCRn**: a microcode band, an MCR file (`microcode.md`).
- **LODn**: a load band, the saved virtual memory. Its first pages are
  physical pages 0–2 (loaded first by the microcode), then the wired pages,
  then the rest. The system communication area is at virtual (and
  physical) 400–437. The microcode reads %SYS-COM-BAND-FORMAT (400 + 10):
  1000 means a compressed (regionwise) band, 1001 an incremental band
  (which also needs its base band), anything else an uncompressed band
  (cold load). System 100's LOD2 is regionwise (1000); its LOD1 cold load
  is not; System 78's LOD1 has 0. The emulator does not interpret bands:
  the microcode copies the band into the PAGE partition and pages from
  there (`uc-cold-disk.lisp`, DISK-RESTORE). For the stage 3 tools only.
- **PAGE**: the paging area: virtual memory, written by the microcode. It
  must be at least as large as the band in use (65536 blocks = 16M words in
  System 100).
- **FILE**: the Lisp Machine file system, used by Lisp.

The load bands record the memory size of the machine that saved them
(%SYS-COM-MEMORY-SIZE: System 100 LOD2, 10000000 octal = 2M words;
System 78 LOD1, 1600000 octal = 458,752 words). The microcode measures the
real size at boot (`memory.md`), so this does not constrain the emulator.

## Writing

The disk image is opened read-write: the system writes the PAGE partition
all the time, and the FILE partition and saved bands when asked. The
original images in `cadr-sources` are never used directly: the build
copies an image into the runtime storage, and the emulator works on the
copy.
