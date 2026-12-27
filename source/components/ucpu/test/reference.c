// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      reference.c
//      Purpose :   The plain core, to test the quick one against : one microinstruction at a time,
//                  straight from its 48 bits. It was the emulator's own until 26th December 2026.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The pipeline (processor.md, "The cycle and the pipeline") : the instruction after the one
//      executing has already been fetched. Each step executes ref.ir, which was fetched last
//      step, and fetches the next from ref.pc. A transfer changes ref.pc, which affects the
//      fetch after the one already made, so the instruction after a transfer is executed
//      unless the N bit makes it a no-op (ref.irNop).
//
// *******************************************************************************************

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "reference.h"

#define KEEPINRAM(x)    x
#define LOG(...)        {}
#define COMPrint(...)   {}

REFERENCE ref;

#define F(top,bottom)   ((uint32_t)((ir >> (bottom)) & ((1ull << ((top) - (bottom) + 1)) - 1)))
#define BIT(n)          ((uint32_t)((ir >> (n)) & 1))

static uint32_t rightMask[32],leftMask[32];                                         // The byte extractor's mask memories

/**
 * @brief      Allocate the processor's memory. Control memory is 128K : internal RAM on
 *             the board if it fits (the speed probe), else PSRAM.
 *
 * @return     false if there was no memory.
 */
bool REFInitialise(void) {
    if (ref.imem == NULL) ref.imem = calloc(UC_IMEM_SIZE,sizeof(uint64_t));
    for (int i = 0;i < 32;i++) {
        rightMask[i] = 0xFFFFFFFFu << i;                                            // Ones in bits 31..i
        leftMask[i] = (i == 31) ? 0xFFFFFFFFu : ((2u << i) - 1);                    // Ones in bits i..0
    }
    REFReset();
    return ref.imem != NULL;
}

/**
 * @brief      Power up, as the boot sequence leaves it : the PROM enabled, a trap to 0.
 */
void REFReset(void) {
    ref.pc = 0;ref.ir = 0;ref.irAddress = 0;ref.irNop = true;
    ref.oa = 0;ref.promEnabled = true;ref.halted = false;
    ref.needFetch = true;ref.pageFault = false;ref.faultBits = 0;
    ref.interruptControl = 0;ref.spcPointer = 0;ref.isLate = false;
}

/**
 * @brief      Rotate left.
 */
static inline uint32_t _Rotate(uint32_t x,uint32_t n) {
    n &= 31;
    return n == 0 ? x : (x << n) | (x >> (32 - n));
}

/**
 * @brief      Fetch the instruction at an address : the PROM over the low addresses while
 *             it is enabled (processor.md : the memo says the first 1K ; the PROM is 512 words).
 */
static inline uint64_t _Fetch(uint32_t address) {
    if (ref.promEnabled && address < 1024) return ref.prom[address & (UC_PROM_SIZE-1)];
    return ref.imem[address & (UC_IMEM_SIZE-1)];
}

// *******************************************************************************************
//
//                                      The map and memory cycles
//
// *******************************************************************************************

/**
 * @brief      The level 2 map entry for a virtual address (memory.md).
 */
static inline uint32_t _MapEntry(uint32_t va) {
    uint32_t l1 = ref.l1map[(va >> 13) & 0x7FF];
    return ref.l2map[((l1 & 0x1F) << 5) | ((va >> 8) & 0x1F)];
}

/**
 * @brief      Start a memory cycle at the VMA : check the map, then do it at once.
 *
 * @param[in]  write  true for a write (of the MD)
 */
static void KEEPINRAM(_StartCycle)(bool write) {
    uint32_t entry = _MapEntry(ref.vma);
    ref.faultBits = 0;
    if ((entry & (1u << 23)) == 0) ref.faultBits = 1u << 30;                       // No access permission
    else if (write && (entry & (1u << 22)) == 0) ref.faultBits = 1u << 31;         // No write permission
    ref.pageFault = (ref.faultBits != 0);
    if (ref.pageFault) return;
    uint32_t physical = ((entry & 0x3FFF) << 8) | (ref.vma & 0xFF);
    if (write) RBUSWrite(physical,ref.md); else ref.md = RBUSRead(physical);
}

