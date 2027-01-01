# The Chaosnet : `chaos`

The CADR's network interface, and the one other machine that is on the net, which has the files and the time. It is MIT-OZ, address 3060, as System 100 looks for that. The CADR is 3050.

| | |
| --- | --- |
| `chaos.c` | The interface's registers, at 764140. What Lisp sends goes straight to the other machine, and what that sends waits in a queue |
| `chaos_ncp.c` | Connections, packet numbers and windows, and the TIME and STATUS services |
| `chaos_file.c` | The FILE service, for files in `/software/cadr/files`, by the storage's functions |
| `chaos_text.c` | Between Lisp's characters and a file's |

- **Nothing is ever lost**, so nothing is sent again. If Lisp does send something twice, it is told that it had been read.
- Everything is done at once, while Lisp's packet is being sent. There is nothing to call each frame.
- A file being written is called `name~new` until it is closed, and then takes the old one's place. One that is given up leaves the old one alone.
- The time is what Lisp needs to be told so that it shows the local time. It thinks that it is in Boston, with the summer time of 1984.
- A name with `..` in it is refused, so Lisp can't get at anything outside `/software/cadr/files`. Capitals don't matter.
- `CHAReset()` forgets everything, as Lisp does when it starts.

`CHAHOST` is what it needs from the machine : the date. `test/` does what Lisp does, without Lisp : `make -C source/components/chaos/test test`.
