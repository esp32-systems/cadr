# ucpu

The CADR processor (`documents/cadr.md`, `microcode.md`).

| | |
| --- | --- |
| `include/ucpu_module.h` | The processor's state (`cadr`) and calls; the physical bus. |
| `src/ucpu.c` | Executing microinstructions: sources, destinations, ALU, byte, jump, dispatch, the instruction stream; loading MCR files. |
| `src/bus.c` | Main memory, and for now the Spy mode register (PROM disable). Devices come in stages 5–6. |
| `src/disassemble.c` | One microinstruction as text, for `-trace`. |
| `test/` | Tests on the PC: `make -C source/library/ucpu/test` (hand-made microprograms, the microcode's MPY/DIV, the PROM to the disk, speed). |
