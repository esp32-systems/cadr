# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**An MIT CADR Lisp Machine, for the Olimex ESP32-P4-PC and the PC. Only the processor is done.** It runs the boot PROM as far as the disk, which there isn't yet. So it doesn't start Lisp, and shows a page of registers instead of the CADR's display.

Next is stage 5 of `plans.md`, and then the disk.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time. The new core hasn't been run on it.
- There is no remote. Commit, and say so.
- usim and the Verilog model are read for facts, and run to compare. **Their code is never copied.**
- `/aux/claude/cadr-sources` has the references : `sources.md`. `/aux/claude/old/cadr` is the project before this layout. Leave it.

## Things that would catch you out

- **The memo is wrong in places, and contradicts itself.** The schematics settle it (`cadr-sources/extract/verilog/cadr.v` is made from them), with what UCADR needs. `processor.md` has each case. Don't "correct" the code from the memo.
- A handler in `ucpu_execute.h` must do just what `test/reference.c` does. After any change : `make -j -C source/components/ucpu/test`. It takes 10 seconds.
- **Never take the address of `ir` or `pc` in `_Run()`.** The compiler then keeps them in memory, and it is a quarter slower.
- `ucpu.f[n]` is functional source n. The handlers that work one out (FROM_...) leave it there.
- Two of UCADR's instructions use functional sources that don't exist, by mistake in the original.
- UCADR isn't loaded by the PROM yet, so `main.c` puts it in control memory itself.
- `-memory` is in words, not bytes.
