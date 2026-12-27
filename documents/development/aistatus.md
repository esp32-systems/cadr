# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**An MIT CADR Lisp Machine, for the Olimex ESP32-P4-PC and the PC. On the PC it starts System 100, and Lisp, Zmacs and the menus work.** Stages 1 to 8 of `plans.md` are done. Nothing since the first processor has been run on the board : `../todo.md` lists what to try.

It has files and the time, from a server inside the emulator. Next is the board, stage 9, when the owner says.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time. The new core hasn't been run on it.
- There is no remote. Commit, and say so.
- usim and the Verilog model are read for facts, and run to compare. **Their code is never copied.**
- `/aux/claude/cadr-sources` has the references : `sources.md`. `/aux/claude/old/cadr` is the project before this layout. Leave it.

## Things that would catch you out

- **The memo is wrong in places, and contradicts itself.** The schematics settle it (`cadr-sources/extract/verilog/cadr.v` is made from them), with what UCADR needs. `processor.md` has each case. Don't "correct" the code from the memo.
- A handler in `ucpu_execute.h` must do just what `test/reference.c` does. After any change : `make -j -C source/components/ucpu/test`. It takes 10 seconds. Then `make -j5 -k -C source/tests/boot test`, which is about a minute.
- **Never take the address of `ir` or `pc` in `_Run()`.** The compiler then keeps them in memory, and it is a quarter slower.
- `ucpu.f[n]` is functional source n. The handlers that work one out (FROM_...) leave it there.
- Two of UCADR's instructions use functional sources that don't exist, by mistake in the original.
- **The instruction after a return to the main loop must see the old VMA, MD and LC.** `processor.md` has why. `UCX_STREAM` marks those that look.
- `main.c` puts UCADR in control memory, but the PROM then loads it again from the disk.
- The TV's interrupt is what makes Lisp's processes and the mouse go. Bit 3 of its register doesn't allow it, whatever you read.
- Chaosnet's address register must not read 0, or Lisp stops in an error as it starts.
- In Lisp a `/` is typed twice. A test that forgets leaves a string open, and everything after goes into it.
- To see what Lisp is doing, `control.py type` and `shot`. `source/tests/boot/boottest.py` reads the screen as text.
- A key sent before Lisp has started would be taken as an order to start warm, so `cadr_keyboard.c` keeps them back.
- `-memory` is in words, not bytes.
