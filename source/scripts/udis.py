#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      udis.py
#       Purpose :   Disassemble CADR microcode (an MCR file or a disk image's microcode band)
#                   in a form close to the CONSLP source. From documents/development/microcode.md and
#                   documents/development/processor.md ; names as the assembler's (sys/sys/cadsym.lisp).
#       Date :      21st December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       udis.py <mcr file | disk image> [options]
#           -band <name>        the band in a disk image (default : the current microcode)
#           -sym <file>         symbols (ucadr.sym) for names
#           -from <octal> -to <octal>   a range of control memory
#           -dmem               the dispatch memory instead
#           -summary            the sections only
#           -check              decode everything ; count what is used, and report anything
#                               the documents do not describe
#
# *******************************************************************************************

import sys
from cadrlib import LoadMicrocode,LoadSymbols,CadrError

FSOURCE = { 0:"READ-I-ARG",1:"MICRO-STACK-PNTR-AND-DATA",2:"PDL-BUFFER-POINTER",3:"PDL-BUFFER-INDEX",
            4:"PDL-INDEX-DEC?",5:"C-PDL-BUFFER-INDEX",6:"C-OPC-BUFFER",7:"Q-R",
            0o10:"VMA",0o11:"MEMORY-MAP-DATA",0o12:"READ-MEMORY-DATA",0o13:"LOCATION-COUNTER",
            0o14:"MICRO-STACK-PNTR-AND-DATA-POP",0o24:"C-PDL-BUFFER-POINTER-POP",0o25:"C-PDL-BUFFER-POINTER" }
FDEST = { 1:"LOCATION-COUNTER",2:"INTERRUPT-CONTROL",0o10:"C-PDL-BUFFER-POINTER",0o11:"C-PDL-BUFFER-POINTER-PUSH",
          0o12:"C-PDL-BUFFER-INDEX",0o13:"PDL-BUFFER-INDEX",0o14:"PDL-BUFFER-POINTER",0o15:"MICRO-STACK-DATA-PUSH",
          0o16:"OA-REG-LOW",0o17:"OA-REG-HIGH",0o20:"VMA",0o21:"VMA-START-READ",0o22:"VMA-START-WRITE",
          0o23:"VMA-WRITE-MAP",0o30:"MD",0o31:"MD-START-READ",0o32:"MD-START-WRITE",0o33:"MD-WRITE-MAP" }
BOOLEAN = [ "SETZ","AND","ANDCA","SETM","ANDCM","SETA","XOR","IOR","ANDCB","EQV","SETCA","ORCA","SETCM","ORCM","ORCB","SETO" ]
ARITH = { (0o26,1):"SUB",(0o26,0):"M-A-1",(0o31,0):"ADD",(0o31,1):"M+A+1",(0o34,1):"M+1",(0o34,0):"SETM-ARITH",
          (0o37,0):"M+M",(0o37,1):"M+M+1",(0o23,0):"M-1",(0o20,1):"ARITH-ZERO",(0o23,1):"SETM+0" }
CONDITIONAL = { 0o40:"MULTIPLY-STEP",0o41:"DIVIDE-STEP",0o45:"DIVIDE-REMAINDER-CORRECTION-STEP",0o51:"DIVIDE-FIRST-STEP" }
JUMPCOND = { 1:"LESS",2:"LESS-OR-EQUAL",3:"EQUAL",4:"PAGE-FAULT",5:"PAGE-FAULT-OR-INTERRUPT",
             6:"PAGE-FAULT-OR-INTERRUPT-OR-SEQUENCE-BREAK",7:"" }
JUMPINVERT = { 1:"GREATER-OR-EQUAL",2:"GREATER",3:"NOT-EQUAL",4:"NO-PAGE-FAULT",5:"NO-PAGE-FAULT-OR-INTERRUPT",
               6:"NO-PAGE-FAULT-OR-INTERRUPT-OR-SEQUENCE-BREAK",7:"NEVER" }

def Field(ir,top,bottom):
    return (ir >> bottom) & ((1 << (top - bottom + 1)) - 1)

