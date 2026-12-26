# environment

Build files, from smalltalk (itself from c65-emulator), unchanged.

| | |
| --- | --- |
| `board/` | The PlatformIO / ESP-IDF project every application is built with: `platformio.ini`, `sdkconfig.defaults` (the board's settings), managed components. |
| `board.make` | `make compile`, `make upload`, `make serial` for the board. |
| `emulator.make` | `make emulator`, `make run` for the PC. |
| `system.make`, `common.*.make` | Operating system detection and settings (Linux; Windows and macOS untested here). |
| `download.cmake`, `commit.cmake` | Fetch TinyUSB once into `build/`; write the git commit into the build. |
