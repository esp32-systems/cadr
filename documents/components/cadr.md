# The machine : `cadr`

| | |
| --- | --- |
| `cadr_machine.c` | Main memory and the bus, with the processor compiled in |
| `cadr_run.c` | A frame at a time, at the right speed |

A frame is a 60th of a second : 83,333 microinstructions, at 5 million a second. The real one's cycles aren't all as long as each other, and this ignores that.

There are no devices yet. The mode register works, and takes the PROM away. Any other reads as 0, and the first to be used is logged.