class Disassembler:
    def __init__(self,symbols = None):
        self.symbols = symbols or {}

    def Name(self,kind,address,prefix):
        return self.symbols.get((kind,address),"{0}{1:o}".format(prefix,address))

    def ISymbol(self,address):
        return self.symbols.get(("I",address),"{0:o}".format(address))

    def MSource(self,ir):
        m = Field(ir,31,26)
        if m & 0o40:
            return FSOURCE.get(m & 0o37,"FSRC-{0:o}".format(m & 0o37))
        return self.Name("M",m,"M-")

    def ASource(self,ir):
        return self.Name("A",Field(ir,41,32),"A-")

    def Destination(self,ir):
        if Field(ir,25,25):
            return self.Name("A",Field(ir,23,14),"A-")
        f,m = Field(ir,23,19),Field(ir,18,14)
        parts = []
        if f != 0:
            parts.append(FDEST.get(f,"FDEST-{0:o}".format(f)))
        if m != 0 or f == 0:
            parts.append(self.Name("M",m,"M-"))
        return " ".join(parts)

    def Common(self,ir):                                                        # Things any instruction may have
        extra = []
        if Field(ir,42,42): extra.append("POPJ-AFTER-NEXT")
        misc = Field(ir,11,10)
        if misc == 1: extra.append("HALT-CONS")
        if misc == 2: extra.append("WRITE-DISPATCH-MEMORY")
        if misc == 3: extra.append("BYTE-ROTATE-FROM-LC")
        if Field(ir,46,46): extra.append("STATISTICS")
        if Field(ir,45,45): extra.append("ILONG")
        return extra

    def Instruction(self,ir):
        op = Field(ir,44,43)
        extra = self.Common(ir)
        if op == 0:                                                             # ALU
            aluop,carry = Field(ir,8,3),Field(ir,2,2)
            if aluop < 0o20:
                name = BOOLEAN[aluop]
            elif aluop < 0o40:
                name = ARITH.get((aluop,carry),"ARITH-{0:o}-C{1}".format(aluop,carry))
            else:
                name = CONDITIONAL.get(aluop,"COND-{0:o}".format(aluop))
            if aluop < 0o20 and carry: extra.append("ALU-CARRY-IN-ONE")
            obus = Field(ir,13,12)
            if obus == 0: extra.append("OUTPUT-SELECTOR-BYTE?")
            if obus == 2: extra.append("OUTPUT-SELECTOR-RIGHTSHIFT-1")
            if obus == 3: extra.append("OUTPUT-SELECTOR-LEFTSHIFT-1")
            q = Field(ir,1,0)
            if q: extra.append(["","SHIFT-Q-LEFT","SHIFT-Q-RIGHT","LOAD-Q"][q])
            text = "(({0}) {1} {2} {3})".format(self.Destination(ir),name,self.MSource(ir),self.ASource(ir))
        elif op == 3:                                                           # BYTE
            mr,sr,length,rotate = Field(ir,13,13),Field(ir,12,12),Field(ir,9,5) + 1,Field(ir,4,0)
            if sr and not mr:
                name,position = "LDB",(32 - rotate) % 32
            elif mr and sr:
                name,position = "DPB",rotate
            elif mr:
                name,position = "SELECTIVE-DEPOSIT",rotate
            else:
                name,position = "BYTE-MR0-SR0",rotate
            text = "(({0}) {1} (BYTE-FIELD {2}. {3}.) {4} {5})".format(self.Destination(ir),name,length,position,
                                                                     self.MSource(ir),self.ASource(ir))
        elif op == 1:                                                           # JUMP
            r,p,n,invert,internal,low = Field(ir,9,9),Field(ir,8,8),Field(ir,7,7),Field(ir,6,6),Field(ir,5,5),Field(ir,4,0)
            kind = { (0,0):"JUMP",(0,1):"CALL",(1,0):"POPJ",(1,1):"I-MEM-WRITE" }[(r,p)]
            if internal:
                cond = (JUMPINVERT if invert else JUMPCOND).get(low & 7,"COND-{0}".format(low))
                operands = "{0} {1}".format(self.MSource(ir),self.ASource(ir)) if (low & 7) in (1,2,3) else ""
            else:
                cond = "IF-BIT-" + ("CLEAR" if invert else "SET")
                operands = "(BYTE-FIELD 1 {0}.) {1}".format((32 - low) % 32,self.MSource(ir))
            name = kind + ("-" + cond if cond else "") + ("" if n else "-XCT-NEXT")
            target = "" if kind == "POPJ" else self.ISymbol(Field(ir,25,12))
            text = "(" + " ".join(x for x in (name,operands,target) if x) + ")"
        else:                                                                   # DISPATCH
            length,rotate = Field(ir,7,5),Field(ir,4,0)
            daddr = Field(ir,22,12)
            parts = ["DISPATCH"]
            if Field(ir,25,25): parts.append("PUSH-OWN-ADDRESS")
            if Field(ir,24,24): parts.append("ADVANCE-INSTRUCTION-STREAM")
            mapbits = Field(ir,9,8)
            if mapbits: parts.append("MAP-BITS-{0}".format(mapbits))
            parts.append("(BYTE-FIELD {0}. {1}.)".format(length,(32 - rotate) % 32))
            parts.append(self.MSource(ir))
            parts.append(self.Name("D",daddr,"D-"))
            if Field(ir,41,32): parts.append("(I-ARG {0:o})".format(Field(ir,41,32)))
            text = "(" + " ".join(parts) + ")"
        if extra:
            text += "  ; " + " ".join(extra)
        return text

    def DispatchWord(self,word):
        r,p,n,pc = Field(word,16,16),Field(word,15,15),Field(word,14,14),Field(word,13,0)
        kind = { (0,0):"JUMP",(0,1):"CALL",(1,0):"POPJ",(1,1):"FALL-THROUGH" }[(r,p)]
        text = kind + ("" if n else "-XCT-NEXT")
        if kind in ("JUMP","CALL"):
            text += " " + self.ISymbol(pc)
        return text