/**
 * @brief      Write the map (destinations 23 and 33) : the MD is the address, the VMA the
 *             data and which level.
 */
static void KEEPINRAM(_WriteMap)(void) {
    uint32_t a = ref.md;
    if (ref.vma & (1u << 26)) ref.l1map[(a >> 13) & 0x7FF] = (ref.vma >> 27) & 0x1F;
    if (ref.vma & (1u << 25)) {
        uint32_t l1 = ref.l1map[(a >> 13) & 0x7FF];
        ref.l2map[((l1 & 0x1F) << 5) | ((a >> 8) & 0x1F)] = ref.vma & 0xFFFFFF;
    }
}

// *******************************************************************************************
//
//                                  Sources and destinations
//
// *******************************************************************************************

static uint32_t badSourceLogged = 0;

/**
 * @brief      The M source (processor.md, "Sources"), with its side effects (pops).
 */
static inline uint32_t _MSource(uint64_t ir) {
    uint32_t m = F(31,26);
    if ((m & 0x20) == 0) return ref.mmem[m];
    uint32_t v;
    switch(m & 0x1F) {
        case 0:  return ref.dispatchConstant;
        case 1:  return (ref.spcPointer << 24) | (ref.spc[ref.spcPointer] & 0x7FFFF);
        case 2:  return ref.pdlPointer;
        case 3:  return ref.pdlIndex;
        case 4:  v = ref.pdl[ref.pdlIndex];ref.pdlPointer = (ref.pdlPointer - 1) & 0x3FF;return v;
        case 5:  return ref.pdl[ref.pdlIndex];
        case 6:   return 0;                                                         // (The old PCs, which ucpu.c does not keep : limits.md)
        case 7:  return ref.q;
        case 010: return ref.vma;
        case 011: return ref.faultBits | ((uint32_t)(ref.l1map[(ref.md >> 13) & 0x7FF] & 0x1F) << 24) | _MapEntry(ref.md);
        case 012: return ref.md;
        case 013:
            return (ref.lc & ((ref.interruptControl & (1u << 29)) ? 0x3FFFFFF : 0x3FFFFFE)) | ref.interruptControl |
                   ((ref.needFetch || (ref.lc & ((ref.interruptControl & (1u << 29)) ? 3 : 2)) == 0) ? (1u << 31) : 0);
        case 014: v = (ref.spcPointer << 24) | (ref.spc[ref.spcPointer] & 0x7FFFF);
                  ref.spcPointer = (ref.spcPointer - 1) & 0x1F;return v;
        case 024: v = ref.pdl[ref.pdlPointer];ref.pdlPointer = (ref.pdlPointer - 1) & 0x3FF;return v;
        case 025: return ref.pdl[ref.pdlPointer];
    }
    if (badSourceLogged++ < 4) LOG("Undefined functional source %o at %o",m & 0x1F,ref.irAddress);
    return 0;                                                                       // (microcode.md : two source bugs)
}

/**
 * @brief      Write the output bus to the destination (processor.md, "Destinations").
 */
