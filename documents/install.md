# Installing the CADR emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. The downloads are at https://github.com/esp32-systems/cadr/releases, and `usage.md` says how to build it instead.

**It needs three files that don't come with it** : the boot PROM, the microcode, and a disk with Lisp on it. `getroms.py`, in each download, fetches them from the project that looks after the Lisp Machine's software. It needs Python 3, and about 300MB. `roms.md` has more about them.

## On a PC

1. Get `cadr-windows.zip` or `cadr-linux.tar.gz`, and unpack it. The Linux one is for Ubuntu 24.04, or something as new.
2. Open a terminal in its folder, `cadr`. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
3. Fetch the files. On Windows it may be `python`, not `python3` :

   ```
   python3 getroms.py -disk roms/cadr
   ```
4. Run `cadr.exe`, or `./cadr` on Linux.

The first time, it makes a copy of the disk in its storage, which takes a moment. What you do in Lisp goes into that copy. The one that was fetched is never changed.

## On the board

### Using the launcher

The steps above put this emulator on the board by itself. The launcher is a separate program that keeps up to seven emulators on the board, with a menu to choose one. **If the board has the launcher, don't use esptool for `cadr-board.bin`, as it replaces the launcher.** Do this instead :

1. If the board hasn't got the launcher yet, download `loader-board.bin` from https://github.com/esp32-systems/loader/releases/latest and put it on the board with esptool, at address 0. It replaces what is on the board now. The SD card isn't changed.
2. Get to the launcher's menu : hold Shift while the board is switched on, or press Shift-Pause while an emulator runs.
3. Hold Ctrl and press a number from 1 to 7, for the slot to use.
4. Choose **MIT CADR** in the list, and press Return. If it says GitHub, it is fetched from there, which needs a network cable in the board. Without one, first copy `cadr-board.bin` to the folder `/systems/binaries` on the SD card.
5. Press the slot's number to run it. It then starts by itself whenever the board is switched on, until you run another.

What this emulator needs on the SD card is the same either way. To update it, press Tab in the launcher's list : that fetches newer versions, and puts them in their slots. The launcher's own guide is at https://github.com/esp32-systems/loader/blob/main/documents/usage.md

### The SD card

1. Take an SD card of 1GB or more, formatted as FAT32, and put it in a PC.
2. Unpack `cadr-board.zip`, open a terminal in its folder, and fetch the files :

   ```
   python3 getroms.py -disk cadrfiles
   ```
3. Make these directories on the card, and copy the files :

   | File | To |
   | --- | --- |
   | `promh.mcr`, `ucadr.mcr` | `/systems/roms/cadr` |
   | `disk-sys-100-0.img` | `/software/cadr` |

4. Put the card in the board, and plug in a USB keyboard, a USB mouse, and an HDMI display. **The display has to be able to show 1024 x 1024 at 50Hz.**

Then put the emulator on the board. You copy `cadr-board.bin` to it over USB with a program called esptool. There are three ways to do this. If you aren't sure, use the first.

### Using the ready-made esptool

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `cadr-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 cadr-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 cadr-board.bin
   ```

It takes about ten seconds. When it has finished, the board restarts and runs the emulator.

### Using Python

1. Open a terminal and install esptool by typing:

   ```
   pip install esptool
   ```

   On recent versions of Ubuntu, pip will refuse to do this. Type `sudo apt install pipx`, and then `pipx install esptool`, instead.

2. Plug a USB cable into your PC and the board's USB-C socket.
3. Go to the folder that contains `cadr-board.bin`, and type:

   ```
   esptool write-flash 0 cadr-board.bin
   ```

### Using a web browser

Espressif, who make the board's processor, have a web page called esptool-js that does the same job, so there is nothing to install. It needs Chrome or Edge on a computer. Firefox and Safari don't work.

1. Plug a USB cable into your PC and the board's USB-C socket.
2. Go to https://espressif.github.io/esptool-js/
3. In the "Program" section, click "Connect". Choose the board from the list that appears, and click "Connect" again.
4. Change the flash address to `0x0`. This is important, as the page suggests a different one.
5. Choose the file `cadr-board.bin`, and click "Program".
6. When it says that it has finished, unplug the board and plug it in again.

Lisp takes about 26 seconds to start. The screen is black for most of that.

## If it doesn't work

**It says that there is no disk, or the screen stays black.** The disk's name has to end in `.img`, and it has to be in `/software/cadr`, in `/systems/roms/cadr`, or at the top of the card. Ctrl-F11 gets the menu, where another can be chosen.

**The display stays blank.** It may not be able to show 1024 x 1024 at 50Hz. Try another.

**Lisp stops, and nothing that you type does anything.** Press Pause, which is a warm boot. If that doesn't help, Ctrl-Escape is a cold one.

**Lisp won't start any more.** Its disk may be spoilt, for example if the power went off as a band was saved. Copy the original again.

## What now?

Lisp gets the date from the network. If it asks, type it, such as `12/27/26 14:00`, and Return, then `y`. `usage.md` has the rest.
