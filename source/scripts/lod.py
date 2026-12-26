#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      lod.py
#       Purpose :   Show a CADR load band's system communication area (virtual 400-437),
#                   from documents/development/disk-format.md ; names from sys/cold/qcom.lisp.
#       Date :      21st December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       lod.py <disk image> [band]      (default : the current band)
#       lod.py <band file>
#
# *******************************************************************************************

import struct,sys
from cadrlib import Disk,CadrError

SYSCOM = [ "AREA-ORIGIN-PNTR","VALID-SIZE","PAGE-TABLE-PNTR","PAGE-TABLE-SIZE","OBARRAY-PNTR",
           "ETHER-FREE-LIST","ETHER-TRANSMIT-LIST","ETHER-RECEIVE-LIST","BAND-FORMAT",
           "GC-GENERATION-NUMBER","UNIBUS-INTERRUPT-LIST","TEMPORARY","FREE-AREA","FREE-REGION",
           "MEMORY-SIZE","WIRED-SIZE","CHAOS-FREE-LIST","CHAOS-TRANSMIT-LIST","CHAOS-RECEIVE-LIST",
           "DEBUGGER-REQUESTS" ]
FORMATS = { 0o1000:"compressed (regionwise)",0o1001:"incremental" }

def Main(args):
    if not args:
        print("lod.py <disk image> [band] | <band file>");return 1
    with open(args[0],"rb") as f:
        head = f.read(4)
    if head == b"LABL":
        disk = Disk(args[0])
        name = args[1] if len(args) > 1 else disk.currentBand
        p = disk.Find(name)
        data = disk.ReadBlocks(p.start,4)
        print("Band {0} : blocks {1}-{2}, \"{3}\"".format(p.name,p.start,p.start + p.length - 1,p.comment))
    else:
        with open(args[0],"rb") as f:
            data = f.read(4096)
    w = struct.unpack("<1024I",data[:4096])
    for i,name in enumerate(SYSCOM):
        x = w[0o400 + i]
        print("  {0:o} %SYS-COM-{1:<24} {2:011o}  (type {3:02o}, pointer {4:o})".format(0o400 + i,name,x,(x >> 24) & 0o37,x & 0xFFFFFF))
    fmt = w[0o400 + 8] & 0xFFFFFF
    print("Format : " + FORMATS.get(fmt,"uncompressed (cold load or old band)"))
    return 0

if __name__ == "__main__":
    try:
        sys.exit(Main(sys.argv[1:]))
    except (CadrError,OSError) as e:
        print(e);sys.exit(1)