static inline void _Destination(uint64_t ir,uint32_t ob) {
    if (BIT(25)) { ref.amem[F(23,14)] = ob;return; }                               // A memory
    uint32_t m = F(18,14);
    ref.mmem[m] = ob;ref.amem[m] = ob;                                            // M memory, and A memory too
    switch(F(23,19)) {
        case 0:  break;
        case 1:  ref.lc = ob & 0x3FFFFFF;ref.needFetch = true;break;
        case 2:  ref.interruptControl = ob & (0xFu << 26);break;
        case 010: ref.pdl[ref.pdlPointer] = ob;break;
        case 011: ref.pdlPointer = (ref.pdlPointer + 1) & 0x3FF;ref.pdl[ref.pdlPointer] = ob;break;
        case 012: ref.pdl[ref.pdlIndex] = ob;break;
        case 013: ref.pdlIndex = ob & 0x3FF;break;
        case 014: ref.pdlPointer = ob & 0x3FF;break;
        case 015: ref.spcPointer = (ref.spcPointer + 1) & 0x1F;ref.spc[ref.spcPointer] = ob & 0x7FFFF;break;
        case 016: ref.ir |= (uint64_t)(ob & 0x3FFFFFF);break;                      // OA : into the next instruction
        case 017: ref.ir |= (uint64_t)(ob & 0x3FFFFF) << 26;break;
        case 020: ref.vma = ob;break;
        case 021: ref.vma = ob;_StartCycle(false);break;
        case 022: ref.vma = ob;_StartCycle(true);break;
        case 023: ref.vma = ob;_WriteMap();break;
        case 030: ref.md = ob;break;
        case 031: ref.md = ob;_StartCycle(false);break;
        case 032: ref.md = ob;_StartCycle(true);break;
        case 033: ref.md = ob;_WriteMap();break;
        default:
            if (badSourceLogged++ < 4) LOG("Undefined functional destination %o at %o",F(23,19),ref.irAddress);
            break;
    }
}

// *******************************************************************************************
//
//                                          The ALU
//
// *******************************************************************************************

//
//      The 74181's functions, in the CADR's order (processor.md, "ALU"), on M and A sign
//      extended to 64 bits, so bit 32 of the result is the true sign (the CADR's ALU has a
//      33rd bit for this : "the correct sign shifted in, regardless of overflow").
//
static inline int64_t _Alu(uint32_t op,uint32_t mm,uint32_t aa,uint32_t carry) {
    int64_t m = (int32_t)mm,a = (int32_t)aa;
    if ((op & 0x10) == 0) {                                                         // Boolean (ALU-OP 00-17)
        switch(op & 0xF) {
            case 0:  return 0;
            case 1:  return m & a;
            case 2:  return m & ~a;
            case 3:  return m;
            case 4:  return ~m & a;
            case 5:  return a;
            case 6:  return m ^ a;
            case 7:  return m | a;
            case 8:  return ~m & ~a;
            case 9:  return ~(m ^ a);
            case 10: return ~a;
            case 11: return m | ~a;
            case 12: return ~m;
            case 13: return ~m | a;
            case 14: return ~m | ~a;
            default: return -1;
        }
    }
    int64_t c = carry;                                                              // Arithmetic (ALU-OP 20-37)
    switch(op & 0xF) {
        case 0:  return -1 + c;
        case 1:  return (m & a) - 1 + c;
        case 2:  return (m & ~a) - 1 + c;
        case 3:  return m - 1 + c;
        case 4:  return (m | ~a) + c;
        case 5:  return (m | ~a) + (m & a) + c;
        case 6:  return m - a - 1 + c;
        case 7:  return (m | ~a) + m + c;
        case 8:  return (m | a) + c;
        case 9:  return m + a + c;
        case 10: return (m | a) + (m & ~a) + c;
        case 11: return (m | a) + m + c;
        case 12: return m + c;
        case 13: return m + (m & a) + c;
        case 14: return m + (m | ~a) + c;
        default: return m + m + c;
    }
}

/**
 * @brief      An ALU instruction : the ALU, the output bus shift, the Q register.
 */
