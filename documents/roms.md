# The microcode, and the disk

They go in `/systems/roms/cadr` on the SD card. The PC's emulator looks there on its storage, and then in `roms/cadr` beside the program, which is `build/roms/cadr`.

```
python3 source/scripts/getroms.py
python3 source/scripts/control.py roms
```

The first fetches them to `build/roms/cadr`, and checks them. The second sends them from there to the board.

| File | Bytes | What | SHA-256 |
| --- | --- | --- | --- |
| `promh.mcr` | 20,480 | The boot PROM. **It is needed** | `2c667f99f014a7130a55b255d31df02588d9396beace78abfe9325269e4ff3e6` |
| `ucadr.mcr` | 116,736 | The microcode, UCADR 323. It can do without | `c62169b8ce3d675eedcdde3d989747fed7764b5b79dac63447d387823257466e` |
| `disk-sys-100-0.img` | 269,562,880 | The disk, with System 100. **Without it there is no Lisp.** `getroms.py -disk` fetches it | `30c12dba3b0d4c8e992fbd64af1c708a8611143f56e8aff20971469114f980a3` |

**From** the LM-3 project, which looks after the Lisp Machine's software : https://tumbleweed.nu/system-100-0-release/. The first two are in `sys-100-0.tar.gz`, in `sys/ubin`, and the third is `disk-sys-100-0.img.gz`. The sums were worked out from those, and the first two checked with a new download, on 26th December 2026.

**What their licences say.** MIT released the CADR's software under a BSD licence, but with an earlier version, System 46. The LM-3 project says that all of System 100 is under the GNU Affero GPL, version 3 or later. Some of its files say that they are the copyright of Symbolics or Lisp Machine Incorporated, and nothing was found to say that those agreed. So none of it is in this repository. `development/sources.md` has the details.

**Keep a copy of the disk.** Lisp writes to it as it runs.
