# The disk's controller : `trident`

For a Trident T-300 : 815 cylinders, 19 heads and 17 blocks of 1K. What its registers do is in `../development/devices.md`.

It does read, write and read-compare, with the list of pages in memory, and reports a bad address, a disk that isn't there, and one that can't be written. Seeking and the like only finish. A transfer is done as soon as it is asked for. It has no error correction, as nothing goes wrong.

The machine gives it two functions : one moves a block, and the other reads and writes memory. `test/` tests it by itself : `make -C source/components/trident/test test`.
