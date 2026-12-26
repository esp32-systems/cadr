# control

Commands from `scripts/control.py` over the serial link (board: USB-C; runtime: TCP 6565 with `-control`). From `c65-emulator`; file commands only for now (stage 10 adds typing, screenshots, reset).

| | |
| --- | --- |
| `include/control_module.h` | `CTLUpdate()`: do any commands that have come. |
| `src/control.c` | The protocol and the file commands. |