def Check(mc,dis):
    """Counts, and problems : unknown sources and destinations, targets outside the code."""
    from collections import Counter
    counts,problems = Counter(),[]
    top = max(mc.imem) if mc.imem else 0
    for a,ir in sorted(mc.imem.items()):
        op = Field(ir,44,43)
        counts[["ALU","JUMP","DISPATCH","BYTE"][op]] += 1
        m = Field(ir,31,26)
        if m & 0o40:
            counts["fsource " + FSOURCE.get(m & 0o37,"UNKNOWN-{0:o}".format(m & 0o37))] += 1
            if (m & 0o37) not in FSOURCE or (m & 0o37) == 4:
                problems.append("{0:o} : functional source {1:o}".format(a,m & 0o37))
        if op in (0,3) and not Field(ir,25,25):
            f = Field(ir,23,19)
            if f:
                counts["fdest " + FDEST.get(f,"UNKNOWN-{0:o}".format(f))] += 1
                if f not in FDEST:
                    problems.append("{0:o} : functional destination {1:o}".format(a,f))
        if op == 0:
            aluop = Field(ir,8,3)
            if aluop >= 0o40:
                counts["conditional " + CONDITIONAL.get(aluop,"UNKNOWN")] += 1
                if aluop not in CONDITIONAL:
                    problems.append("{0:o} : conditional ALU op {1:o}".format(a,aluop))
            if Field(ir,13,12) == 0:
                problems.append("{0:o} : ALU with the byte extractor output".format(a))
        if op == 1:
            if Field(ir,5,5):
                counts["jump condition {0}".format(Field(ir,4,0))] += 1
            r,p = Field(ir,9,9),Field(ir,8,8)
            if not r and Field(ir,25,12) > top:
                problems.append("{0:o} : jump to {1:o}, past the code".format(a,Field(ir,25,12)))
            if r and p:
                counts["I-MEM-WRITE"] += 1
        if op == 2:
            counts["dispatch map bits {0}".format(Field(ir,9,8))] += 1
        if Field(ir,47,47):
            problems.append("{0:o} : bit 47 set".format(a))
        misc = Field(ir,11,10)
        if misc: counts["misc function {0}".format(misc)] += 1
        if Field(ir,42,42): counts["POPJ bit"] += 1
    for a,w in sorted(mc.dmem.items()):
        r,p,pc = Field(w,16,16),Field(w,15,15),Field(w,13,0)
        if not r and pc > top and pc != 0:
            problems.append("D {0:o} : to {1:o}, past the code".format(a,pc))
        if bin(w & 0o777777).count("1") % 2 != 1:
            problems.append("D {0:o} : even parity".format(a))
    for k in sorted(counts):
        print("  {0:<50} {1}".format(k,counts[k]))
    for p in problems[:50]:
        print("Problem : " + p)
    print("{0} instructions, {1} dispatch words, {2} problems".format(len(mc.imem),len(mc.dmem),len(problems)))
    return len(problems)

def Main(args):
    if not args:
        print("udis.py <mcr file | disk image> [-band name] [-sym file] [-from o] [-to o] [-dmem] [-summary]");return 1
    source,band,symfile,first,last,dmem,summary = args[0],None,None,0,0o37777,False,False
    i = 1
    while i < len(args):
        a = args[i]
        if a == "-band": band = args[i+1];i += 1
        elif a == "-sym": symfile = args[i+1];i += 1
        elif a == "-from": first = int(args[i+1],8);i += 1
        elif a == "-to": last = int(args[i+1],8);i += 1
        elif a == "-dmem": dmem = True
        elif a == "-summary": summary = True
        elif a == "-check": summary = "check"
        i += 1
    mc = LoadMicrocode(source,band)
    dis = Disassembler(LoadSymbols(symfile) if symfile else {})
    if summary == "check":
        return 1 if Check(mc,dis) else 0
    if summary:
        for s in mc.sections:
            print("{0:<5} start {1:o} count {2}".format(*s))
        return 0
    if dmem:
        for a in sorted(mc.dmem):
            if first <= a <= last:
                label = dis.symbols.get(("D",a),"")
                print("{0:5o} {1:7o}  {2:<24} {3}".format(a,mc.dmem[a],label,dis.DispatchWord(mc.dmem[a])))
        return 0
    for a in sorted(mc.imem):
        if first <= a <= last:
            label = dis.symbols.get(("I",a),"")
            if label:
                print(label)
            print("{0:5o} {1:016o}  {2}".format(a,mc.imem[a],dis.Instruction(mc.imem[a])))
    return 0

if __name__ == "__main__":
    try:
        sys.exit(Main(sys.argv[1:]))
    except (CadrError,OSError) as e:
        print(e);sys.exit(1)
