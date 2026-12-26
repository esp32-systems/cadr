// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ucpu.c
//      Purpose :   The CADR processor : executing microinstructions. From documents/cadr.md
//                  (the data paths, the pipeline) and documents/microcode.md (the fields).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The pipeline (cadr.md, "The cycle and the pipeline") : the instruction after the one
//      executing has already been fetched. Each step executes cadr.ir, which was fetched last
//      step, and fetches the next from cadr.pc. A transfer changes cadr.pc, which affects the
//      fetch after the one already made, so the instruction after a transfer is executed
//      unless the N bit makes it a no-op (cadr.irNop).
//
// *******************************************************************************************

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "ucpu_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

UCPU cadr;

#define F(top,bottom)   ((uint32_t)((ir >> (bottom)) & ((1ull << ((top) - (bottom) + 1)) - 1)))
#define BIT(n)          ((uint32_t)((ir >> (n)) & 1))

static uint32_t rightMask[32],leftMask[32];                                         // The byte extractor's mask memories

/**
 * @brief      Allocate the processor's memory. Control memory is 128K : internal RAM on
 *             the board if it fits (the speed probe), else PSRAM.
 *
 * @return     false if there was no memory.
 */
bool UCPUInitialise(void) {
#ifndef RUNTIME
    if (cadr.imem == NULL) cadr.imem = heap_caps_calloc(UC_IMEM_SIZE,sizeof(uint64_t),MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
#endif
    if (cadr.imem == NULL) cadr.imem = calloc(UC_IMEM_SIZE,sizeof(uint64_t));
    for (int i = 0;i < 32;i++) {
        rightMask[i] = 0xFFFFFFFFu << i;                                            // Ones in bits 31..i
        leftMask[i] = (i == 31) ? 0xFFFFFFFFu : ((2u << i) - 1);                    // Ones in bits i..0
    }
    UCPUReset();
    return cadr.imem != NULL;
}

/**
 * @brief      Power up, as the boot sequence leaves it : the PROM enabled, a trap to 0.
 */
void UCPUReset(void) {
    cadr.pc = 0;cadr.ir = 0;cadr.irAddress = 0;cadr.irNop = true;
    cadr.oa = 0;cadr.promEnabled = true;cadr.halted = false;
    cadr.needFetch = true;cadr.pageFault = false;cadr.faultBits = 0;
    cadr.interruptControl = 0;cadr.spcPointer = 0;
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
 *             it is enabled (cadr.md : the memo says the first 1K ; the PROM is 512 words).
 */
static inline uint64_t _Fetch(uint32_t address) {
    if (cadr.promEnabled && address < 1024) return cadr.prom[address & (UC_PROM_SIZE-1)];
    return cadr.imem[address & (UC_IMEM_SIZE-1)];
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
    uint32_t l1 = cadr.l1map[(va >> 13) & 0x7FF];
    return cadr.l2map[((l1 & 0x1F) << 5) | ((va >> 8) & 0x1F)];
}

/**
 * @brief      Start a memory cycle at the VMA : check the map, then do it at once.
 *
 * @param[in]  write  true for a write (of the MD)
 */
static void KEEPINRAM(_StartCycle)(bool write) {
    uint32_t entry = _MapEntry(cadr.vma);
    cadr.faultBits = 0;
    if ((entry & (1u << 23)) == 0) cadr.faultBits = 1u << 30;                       // No access permission
    else if (write && (entry & (1u << 22)) == 0) cadr.faultBits = 1u << 31;         // No write permission
    cadr.pageFault = (cadr.faultBits != 0);
    if (cadr.pageFault) return;
    uint32_t physical = ((entry & 0x3FFF) << 8) | (cadr.vma & 0xFF);
    if (write) BUSWrite(physical,cadr.md); else cadr.md = BUSRead(physical);
}

/**
 * @brief      Write the map (destinations 23 and 33) : the MD is the address, the VMA the
 *             data and which level.
 */
static void KEEPINRAM(_WriteMap)(void) {
    uint32_t a = cadr.md;
    if (cadr.vma & (1u << 26)) cadr.l1map[(a >> 13) & 0x7FF] = (cadr.vma >> 27) & 0x1F;
    if (cadr.vma & (1u << 25)) {
        uint32_t l1 = cadr.l1map[(a >> 13) & 0x7FF];
        cadr.l2map[((l1 & 0x1F) << 5) | ((a >> 8) & 0x1F)] = cadr.vma & 0xFFFFFF;
    }
}

// *******************************************************************************************
//
//                                  Sources and destinations
//
// *******************************************************************************************

static uint32_t badSourceLogged = 0;

/**
 * @brief      The M source (cadr.md, "Sources"), with its side effects (pops).
 */
static inline uint32_t _MSource(uint64_t ir) {
    uint32_t m = F(31,26);
    if ((m & 0x20) == 0) return cadr.mmem[m];
    uint32_t v;
    switch(m & 0x1F) {
        case 0:  return cadr.dispatchConstant;
        case 1:  return (cadr.spcPointer << 24) | (cadr.spc[cadr.spcPointer] & 0x7FFFF);
        case 2:  return cadr.pdlPointer;
        case 3:  return cadr.pdlIndex;
        case 4:  v = cadr.pdl[cadr.pdlIndex];cadr.pdlPointer = (cadr.pdlPointer - 1) & 0x3FF;return v;
        case 5:  return cadr.pdl[cadr.pdlIndex];
        case 6:  return cadr.opc[cadr.opcNext];                                     // The oldest of the 8
        case 7:  return cadr.q;
        case 010: return cadr.vma;
        case 011: return cadr.faultBits | ((uint32_t)(cadr.l1map[(cadr.md >> 13) & 0x7FF] & 0x1F) << 24) | _MapEntry(cadr.md);
        case 012: return cadr.md;
        case 013:
            return (cadr.lc & ((cadr.interruptControl & (1u << 29)) ? 0x3FFFFFF : 0x3FFFFFE)) | cadr.interruptControl |
                   ((cadr.needFetch || (cadr.lc & ((cadr.interruptControl & (1u << 29)) ? 3 : 2)) == 0) ? (1u << 31) : 0);
        case 014: v = (cadr.spcPointer << 24) | (cadr.spc[cadr.spcPointer] & 0x7FFFF);
                  cadr.spcPointer = (cadr.spcPointer - 1) & 0x1F;return v;
        case 024: v = cadr.pdl[cadr.pdlPointer];cadr.pdlPointer = (cadr.pdlPointer - 1) & 0x3FF;return v;
        case 025: return cadr.pdl[cadr.pdlPointer];
    }
    if (badSourceLogged++ < 4) LOG("Undefined functional source %o at %o",m & 0x1F,cadr.irAddress);
    return 0;                                                                       // (microcode.md : two source bugs)
}

/**
 * @brief      Write the output bus to the destination (cadr.md, "Destinations").
 */
static inline void _Destination(uint64_t ir,uint32_t ob) {
    if (BIT(25)) { cadr.amem[F(23,14)] = ob;return; }                               // A memory
    uint32_t m = F(18,14);
    cadr.mmem[m] = ob;cadr.amem[m] = ob;                                            // M memory, and A memory too
    switch(F(23,19)) {
        case 0:  break;
        case 1:  cadr.lc = ob & 0x3FFFFFF;cadr.needFetch = true;break;
        case 2:  cadr.interruptControl = ob & (0xFu << 26);break;
        case 010: cadr.pdl[cadr.pdlPointer] = ob;break;
        case 011: cadr.pdlPointer = (cadr.pdlPointer + 1) & 0x3FF;cadr.pdl[cadr.pdlPointer] = ob;break;
        case 012: cadr.pdl[cadr.pdlIndex] = ob;break;
        case 013: cadr.pdlIndex = ob & 0x3FF;break;
        case 014: cadr.pdlPointer = ob & 0x3FF;break;
        case 015: cadr.spcPointer = (cadr.spcPointer + 1) & 0x1F;cadr.spc[cadr.spcPointer] = ob & 0x7FFFF;break;
        case 016: cadr.ir |= (uint64_t)(ob & 0x3FFFFFF);break;                      // OA : into the next instruction
        case 017: cadr.ir |= (uint64_t)(ob & 0x3FFFFF) << 26;break;
        case 020: cadr.vma = ob;break;
        case 021: cadr.vma = ob;_StartCycle(false);break;
        case 022: cadr.vma = ob;_StartCycle(true);break;
        case 023: cadr.vma = ob;_WriteMap();break;
        case 030: cadr.md = ob;break;
        case 031: cadr.md = ob;_StartCycle(false);break;
        case 032: cadr.md = ob;_StartCycle(true);break;
        case 033: cadr.md = ob;_WriteMap();break;
        default:
            if (badSourceLogged++ < 4) LOG("Undefined functional destination %o at %o",F(23,19),cadr.irAddress);
            break;
    }
}

// *******************************************************************************************
//
//                                          The ALU
//
// *******************************************************************************************

//
//      The 74181's functions, in the CADR's order (cadr.md, "ALU"), on M and A sign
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
    if (op & 0x20) {                                                                // Conditional (cadr.md)
        bool add;
        switch(op & 0x1F) {
            case 0:                                                                 // Multiply step
                r = (cadr.q & 1) ? _Alu(031,m,a,0) : _Alu(003,m,a,0);break;
            case 1:                                                                 // Divide step
            case 011:                                                               // Divide first step (flag off)
                add = ((op & 0x1F) == 011) ? false : ((cadr.q & 1) == 0);
                if (a & 0x80000000u) add = !add;                                    // Negative divisor : exchange
                r = add ? _Alu(031,m,a,0) : _Alu(026,m,a,1);break;
            case 5:                                                                 // Remainder correction
                add = ((cadr.q & 1) == 0);                                          // Too much subtracted : add back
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
        case 3:  ob = (alu << 1) | (cadr.q >> 31);break;                            // Left, Q<31> in
        case 1:  ob = alu;break;
        default: {                                                                  // 0 : the byte extractor (all-zero words)
            uint32_t mask = leftMask[F(9,5)] & rightMask[0];
            ob = (m & mask) | (a & ~mask);break;
        }
    }
    switch(F(1,0)) {                                                                // Q control
        case 1: cadr.q = (cadr.q << 1) | ((~alu >> 31) & 1);break;
        case 2: cadr.q = (cadr.q >> 1) | (alu << 31);break;
        case 3: cadr.q = alu;break;
    }
    return ob;
}

/**
 * @brief      A BYTE instruction (cadr.md, "Byte extractor").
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
    cadr.spcPointer = (cadr.spcPointer + 1) & 0x1F;
    cadr.spc[cadr.spcPointer] = address & 0x3FFF;
}

/**
 * @brief      Pop the SPC stack ; true if bit 14 (the end of a macroinstruction) was set.
 */
static inline bool _Pop(void) {
    uint32_t v = cadr.spc[cadr.spcPointer];
    cadr.spcPointer = (cadr.spcPointer - 1) & 0x1F;
    cadr.pc = v & 0x3FFF;
    return (v & (1u << 14)) != 0;
}

/**
 * @brief      Advance the instruction stream (cadr.md, "The instruction stream").
 *
 * @return     true if a new word was fetched.
 */
static bool KEEPINRAM(_AdvanceStream)(void) {
    bool byteMode = (cadr.interruptControl & (1u << 29)) != 0;
    bool fetch = cadr.needFetch || (cadr.lc & (byteMode ? 3 : 2)) == 0;
    uint32_t old = cadr.lc;
    cadr.lc = (cadr.lc + (byteMode ? 1 : 2)) & 0x3FFFFFF;
    if (!byteMode) cadr.lc &= ~1u;
    if (fetch) {
        cadr.needFetch = false;
        cadr.vma = old >> 2;
        _StartCycle(false);
    }
    return fetch;
}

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
        if (_Pop() && !_AdvanceStream()) cadr.pc |= 2;                              // End of a macroinstruction
    } else {
        if (p) _Push(n ? nReturn : cadr.irAddress + 1);                              // CALL
        cadr.pc = target;
    }
    if (n) cadr.irNop = true;
}