static inline uint32_t _AluInstruction(uint64_t ir,uint32_t m,uint32_t a) {
    uint32_t op = F(8,3);
    int64_t r;
    if (op & 0x20) {                                                                // Conditional (processor.md)
        bool add;
        switch(op & 0x1F) {
            case 0:                                                                 // Multiply step
                r = (ref.q & 1) ? _Alu(031,m,a,0) : _Alu(003,m,a,0);break;
            case 1:                                                                 // Divide step
            case 011:                                                               // Divide first step (flag off)
                add = ((op & 0x1F) == 011) ? false : ((ref.q & 1) == 0);
                if (a & 0x80000000u) add = !add;                                    // Negative divisor : exchange
                r = add ? _Alu(031,m,a,0) : _Alu(026,m,a,1);break;
            case 5:                                                                 // Remainder correction
                add = ((ref.q & 1) == 0);                                          // Too much subtracted : add back
                if (add) r = (a & 0x80000000u) ? _Alu(026,m,a,1) : _Alu(031,m,a,0);
                else r = _Alu(003,m,a,0);
                break;
            default:
                r = _Alu(003,m,a,0);break;
        }
    } else {
        r = _Alu(op,m,a,BIT(2));
    }
    uint32_t alu = (uint32_t)r,ob;
    switch(F(13,12)) {                                                              // Output bus
        case 2:  ob = (uint32_t)(r >> 1);break;                                     // Right, the true sign in
        case 3:  ob = (alu << 1) | (ref.q >> 31);break;                            // Left, Q<31> in
        case 1:  ob = alu;break;
        default: {                                                                  // 0 : the byte extractor (all-zero words)
            uint32_t mask = leftMask[F(9,5)] & rightMask[0];
            ob = (m & mask) | (a & ~mask);break;
        }
    }
    switch(F(1,0)) {                                                                // Q control
        case 1: ref.q = (ref.q << 1) | ((~alu >> 31) & 1);break;
        case 2: ref.q = (ref.q >> 1) | (alu << 31);break;
        case 3: ref.q = alu;break;
    }
    return ob;
}

/**
 * @brief      A BYTE instruction (processor.md, "Byte extractor").
 */
static inline uint32_t _ByteInstruction(uint64_t ir,uint32_t m,uint32_t a) {
    uint32_t rotate = F(4,0);
    uint32_t r = BIT(12) ? _Rotate(m,rotate) : m;                                   // SR
    uint32_t right = BIT(13) ? rotate : 0;                                          // MR
    uint32_t mask = rightMask[right] & leftMask[(right + F(9,5)) & 31];
    return (r & mask) | (a & ~mask);
}

// *******************************************************************************************
//
//                                          Control
//
// *******************************************************************************************

/**
 * @brief      Push a return address on the SPC stack.
 */
static inline void _Push(uint32_t address) {
    ref.spcPointer = (ref.spcPointer + 1) & 0x1F;
    ref.spc[ref.spcPointer] = address & 0x3FFF;
}

/**
 * @brief      Pop the SPC stack ; true if bit 14 (the end of a macroinstruction) was set.
 */
static inline bool _Pop(void) {
    uint32_t v = ref.spc[ref.spcPointer];
    ref.spcPointer = (ref.spcPointer - 1) & 0x1F;
    ref.pc = v & 0x3FFF;
    return (v & (1u << 14)) != 0;
}

/**
 * @brief      Advance the instruction stream (processor.md, "The instruction stream").
 *
 * @return     true if a new word was fetched.
 */
static bool _NeedsFetch(void) { return ref.needFetch || (ref.lc & ((ref.interruptControl & (1u << 29)) ? 3 : 2)) == 0; }

static bool KEEPINRAM(_AdvanceStream)(void) {
    bool byteMode = (ref.interruptControl & (1u << 29)) != 0;
    bool fetch = ref.needFetch || (ref.lc & (byteMode ? 3 : 2)) == 0;
    uint32_t old = ref.lc;
    ref.lc = (ref.lc + (byteMode ? 1 : 2)) & 0x3FFFFFF;
    if (!byteMode) ref.lc &= ~1u;
    if (fetch) {
        ref.needFetch = false;
        ref.vma = old >> 2;
        _StartCycle(false);
    }
    return fetch;
}

/**
 * @brief      A return to the main loop. The stream goes on at the end of the next instruction, but where this one goes is
 *             decided now.
 */
static void _EndMacro(void) {
    if (!_NeedsFetch()) ref.pc |= 2;
    ref.isLate = true;
}
void REFAdvance(void) { if (ref.isLate) { ref.isLate = false;_AdvanceStream(); } }

/**
 * @brief      A transfer : JUMP, CALL, RETURN (from a JUMP or the dispatch memory).
 *
 * @param[in]  r,p,n       The transfer type and the N bit
 * @param[in]  target      The new PC
 * @param[in]  nReturn     The address a CALL pushes when N is 1 : the instruction that is
 *                         skipped, or a DISPATCH's own (PUSH-OWN-ADDRESS). When N is 0 it is
 *                         always the one after the next.
 */
