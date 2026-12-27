# The display's controller : `tv`

32K words of memory, of which 24 x 963 are seen, and a register. Bit 2 is black on white. Bit 4 is set 60 times a second, and interrupts until the microcode clears it. That is what Lisp's own clock, its processes and its mouse go by.

Bit 3 was thought to allow the interrupt. The system never sets it, so it does nothing here.
