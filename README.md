# CADR

An emulator of the MIT CADR, the Lisp Machine of 1979, for the Olimex ESP32-P4-PC board and the PC. It works at the level of the microcode, so that it can run the original software.

**It starts System 100, and can be used**, on the PC. It has the display, keyboard, mouse and disk, and keeps files on the SD card or the PC. It has still to be tried on the board.

| | |
| --- | --- |
| [Using it](documents/usage.md) | Building it, and its options |
| [Installing it](documents/install.md) | On a PC, and on the board |
| [control.py](documents/control.md) | Working it from another program |
| [The microcode, and the disk](documents/roms.md) | What it needs, and where it is |
| [Limits](documents/limits.md) | What it doesn't do |
| [What it adds](documents/enhancements.md) | |
| [What was tried](documents/validation.md) | |
| [To do](documents/todo.md) | |

`documents/components` describes the parts, and `documents/development` how it is worked on, with what is known about the real machine.

By Paul Robson and claude.ai. The CADR was by Tom Knight, David Moon, Jack Holloway, Guy Steele and others at MIT. The licence is MIT : see [LICENSE](LICENSE), and [NOTICE](NOTICE) for the parts by others.