static inline void _Transfer(uint32_t r,uint32_t p,uint32_t n,uint32_t target,uint32_t nReturn) {
    if (r) {                                                                        // RETURN
        if (_Pop()) _EndMacro();                              // End of a macroinstruction
    } else {
        if (p) _Push(n ? nReturn : ref.irAddress + 1);                              // CALL
        ref.pc = target;
    }
    if (n) ref.irNop = true;
}

/**
 * @brief      The JUMP condition (processor.md, "Control"). The comparisons are signed : the
 *             ALU (M-A-1) has the 33rd bit, so its sign is always right.
 */
static inline bool _JumpCondition(uint64_t ir,uint32_t m,uint32_t a) {
    bool c;
    if (BIT(5) == 0) {
        c = (_Rotate(m,F(4,0)) & 1) != 0;
    } else {
        switch(F(2,0)) {
            case 0:  c = (_Rotate(m,F(4,0)) & 1) != 0;break;                        // (illegal)
            case 1:  c = (int32_t)m < (int32_t)a;break;
            case 2:  c = (int32_t)m <= (int32_t)a;break;
            case 3:  c = m == a;break;
            case 4:  c = ref.pageFault;break;
            case 5:  c = ref.pageFault || ((ref.interruptControl & (1u << 27)) && RBUSInterruptPending());break;
            case 6:  c = ref.pageFault || ((ref.interruptControl & (1u << 27)) && RBUSInterruptPending()) ||
                         (ref.interruptControl & (1u << 26));break;
            default: c = true;break;
        }
    }
    return BIT(6) ? !c : c;
}

// *******************************************************************************************
//
//                                      One instruction
//
// *******************************************************************************************

/**
 * @brief      Execute the instruction in ref.ir, fetching the next.
 */
static void KEEPINRAM(_Step)(void) {
    uint64_t ir = ref.ir;
    uint32_t address = ref.irAddress;
    bool nop = ref.irNop;
    ref.opc[ref.opcNext] = address;ref.opcNext = (ref.opcNext + 1) & 7;
    ref.ir = _Fetch(ref.pc);ref.irAddress = ref.pc;                             // Fetch the next
    ref.pc = (ref.pc + 1) & 0x3FFF;ref.irNop = false;
    ref.cycles++;
    if (nop) return;
    if (F(11,10) == 3) {                                                            // LC modifies the rotate field
        uint32_t lc = ref.lc;
        if (ref.interruptControl & (1u << 29)) {
            ir ^= (uint64_t)(~((lc >> 1) ^ lc) & 1) << 4;
            ir ^= (uint64_t)(~lc & 1) << 3;
        } else {
            ir ^= (uint64_t)(~(lc >> 1) & 1) << 4;
        }
    }
    if (F(11,10) == 1) {                                                            // HALT-CONS
        ref.halted = true;
        COMPrint("HALT-CONS at %o",address);
    }
    uint32_t a = ref.amem[F(41,32)];
    uint32_t op = F(44,43);
    uint32_t m = 0,ob = 0;                                                          // (For the trace)
    bool popj = BIT(42) != 0;
    switch(op) {
        case 0: {                                                                   // ALU
            m = _MSource(ir);
            ob = _AluInstruction(ir,m,a);
            _Destination(ir,ob);
            break;
        }
        case 3: {                                                                   // BYTE
            m = _MSource(ir);
            ob = _ByteInstruction(ir,m,a);
            _Destination(ir,ob);
            break;
        }
        case 1: {                                                                   // JUMP
            m = _MSource(ir);
            if (_JumpCondition(ir,m,a)) {
                uint32_t r = BIT(9),p = BIT(8);
                if (r && p) {                                                       // Write control memory
                    ref.imem[F(25,12)] = ((uint64_t)(a & 0xFFFF) << 32) | m;
                } else {
                    _Transfer(r,p,BIT(7),F(25,12),ref.irAddress);
                    if (r) popj = false;                                            // (The same RETURN)
                }
            }
            break;
        }
        case 2: {                                                                   // DISPATCH
            m = _MSource(ir);
            ref.dispatchConstant = F(41,32);
            uint32_t index = _Rotate(m,F(4,0)) & ((1u << F(7,5)) - 1);
            if (F(9,8)) {                                                           // The low bit from the map
                uint32_t entry = _MapEntry(ref.md);
                uint32_t bit = ((BIT(8) && (entry & (1u << 18))) || (BIT(9) && (entry & (1u << 19)))) ? 1 : 0;
                index = (index & ~1u) | bit;
            }
            index = (F(22,12) | index) & (UC_DMEM_SIZE - 1);
            if (F(11,10) == 2) {                                                    // Write the dispatch memory
                ref.dmem[index] = a & 0x3FFFF;
                break;
            }
            if (BIT(24)) _AdvanceStream();
            uint32_t d = ref.dmem[index];
            uint32_t r = (d >> 16) & 1,p = (d >> 15) & 1,n = (d >> 14) & 1;
            if (r && p) { ref.irNop = (n != 0);break; }                                                      // Fall through
            if (!r) popj = false;                                                   // JUMP and CALL overrule POPJ
            _Transfer(r,p,n,d & 0x3FFF,BIT(25) ? address : ref.irAddress);
            if (r) popj = false;
            break;
        }
    }
    if (popj) {                                                                     // POPJ bit : a RETURN, N clear
        if (_Pop()) _EndMacro();
    }
}

