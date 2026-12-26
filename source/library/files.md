# library

One ESP-IDF component; each part has `include/` (its interface) and `src/`. `include/cadr.h` includes them all.

| | |
| --- | --- |
| `common` | Logging, clocks, memory, the serial link, the command line (runtime). |
| `display` | The HDMI frame buffer (1280 × 720) and drawing. |
| `usb` | The USB host (TinyUSB) on the board's hub. |
| `keyboard` | USB keyboard to key codes, and key up/down state. |
| `hid` | Mouse and gamepad. |
| `sound` | Sound output (the codec on the board). |
| `storage` | Files on the SD card (or a USB key). |
| `ucpu` | The CADR processor, the physical bus, and its tests (`ucpu/files.md`). |
| `control` | Commands from `scripts/control.py` (`control/files.md`). |
