# source

| | |
| --- | --- |
| `environment/` | Build files for the board (PlatformIO, ESP-IDF) and the PC (CMake, SDL3), from smalltalk (itself from c65-emulator). |
| `library/` | The library, the same on both: common, display, usb, keyboard, hid, sound, storage; the CADR parts are added from stage 4. `include/cadr.h` includes it all. |
| `runtime/` | The PC's stand-ins for the board (SDL3); `storage/` is the PC's SD card (not in git). |
| `apps/cadr/` | The application: `make emulator`, `make run`, `make compile`, `make upload`. |
| `scripts/` | Python tools (stage 3 on). |
