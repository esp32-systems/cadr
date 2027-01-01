#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the CADR in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start. Here addresses
#       and values are octal, as everything written about the CADR is, and memory is in words.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "the CADR"
GREETING = "CADRCONTROL"
ROMS = "cadr"
HAS = "start turbo profile regs type mouse menu network"
FRAME_RATE = 60
CPU = "Microprocessor"
REGISTERS = [ "PC","Q","VMA","MD","LC","PDLP","PDLI","Mnn","Annnn" ]
TYPING = None                                                                   # It says how many are left
START_DIRECTORY = "/software/cadr"
DRIVES = { "0":"0" }
WHICH = { "a":"A","m":"M","pdl":"P","spc":"S","dispatch":"D","map1":"1","map2":"2","bus":"B","virtual":"V","code":"I" }

BUTTONS = { "left":1,"right":2,"middle":4 }

def ReadNumber(text):                                                           # Octal
    if text.startswith("$"): return int(text[1:],16)
    if text.startswith("0x"): return int(text[2:],16)
    if text.startswith("#"): return int(text[1:])
    return int(text,8)

def ReadWords(link,which,address,count):
    data = []
    while len(data) < count:
        n = min(CHUNK // 4,count - len(data))
        part = bytes.fromhex(link.Command("MEMORY",WHICH[which],"{0:X}".format(address + len(data)),"{0:X}".format(n)))
        data += struct.unpack("<{0}I".format(n),part)
    return data

def ReadLines(link,y,count):                                                    # Of the CADR's picture : each is 768 characters, 0 or 1
    lines = []
    while len(lines) < count:
        n = min(CHUNK // 96,count - len(lines))
        data = bytes.fromhex(link.Command("BITS","{0:X}".format(y + len(lines)),"{0:X}".format(n)))
        for i in range(n):
            lines.append("".join("{0:08b}".format(b)[::-1] for b in data[i * 96:i * 96 + 96]))
    return lines

@Command("regs [reg=value ...]","show the processor's registers, or change them : those shown, or m7, or a1234","memory",(0,MANY))
def RegistersCommand(link,storage,words,args):
    for setting in words:
        if "=" not in setting: raise ControlError("usage : regs [reg=value ...]")
        reg,value = setting.split("=",1)
        link.Command("SETREG",reg.upper(),"{0:X}".format(Number(value)))
    print("  ".join("{0}={1:o}".format(n.lower(),int(v,16)) for n,v in (r.split(":") for r in link.Command("REGS").split(","))))

@Command("peek [which] <address> [count]","show memory, in words : the bus, or if which is given " + " ".join(k for k in WHICH if k not in ("bus","code")) +
         " (as Lisp sees it), or code, which is disassembled. For the CADR addresses and values are octal ($ or 0x before one for hex)","memory",(1,3))
def PeekCommand(link,storage,words,args):
    which = words.pop(0).lower() if words[0].lower() in WHICH else "bus"
    Need(words,1,2,"peek [{0}] <address> [count]".format(" | ".join(WHICH)))
    address,count = Number(words[0]),Number(words[1]) if len(words) > 1 else 0o40
    if which == "code":
        from udis import Disassembler
        d,data = Disassembler(),ReadWords(link,which,address * 2,count * 2)
        for i in range(0,len(data),2):
            w = data[i] | (data[i + 1] << 32)
            print("{0:05o}  {1:016o}  {2}".format(address + i // 2,w,d.Instruction(w)))
        return
    data = ReadWords(link,which,address,count)
    for i in range(0,len(data),4):
        print("{0:08o}  {1}".format(address + i,"  ".join("{0:011o}".format(w) for w in data[i:i+4])))

@Command("poke <address> <word> ...","change memory, on the bus","memory",(2,MANY))
def PokeCommand(link,storage,words,args):
    data = [ Number(w) & 0xFFFFFFFF for w in words[1:] ]
    WriteMemory(link,Number(words[0]),struct.pack("<{0}I".format(len(data)),*data))

def WriteMemory(link,address,data,command = "POKE"):                            # (An address is a word's)
    for at in range(0,len(data),CHUNK):
        link.Command(command,"{0:X}".format(address + at // 4),Hex(data[at:at + CHUNK]))

def Buttons(words):                                                             # left+middle, or a number
    if not words: return []
    if words[0].isdigit(): return [ words[0] ]
    if any(b not in BUTTONS for b in words[0].split("+")): raise ControlError("The buttons are " + " ".join(BUTTONS))
    return [ "{0:X}".format(sum(BUTTONS[b] for b in words[0].split("+"))) ]

def Where(link):
    return [ (n ^ 0x80000000) - 0x80000000 if n > 0x7FFFFFFF else n for n in (int(n,16) for n in link.Command("WHERE").split()) ]

def PointAt(link,x,y,buttons = "0",timeout = 3):                                # The mouse is moved until Lisp has it there
    link.Command("POINT","{0:X}".format(x),"{0:X}".format(y),buttons)
    end = time.time() + timeout
    while time.time() < end:
        now = Where(link)
        if abs(now[0] - x) <= 1 and abs(now[1] - y) <= 1: break
        time.sleep(0.02)

@Command("point [x y] [buttons]","where the pointer is, or put it at a place in the CADR's picture, from the top left, and hold buttons : left, middle, right, or left+middle ; 0 is none","input",(0,3))
def PointCommand(link,storage,words,args):
    if words:
        Need(words,2,3,"point <x> <y> [buttons]")
        PointAt(link,int(words[0]),int(words[1]),*(Buttons(words[2:]) or [ "0" ]))
    print("{0},{1} of {2} x {3}".format(*Where(link)))

@Command("click <x> <y> [button] [times]","press a button there, and let go","input",(2,4))
def ClickCommand(link,storage,words,args):
    x,y = int(words[0]),int(words[1])
    PointAt(link,x,y);time.sleep(0.1)
    for n in range(int(words[3]) if len(words) > 3 else 1):
        link.Command("MOUSE","0","0",*Buttons([ words[2] if len(words) > 2 else "left" ]));time.sleep(0.08)
        link.Command("MOUSE","0","0","0");time.sleep(0.08)

@Command("warm","a warm boot : what is in the memory stays")
def WarmCommand(link,storage,words,args):
    link.Command("WARM")

@Command("busy","if something is still to be written on the disk","media")
def BusyCommand(link,storage,words,args):
    n = int(link.Command("BUSY"),16)
    print(("Yes" if n & 1 else "No") + (", and something couldn't be written" if n & 2 else ""))

@Command("colours [n]","the picture's : 0 white on black, 1 paper, 2 amber, 3 green","picture",(0,1))
def ColoursCommand(link,storage,words,args):
    print(int(link.Command("SET","COLOURS",*words),16))
