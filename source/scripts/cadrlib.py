# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      cadrlib.py
#       Purpose :   Shared code for the CADR scripts : disk images, labels, MCR files,
#                   microcode symbol files. Written from documents/development/disk-format.md and
#                   documents/development/microcode.md.
#       Date :      21st December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

import os,re,struct

BLOCK = 1024                                                                    # Bytes in a disk block (one page)

class CadrError(Exception):
    pass

# *******************************************************************************************
#
#                                       Disk images
#
# *******************************************************************************************

class Partition:
    def __init__(self,name,start,length,comment):
        self.name,self.start,self.length,self.comment = name,start,length,comment

class Disk:
    def __init__(self,fileName):
        self.fileName = fileName
        self.size = os.path.getsize(fileName)
        self.file = open(fileName,"rb")
        self._ReadLabel()

    def ReadBlocks(self,block,count = 1):                                       # Bytes of count blocks from block
        self.file.seek(block * BLOCK)
        data = self.file.read(count * BLOCK)
        return data + bytes(count * BLOCK - len(data))                          # (past the end of the file : zeros)

    def ReadWords(self,block,count = 1):                                        # The same, as 32-bit words
        return list(struct.unpack("<%dI" % (count * 256),self.ReadBlocks(block,count)))

    def _ReadLabel(self):
        w = self.ReadWords(0)
        if String(w,0,4) != "LABL":
            raise CadrError("{0} : no disk label (block 0 does not start LABL)".format(self.fileName))
        self.version,self.cylinders,self.heads,self.blocksPerTrack,self.blocksPerCylinder = w[1:6]
        self.currentMicrocode,self.currentBand = String(w,6,4),String(w,7,4)
        self.packName,self.comment = String(w,0o10,32),String(w,0o20,96)
        count,size = w[0o200],w[0o201]
        self.partitions = []
        for i in range(count):
            at = 0o202 + i * size
            self.partitions.append(Partition(String(w,at,4),w[at+1],w[at+2],String(w,at+3,4*(size-3))))

    def Find(self,name):
        for p in self.partitions:
            if p.name.upper() == name.upper():
                return p
        raise CadrError("No partition {0} (the partitions are {1})".format(name," ".join(p.name for p in self.partitions)))

    def ReadPartition(self,name):                                               # The whole partition, as bytes
        p = self.Find(name)
        return self.ReadBlocks(p.start,p.length)

def String(words,at,count):                                                     # count characters from words[at..], low byte first
    data = b"".join(struct.pack("<I",x) for x in words[at:at+(count+3)//4])[:count]
    return data.rstrip(b"\0").decode("latin-1").rstrip()

# *******************************************************************************************
#
#                           MCR files (microcode bands, the PROM)
#
# *******************************************************************************************

class Microcode:
    def __init__(self):
        self.imem = {}                                                          # address -> 48-bit instruction
        self.dmem = {}                                                          # address -> 18-bit dispatch word (with parity)
        self.amem = {}                                                          # address -> 32-bit word
        self.main = []                                                          # (blocks, band block, physical address)
        self.sections = []                                                      # (type, start, count) in order

def WordsOf(data,swapped):                                                      # Little-endian words ; swapped halves (ubin files)
    w = list(struct.unpack("<%dI" % (len(data) // 4),data[:len(data) // 4 * 4]))
    if swapped:
        w = [((x >> 16) | ((x & 0xFFFF) << 16)) for x in w]
    return w

def ParseMCR(data):
    """Parse an MCR file, from a band or a file. The halfword order is found from the first word."""
    first = struct.unpack("<I",data[:4])[0]
    w = WordsOf(data,first == 0x10000)
    mc,i = Microcode(),0
    while i < len(w):
        kind = w[i]
        if kind == 1:                                                           # Control memory : pairs, high word first
            start,count = w[i+1],w[i+2]
            for k in range(count):
                mc.imem[start + k] = ((w[i+3+2*k] & 0xFFFF) << 32) | w[i+4+2*k]
            mc.sections.append(("I",start,count));i += 3 + 2 * count
        elif kind == 2:                                                         # Dispatch memory
            start,count = w[i+1],w[i+2]
            for k in range(count):
                mc.dmem[start + k] = w[i+3+k]
            mc.sections.append(("D",start,count));i += 3 + count
        elif kind == 3:                                                         # Main memory : blocks, band block, address
            mc.main.append((w[i+1],w[i+2],w[i+3]))
            mc.sections.append(("MAIN",w[i+3],w[i+1]));i += 4
        elif kind == 4:                                                         # A/M memory : the PROM stops here
            start,count = w[i+1],w[i+2]
            for k in range(count):
                mc.amem[start + k] = w[i+3+k]
            mc.sections.append(("A",start,count));i += 3 + count
            break
        else:
            raise CadrError("MCR file : unknown section type {0:o} at word {1}".format(kind,i))
    return mc

def LoadMicrocode(source,band = None):
    """An MCR file name, or a disk image and a band name (default : the current microcode)."""
    with open(source,"rb") as f:
        head = f.read(4)
    if head == b"LABL":
        disk = Disk(source)
        return ParseMCR(disk.ReadPartition(band or disk.currentMicrocode))
    with open(source,"rb") as f:
        return ParseMCR(f.read())

# *******************************************************************************************
#
#                           Symbol files (ucadr.sym, promh.sym)
#
# *******************************************************************************************

def LoadSymbols(fileName):
    """Returns {('I'|'A'|'M'|'D', address) : name}. Lines are NAME TYPE VALUE (octal)."""
    symbols = {}
    with open(fileName,"rb") as f:
        text = f.read().decode("latin-1").replace("\r","\n")
    for line in text.split("\n"):
        parts = line.split()
        if len(parts) == 3 and parts[1] in ("I-MEM","A-MEM","M-MEM","D-MEM") and re.match(r"^-?[0-7]+$",parts[2]):
            key = (parts[1][0],int(parts[2],8))
            if key not in symbols or len(parts[0]) < len(symbols[key]):        # Several names : the shortest
                symbols[key] = parts[0]
    return symbols