void REFStep(void) {
    const bool wasLate = ref.isLate;
    ref.isLate = false;
    _Step();
    if (wasLate) _AdvanceStream();
}

/**
 * @brief      Execute up to count instructions, stopping if halted.
 */
void KEEPINRAM(REFRun)(uint32_t count) {
    while (count-- != 0 && !ref.halted) REFStep();
}

// *******************************************************************************************
//
//                                  Loading an MCR file
//
// *******************************************************************************************

static inline uint32_t _Word(const uint8_t *data,uint32_t i,bool swapped) {
    uint32_t w = data[i*4] | (data[i*4+1] << 8) | (data[i*4+2] << 16) | ((uint32_t)data[i*4+3] << 24);
    return swapped ? ((w >> 16) | (w << 16)) : w;
}

/**
 * @brief      Load an MCR file's control, dispatch and A/M sections (microcode.md). The
 *             main memory sections are left to the caller (the PROM reads them from disk).
 *
 * @param[in]  toProm  Load the control memory section into the PROM instead.
 *
 * @return     false if it is not an MCR file.
 */
bool REFLoadMCR(const uint8_t *data,uint32_t size,bool toProm) {
    uint32_t words = size / 4,i = 0;
    bool swapped = (words > 0 && _Word(data,0,false) == 0x10000);
    while (i + 3 <= words) {
        uint32_t kind = _Word(data,i,swapped),start = _Word(data,i+1,swapped),count = _Word(data,i+2,swapped);
        if (kind == 1) {
            if (i + 3 + 2 * count > words) return false;
            for (uint32_t k = 0;k < count;k++) {
                uint64_t w = ((uint64_t)(_Word(data,i+3+2*k,swapped) & 0xFFFF) << 32) | _Word(data,i+4+2*k,swapped);
                if (toProm) ref.prom[(start + k) & (UC_PROM_SIZE-1)] = w;
                else ref.imem[(start + k) & (UC_IMEM_SIZE-1)] = w;
            }
            i += 3 + 2 * count;
        } else if (kind == 2) {
            for (uint32_t k = 0;k < count && i + 3 + k < words;k++) ref.dmem[(start + k) & (UC_DMEM_SIZE-1)] = _Word(data,i+3+k,swapped);
            i += 3 + count;
        } else if (kind == 3) {
            i += 4;
        } else if (kind == 4) {
            for (uint32_t k = 0;k < count && i + 3 + k < words;k++) {
                uint32_t a = (start + k) & (UC_AMEM_SIZE-1),v = _Word(data,i+3+k,swapped);
                ref.amem[a] = v;
                if (a < UC_MMEM_SIZE) ref.mmem[a] = v;
            }
            return true;
        } else {
            return false;
        }
    }
    return false;
}
