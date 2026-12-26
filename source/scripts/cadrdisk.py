#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      cadrdisk.py
#       Purpose :   Show a CADR disk image's label and partitions ; extract a partition.
#       Date :      21st December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       cadrdisk.py <image>                     the label and the partitions
#       cadrdisk.py <image> extract <name> <file>   copy a partition (e.g. MCR1) to a file
#       cadrdisk.py <image> check               check the label against the file
#
# *******************************************************************************************

import sys
from cadrlib import Disk,CadrError,BLOCK

def Show(disk):
    print("File       {0} ({1} bytes, {2} blocks)".format(disk.fileName,disk.size,disk.size // BLOCK))
    print("Label      version {0}, pack \"{1}\", comment \"{2}\"".format(disk.version,disk.packName,disk.comment))
    print("Geometry   {0} cylinders, {1} heads, {2} blocks per track, {3} per cylinder".format(
                disk.cylinders,disk.heads,disk.blocksPerTrack,disk.blocksPerCylinder))
    print("Current    microcode {0}, band {1}".format(disk.currentMicrocode,disk.currentBand))
    print("Partitions")
    for p in disk.partitions:
        print("  {0:<6} {1:>7} {2:>7}  {3}".format(p.name,p.start,p.length,p.comment))

def Check(disk):                                                                # Returns the number of problems
    errors = []
    if disk.blocksPerCylinder != disk.heads * disk.blocksPerTrack:
        errors.append("blocks per cylinder is not heads x blocks per track")
    total = disk.cylinders * disk.blocksPerCylinder
    last = 0
    for p in sorted(disk.partitions,key = lambda p:p.start):
        if p.start < last:
            errors.append("{0} overlaps the partition before it".format(p.name))
        last = p.start + p.length
        if last > total:
            errors.append("{0} runs past the end of the disk".format(p.name))
        if last * BLOCK > disk.size:
            errors.append("{0} runs past the end of the file (the file is short)".format(p.name))
    for name in (disk.currentMicrocode,disk.currentBand):
        try:
            disk.Find(name)
        except CadrError as e:
            errors.append(str(e))
    for e in errors:
        print("Error : " + e)
    print("{0} problems".format(len(errors)))
    return len(errors)

def Main(args):
    if len(args) < 1:
        print(__doc__ or "cadrdisk.py <image> [extract <name> <file> | check]");return 1
    disk = Disk(args[0])
    if len(args) == 1:
        Show(disk);return 0
    if args[1] == "check":
        return 1 if Check(disk) else 0
    if args[1] == "extract" and len(args) == 4:
        data = disk.ReadPartition(args[2])
        with open(args[3],"wb") as f:
            f.write(data)
        print("{0} : {1} bytes to {2}".format(args[2],len(data),args[3]));return 0
    print("Unknown command");return 1

if __name__ == "__main__":
    try:
        sys.exit(Main(sys.argv[1:]))
    except (CadrError,OSError) as e:
        print(e);sys.exit(1)
