# scripts

Python tools, written from the documents. Run from this directory (they import `cadrlib.py`).

| | |
| --- | --- |
| `cadrlib.py` | Shared: disk images and labels, MCR files, symbol files. |
| `cadrdisk.py` | A disk image's label and partitions; `check`; `extract <name> <file>`. |
| `udis.py` | Disassemble microcode (a band or an MCR file), with `-sym` names; `-dmem`; `-check`. |
| `lod.py` | A load band's system communication area and format. |
| `control.py` | Control the emulator from the PC (from `c65-emulator`, file commands only): `ls`, `get`, `put`, `rm`, `mv`, `mkdir`, on the board's USB-C port or the runtime's TCP port (`-r`, with `make run ARGS=-control`). |
