# The processor : `ucpu`

| | |
| --- | --- |
| `ucpu_module.h` | The state, and what can be done with it |
| `ucpu_handlers.h` | The list of handlers |
| `ucpu_decode.c` | Control memory : decoding what is written to it, the PROM, and MCR files |
| `ucpu_execute.h` | Running it. The machine includes this, so its bus is compiled in |
| `ucpu_disassemble.c` | One microinstruction, as text |
| `debugger/` | The debugger, from Oberon's : `debugger.c` has the keys, `screen.c` what is shown, and `platform.c` draws it |
| `test/` | `../development/tests.md` |

## How it works

A 48 bit microinstruction has many small fields, and taking them apart took most of the first core's time. Each is written once, and run millions of times. So it is decoded as it is written, into 16 bytes : which handlers do it, and where its operands and results are.

- **An operand is a distance** from the start of the state. M memory, A memory, Q, VMA, MD and the PDL pointer are all in that, so most sources are only a load, whatever they are.
- **A result is always stored twice**, as writing M memory writes A memory too. When there is no second place it goes in `garbage`. That is quicker than asking.
- **Each handler ends by going straight to the next one's.** An instruction can have up to four, in order :

| | |
| --- | --- |
| `POPJ` | Its return, done first when that makes no difference |
| `FROM_...` | An M source that isn't only a register : popping the PDL, the map, the LC |
| `ADD`, `LDB`, `IF_EQUAL`, `DISPATCH`... | The instruction |
| `TO_...`, `JUMP`, `CALL_N`... | A functional destination, or a transfer whose condition was true |

- **The next instruction has already been fetched**, as in the real one : `ir` points at it, and `pc` at the one after. A jump changes `pc`. With its N bit it changes both, and counts the cycle that is lost.
- **`SLOW` does anything**, from the 48 bits. Only 142 of UCADR's 12,438 instructions need it, as those are rare.
- **The PROM** is decoded over the first 1K. When it goes, what is underneath is decoded again. So no fetch has to ask which it is.
- **The OA register** changes the next instruction. A changed copy is decoded, and done in its place.

## The debugger

It is only there if the application has `CPU_DEBUGGER = 1` in its Makefile. `MCHRunFrame()` then calls `DBGExecute()`, which runs the processor as usual, unless there is a breakpoint : then it is one microinstruction at a time. Stopped, it waits in there, and calls the application's idle function. Stepping over a call does the call, then runs to the address that it left on the SPC stack.

## Odd things

- After a return to the main loop, the instruction stream goes on at the end of the *next* instruction. That is rarely seen, so it is usually done at once. If the next one looks at VMA, MD, the LC or the map, `UCX_STREAM` is set in it, and `isLate` in the state until it has been done.
- A handler's place is kept as a distance from the label `BASE`, in 16 bits. With the sanitisers the code is too long for that, so `UC_BY_NUMBER` looks it up in a table.
- `UCPURun(n)` can do one more than `n`, if the last one skips the next.
- An instruction already fetched is the old one, even if it is then written over.