/**
 * @brief      The JUMP condition (cadr.md, "Control"). The comparisons are signed : the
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
            case 4:  c = cadr.pageFault;break;
            case 5:  c = cadr.pageFault || ((cadr.interruptControl & (1u << 27)) && BUSInterruptPending());break;
            case 6:  c = cadr.pageFault || ((cadr.interruptControl & (1u << 27)) && BUSInterruptPending()) ||
                         (cadr.interruptControl & (1u << 26));break;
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
 * @brief      Execute the instruction in cadr.ir, fetching the next.
 */
void KEEPINRAM(UCPUStep)(void) {
    uint64_t ir = cadr.ir;
    uint32_t address = cadr.irAddress;
    bool nop = cadr.irNop;
    cadr.opc[cadr.opcNext] = address;cadr.opcNext = (cadr.opcNext + 1) & 7;
    cadr.ir = _Fetch(cadr.pc);cadr.irAddress = cadr.pc;                             // Fetch the next
    cadr.pc = (cadr.pc + 1) & 0x3FFF;cadr.irNop = false;
    cadr.cycles++;
    if (nop) return;
    if (F(11,10) == 3) {                                                            // LC modifies the rotate field
        uint32_t lc = cadr.lc;
        if (cadr.interruptControl & (1u << 29)) {
            ir ^= (uint64_t)(~((lc >> 1) ^ lc) & 1) << 4;
            ir ^= (uint64_t)(~lc & 1) << 3;
        } else {
            ir ^= (uint64_t)(~(lc >> 1) & 1) << 4;
        }
    }
    if (F(11,10) == 1) {                                                            // HALT-CONS
        cadr.halted = true;
        COMPrint("HALT-CONS at %o",address);
    }
    uint32_t a = cadr.amem[F(41,32)];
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
                    cadr.imem[F(25,12)] = ((uint64_t)(a & 0xFFFF) << 32) | m;
                } else {
                    _Transfer(r,p,BIT(7),F(25,12),cadr.irAddress);
                    if (r) popj = false;                                            // (The same RETURN)
                }
            }
            break;
        }
        case 2: {                                                                   // DISPATCH
            m = _MSource(ir);
            cadr.dispatchConstant = F(41,32);
            uint32_t index = _Rotate(m,F(4,0)) & ((1u << F(7,5)) - 1);
            if (F(9,8)) {                                                           // The low bit from the map
                uint32_t entry = _MapEntry(cadr.md);
                uint32_t bit = ((BIT(8) && (entry & (1u << 18))) || (BIT(9) && (entry & (1u << 19)))) ? 1 : 0;
                index = (index & ~1u) | bit;
            }
            index = (F(22,12) | index) & (UC_DMEM_SIZE - 1);
            if (F(11,10) == 2) {                                                    // Write the dispatch memory
                cadr.dmem[index] = a & 0x3FFFF;
                break;
            }
            if (BIT(24)) _AdvanceStream();
            uint32_t d = cadr.dmem[index];
            uint32_t r = (d >> 16) & 1,p = (d >> 15) & 1,n = (d >> 14) & 1;
            if (r && p) { cadr.irNop = (n != 0);break; }                                                      // Fall through
            if (!r) popj = false;                                                   // JUMP and CALL overrule POPJ
            _Transfer(r,p,n,d & 0x3FFF,BIT(25) ? address : cadr.irAddress);
            if (r) popj = false;
            break;
        }
    }
    if (popj) {                                                                     // POPJ bit : a RETURN, N clear
        if (_Pop() && !_AdvanceStream()) cadr.pc |= 2;
    }
    if (cadr.traceCount > 0) {                                                      // -trace : PC, instruction, sources, result
        char buffer[160];
        cadr.traceCount--;
        COMPrint("%05o %016llo M=%011o A=%011o OB=%011o -> %05o  %s",address,(unsigned long long)ir,
                 m,a,ob,cadr.irNop ? cadr.pc : cadr.irAddress,UCPUDisassemble(ir,buffer));
    }
}

