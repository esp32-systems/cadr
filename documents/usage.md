# Using it

It is the MIT CADR, a computer of 1979 made to run Lisp and nothing else, with a megabyte or more of memory, a screen of 768 x 963 dots, and a mouse with three buttons. It starts System 100. `install.md` is for putting it on the board.

## Building it

```
python3 source/scripts/getroms.py -disk     the microcode and the disk : roms.md
make -C source/cadr run                     build it for the PC, and run it
make -C source/cadr compile                 build it for the board
make -C source/cadr upload                  and put it on
make emulators                              everything, for the PC
```

The PC needs a C compiler, CMake and SDL3. The board needs PlatformIO.

## To begin with

After a few seconds there is a Lisp Listener. If Lisp says `Please type the date and time:`, it couldn't find that out. (On the board that is so if it isn't on a network.) Type something like `12/27/26 14:00`, press Return, and answer the question that it asks with `y`.

The Listener does what you type as soon as the last bracket is closed, without Return :

```
(+ 1 2)
(defun fact (n) (if (zerop n) 1 (* n (fact (1- n)))))
(fact 40)
(compile 'fact)
```

- **When something is wrong** it says so, and may ask `Enter the debugger (No means abort instead)?`. Type `n`. If it shows an arrow and not a new line, it is in the debugger, and Abort (F4) leaves that.
- **F2 and then a letter** goes to another program : E is Zmacs, the editor, L is Lisp, P is Peek, which shows what the machine is doing, and F6 lists them all.
- **F1 and then a letter** does something to the screen or the keyboard. F6 lists those too.
- **The right button of the mouse** gets the System Menu in Lisp, and a menu in most other places. The white line near the bottom says what the buttons do.
- In Zmacs, Ctrl and Meta (Alt) do much as in Emacs. Ctrl-Shift-C compiles the function that you are in. Ctrl-X Ctrl-F gets a file, and Ctrl-X Ctrl-S saves it.

## Files

Lisp's files were on another machine, called OZ. Here that is a directory, `/software/cadr/files` on the storage, which is made when it is first used. On the PC, `make run` has its storage in `source/runtime/storage`, and otherwise it is the directory that it is run in, or what `-storage` says.

```
(login 'lispm t)
(fs:create-directory "OZ://work//")
(compile-file "OZ://work//hello.lisp")
(load "OZ://work//hello.qfasl")
(listf "OZ://work//*.*")
```

- **When you type Lisp, each `/` in a name has to be typed twice**, as it is what puts odd characters in a string. In Zmacs, and where Lisp asks for a name, once is right : `/work/hello.lisp`.
- `(login 'lispm t)` says who you are. Lisp asks, if you don't.
- Text files are ordinary ones, that the PC can read and write.
- `copy-file`, `rename-file`, `delete-file` and `probef` work too. `(chaos:hostat "OZ")` says if OZ is there.

**The system's own files** can be there as well. Get `sys-100-0.tar.gz` (`roms.md`), and copy what is in its `sys` to `/software/cadr/files/tree`. It is 40MB. Then Lisp can find its own source, and load the demonstrations :

```
(make-system :hacks :noconfirm)
(hacks:demo)
```

## Keeping what you have done

The whole of Lisp can be saved on its disk, as it is, and started from later. Lisp calls that a band. The disk has room for six, `LOD1` to `LOD6`. 1 and 2 are used, and 2 is the one that it starts from.

```
(disk-save 3)
```

It asks what to call it, and takes a few seconds. Then it starts again, from what was saved. `(set-current-band 3)` makes a cold boot start from that one too, and `(set-current-band 2)` goes back. `(print-disk-label)` lists them.

## The mouse

Lisp uses all three buttons. Few mice have a good middle one, so there are other ways :

- **Turn the wheel** a notch, either way. That is one click, where the pointer is.
- **Hold Shift, and click the left button.**
- Push the wheel, if yours does that well.

## The keys

Letters and figures are where they are on an American keyboard. The CADR's brackets didn't need Shift, and here `[` and `]` give `(` and `)`. With Shift they give `{` and `}`.

| | | | |
| --- | --- | --- | --- |
| F1 | Terminal | F7 | Macro |
| F2 | System | F8 | Call |
| F3 | Network | F9 | Break |
| F4, Right | Abort | F10, Down | Resume |
| F5, Left | Clear Input | F11 | Status |
| F6 | Help | F12 | End |
| Escape | Alt Mode | Backspace | Rubout |
| Insert | Line | Delete | Clear Screen |
| Home, End | Hand left, right | Page Up, Down | Hand up, down |
| Left Alt | Meta | Right Alt | Super |
| Left Windows | Hyper | Right Windows | Top |
| Menu | Greek | Up | System |

The emulator has some for itself :

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-Escape | A cold boot : turn it off and on |
| Pause | A warm boot : Lisp starts again, but what you defined stays. For when it is stuck |
| Ctrl-F12 | Turbo |

## The menu

Arrow keys move and change, and Return chooses. What you choose is kept in `cadr.cfg`, which is in `/software/cadr` on the board.

- **Cold boot** and **Warm boot** are Ctrl-Escape and Pause.
- **Disk** : put another one in, and start from it. In the list, a letter goes to the next name that starts with it.
- **Colours** : how the dots look. The CADR's had only two.
- **Processor** : "Real" is a CADR's 5 million microinstructions a second. "Turbo" gives it all the time that there is, and the clocks stay right.
- **Speed** : "Flat out" makes the clocks go quicker as well.

## The debugger

It is for the microcode. All its numbers are octal.

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One microinstruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | A cold boot |
| 0-7 | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| F3 | Main memory, or back to what Lisp sees |
| F4, F6 | After F3, the memory before or after : main, A, PDL, SPC, dispatch, and the two maps |
| Tab, held | The CADR's screen |

A breakpoint slows the machine down a lot, as it then goes a microinstruction at a time. `control.py peek code` names more of what an instruction does.

## Options, on the PC

`make -C source/cadr run ARGS="-turbo"`, or `build/cadr -turbo`. `--help` lists them all.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-disk <file>` | The disk, on the storage. `-` is none |
| `-memory <words>` | Main memory. 2097152 if not given ; a multiple of 16384 |
| `-turbo` | The processor as fast as there is time for |
| `-speed <n>` | 1 to 16 times a real CADR's, or 0 for as fast as it can |
| `-date <when>` | What Lisp is told : `now`, `none`, so that it asks, or like `1986-12-27T14:00` |
| `-type <text>` | Type this when Lisp has started. `\n` is Return |
| `-debug` | Start in the debugger |
| `-panel` | Show the processor's registers, and not the screen |
| `-frames <n>` | Run so many 60ths of a second, then close |
| `-trace <n>` | Log the first so many microinstructions |
| `-screenshot <file>`, `-dump <file>` | Save the picture, or main memory, when it closes |
| `-storage <directory>` | What it uses as the SD card |
| `-headless` | No window |
| `-control` | So that `control.py -r` can control it |

## control.py

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. [control.md](control.md) has all its commands, as `-h` does.

```
control.py -r type '(+ 1 2)'
control.py -r click 300 400 right       the System Menu
control.py -r shot                      save the display, as shot.png
control.py -r peek code 540 10          control memory, as microcode
control.py -r peek a 1234 4             A memory
```

Addresses and values are octal, as in all that was written about the CADR.

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