/**
 * @brief      Execute up to count instructions, stopping if halted.
 */
void KEEPINRAM(UCPURun)(uint32_t count) {
    while (count-- != 0 && !cadr.halted) UCPUStep();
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
bool UCPULoadMCR(const uint8_t *data,uint32_t size,bool toProm) {
    uint32_t words = size / 4,i = 0;
    bool swapped = (words > 0 && _Word(data,0,false) == 0x10000);
    while (i + 3 <= words) {
        uint32_t kind = _Word(data,i,swapped),start = _Word(data,i+1,swapped),count = _Word(data,i+2,swapped);
        if (kind == 1) {
            if (i + 3 + 2 * count > words) return false;
            for (uint32_t k = 0;k < count;k++) {
                uint64_t w = ((uint64_t)(_Word(data,i+3+2*k,swapped) & 0xFFFF) << 32) | _Word(data,i+4+2*k,swapped);
                if (toProm) cadr.prom[(start + k) & (UC_PROM_SIZE-1)] = w;
                else cadr.imem[(start + k) & (UC_IMEM_SIZE-1)] = w;
            }
            i += 3 + 2 * count;
        } else if (kind == 2) {
            for (uint32_t k = 0;k < count && i + 3 + k < words;k++) cadr.dmem[(start + k) & (UC_DMEM_SIZE-1)] = _Word(data,i+3+k,swapped);
            i += 3 + count;
        } else if (kind == 3) {
            i += 4;
        } else if (kind == 4) {
            for (uint32_t k = 0;k < count && i + 3 + k < words;k++) {
                uint32_t a = (start + k) & (UC_AMEM_SIZE-1),v = _Word(data,i+3+k,swapped);
                cadr.amem[a] = v;
                if (a < UC_MMEM_SIZE) cadr.mmem[a] = v;
            }
            return true;
        } else {
            return false;
        }
    }
    return false;
}
