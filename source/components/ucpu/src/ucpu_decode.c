// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ucpu_decode.c
//      Purpose :   The CADR's processor : control memory, and decoding what is written to it.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A microinstruction is written once and run millions of times, so all the work that can be done when it
//      is written is done here. What each field of a MICROOP is :
//
//          ALU, BYTE           a and m are the sources. d is the destination, in A memory. d2 is the same in M
//                              memory, or garbage ; or for a functional destination, what does it (TO_...)
//          BYTE                x has the rotation, and how far to shift 32 ones right for the mask
//          JUMP                d is the target's address, d2 what goes there if the condition is true
//          DISPATCH            a is its constant, d the address in dispatch memory, d2 a mask and flags
//
//      Anything unusual is SLOW : it is done from its 48 bits. So it is always safe to choose that.
//
//      The PROM is over the first 1K when it is on. It is decoded into there, and what is underneath is decoded
//      again when it goes. That is once, at the start, and then no fetch has to ask.
//

#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "common_module.h"
#include "ucpu_module.h"
#include "ucpu_handlers.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

UCPU ucpu;

static UCRUNNER runner = NULL;                                                      // The machine's ucpu_execute.h
static const int16_t *handlers = NULL;                                              // Where its handlers are, by UCH_...

#define F(top,bottom)   ((uint32_t)((ir >> (bottom)) & ((1ull << ((top) - (bottom) + 1)) - 1)))
#define BIT(n)          ((uint32_t)((ir >> (n)) & 1))
#define AT(field)       ((uint16_t)offsetof(UCPU,field))
#define AT_A(n)         ((uint16_t)(AT(a) + (n) * 4))
#define AT_M(n)         ((uint16_t)(AT(m) + (n) * 4))
#define AT_F(n)         ((uint16_t)(AT(f) + (n) * 4))

/**
 * @brief      Get memory : internal if there is enough, as nearly every instruction reads it.
 */
static void *_Allocate(size_t count,size_t size,bool internal) {
    #ifndef RUNTIME
    void *p = internal ? heap_caps_aligned_calloc(64,count,size,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : NULL;
    if (internal && p == NULL) LOG("Control memory is in PSRAM, so it is slower");
    if (p == NULL) p = heap_caps_aligned_calloc(64,count,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p;
    #else
    return calloc(count,size);
    #endif
}

bool UCPUInitialise(UCRUNNER run,const int16_t *table) {
    runner = run;handlers = table;
    if (ucpu.code == NULL) ucpu.code = _Allocate(UC_IMEM_SIZE + UC_SLACK,sizeof(MICROOP),true);
    if (ucpu.words == NULL) ucpu.words = _Allocate(UC_IMEM_SIZE,sizeof(uint64_t),false);
    if (ucpu.code == NULL || ucpu.words == NULL) return false;
    ucpu.nothing.go = handlers[UCH_NOTHING];
    for (int i = 0;i < UC_IMEM_SIZE;i++) UCPUDecode(ucpu.code + i,ucpu.words[i]);
    for (int i = 0;i < UC_SLACK;i++) { ucpu.code[UC_IMEM_SIZE + i].go = handlers[UCH_AROUND];ucpu.code[UC_IMEM_SIZE + i].x = UCX_STREAM; }
    ucpu.isPromOn = false;
    UCPUReset();
    return true;
}

void UCPUReset(void) {
    UCPUShowProm(true);
    ucpu.isHalted = false;ucpu.wrongWord = 1;
    ucpu.faultBits = ucpu.interruptControl = ucpu.spcPointer = ucpu.isLate = 0;
    UCPUStart(0);
}

void UCPUStart(uint32_t address) { ucpu.ir = &ucpu.nothing;ucpu.pc = ucpu.code + (address & (UC_IMEM_SIZE-1)); }

void UCPURun(int count) { if (!ucpu.isHalted && count > 0) runner(count); }

// *******************************************************************************************
//
//                                      Control memory
//
// *******************************************************************************************

void UCPUShowProm(bool isOn) {
    ucpu.isPromWanted = isOn;
    if (isOn == ucpu.isPromOn) return;
    ucpu.isPromOn = isOn;
    for (int i = 0;i < UC_PROM_OVER;i++) UCPUDecode(ucpu.code + i,isOn ? ucpu.prom[i % UC_PROM_SIZE] : ucpu.words[i]);
}

void UCPUWriteCode(uint32_t address,uint64_t word) {
    address &= UC_IMEM_SIZE-1;
    ucpu.words[address] = word;
    if (!ucpu.isPromOn || address >= UC_PROM_OVER) UCPUDecode(ucpu.code + address,word);
}

uint32_t UCPUAddress(const MICROOP *op) {
    if (op == &ucpu.changed) return ucpu.changedAddress;
    return (op == &ucpu.nothing) ? 0 : (uint32_t)(op - ucpu.code) & (UC_IMEM_SIZE-1);
}

uint64_t UCPUGetWord(const MICROOP *op) {
    if (op == &ucpu.changed) return ucpu.changedWord;
    if (op == &ucpu.nothing) return 0;
    const uint32_t address = UCPUAddress(op);
    return (ucpu.isPromOn && address < UC_PROM_OVER) ? ucpu.prom[address % UC_PROM_SIZE] : ucpu.words[address];
}

MICROOP *UCPUChangeNext(const MICROOP *next,uint32_t address,uint64_t bits) {
    ucpu.changedWord = UCPUGetWord(next) | bits;
    ucpu.changedAddress = address;
    UCPUDecode(&ucpu.changed,ucpu.changedWord);
    return &ucpu.changed;
}

// *******************************************************************************************
//
//                                          Decoding
//
// *******************************************************************************************

/**
 * @brief      Can the return of a POPJ be done before the rest of the instruction ? Not if that uses the SPC
 *             stack, or alters the next one. If it uses the LC, VMA or MD it can, unless the return is to the
 *             main loop, which may advance the instruction stream.
 *
 * @return     POPJ, POPJ_IF_PLAIN, or SLOW if it can't be.
 */
static int _ChooseReturn(uint64_t ir) {
    int h = UCH_POPJ;
    if (F(11,10) != 0) return UCH_SLOW;
    if (BIT(31)) switch(F(30,26)) {
        case 1: case 014: return UCH_SLOW;
        case 010: case 011: case 012: case 013: h = UCH_POPJ_IF_PLAIN;break;
    }
    if (!BIT(25)) switch(F(23,19)) {
        case 015: case 016: case 017: return UCH_SLOW;
        case 0: case 010: case 011: case 012: case 013: case 014: break;
        default: h = UCH_POPJ_IF_PLAIN;break;
    }
    return h;
}

/**
 * @brief      Which handler does an ALU instruction ? SLOW if there isn't one.
 */
static int _ChooseALU(uint64_t ir) {
    const uint32_t q = F(1,0),bus = F(13,12),op = F(8,3);
    if (op == 040 && bus == 2 && q == 2) return UCH_MULTIPLY;
    if (op == 041 && bus == 3 && q == 1) return UCH_DIVIDE;
    if (bus != 1) return UCH_SLOW;
    if (q == 3) return (op == 003) ? UCH_LOADQM : (op == 005) ? UCH_LOADQA : UCH_SLOW;
    if (q != 0) return UCH_SLOW;
    switch(op) {
        case 000: return UCH_SETZ;
        case 001: return UCH_AND;
        case 002: return UCH_ANDCA;
        case 003: return UCH_SETM;
        case 005: return UCH_SETA;
        case 006: return UCH_XOR;
        case 007: return UCH_IOR;
        case 026: return BIT(2) ? UCH_SUB : UCH_SUB_1;
        case 031: return BIT(2) ? UCH_ADD_1 : UCH_ADD;
        case 034: return BIT(2) ? UCH_INC : UCH_SETM;
    }
    return UCH_SLOW;
}

/**
 * @brief      And a BYTE instruction. It sets x : a mask is 32 ones, shifted right, then left as far as the byte.
 */
static int _ChooseByte(uint64_t ir,MICROOP *op) {
    const uint32_t rotate = F(4,0),ones = 31 - F(9,5);                              // (F(9,5) is the length, less 1.)
    op->x = rotate | (ones << 5);
    if (F(11,10) == 3) return (F(13,12) == 1) ? UCH_LDB_LC : UCH_SLOW;
    switch(F(13,12)) {
        case 0: op->x = ones << 5;return UCH_DEPOSIT;
        case 1: return UCH_LDB;
    }
    if (rotate > ones) return UCH_SETA;                                             // Past the top of the word : the mask is 0
    return BIT(12) ? UCH_DPB : UCH_DEPOSIT;
}

static const uint8_t toFunction[32] = {                                             // Functional destinations. SLOW is not one
    [1] = UCH_TO_LC,[2] = UCH_TO_CONTROL,[010] = UCH_TO_TOP,[011] = UCH_TO_PUSH,[012] = UCH_TO_INDEX,
    [013] = UCH_TO_PDLINDEX,[014] = UCH_TO_PDLPOINTER,[015] = UCH_TO_SPC,[016] = UCH_TO_OALOW,[017] = UCH_TO_OAHIGH,
    [020] = UCH_TO_VMA,[021] = UCH_TO_VMA_READ,[022] = UCH_TO_VMA_WRITE,[023] = UCH_TO_VMA_MAP,
    [030] = UCH_TO_MD,[031] = UCH_TO_MD_READ,[032] = UCH_TO_MD_WRITE,[033] = UCH_TO_MD_MAP };

static int _DecodeResult(uint64_t ir,MICROOP *op) {                                 // ALU and BYTE
    int h;
    if (F(44,43) == 3) h = _ChooseByte(ir,op);
    else if (F(13,12) == 0 && F(1,0) == 0) { op->x = (31 - F(9,5)) << 5;h = UCH_DEPOSIT; } // (All zeros : see processor.md)
    else h = _ChooseALU(ir);
    if (h == UCH_SLOW) return h;
    if (BIT(25)) { op->d = AT_A(F(23,14));op->d2 = AT(garbage);return h; }
    op->d = AT_A(F(18,14));op->d2 = AT_M(F(18,14));
    if (F(23,19) == 0) return h;
    const int to = toFunction[F(23,19)];
    if (to == UCH_SLOW) return UCH_SLOW;
    op->d2 = handlers[to];
    return h + 1;                                                                   // The _F one
}

static int _DecodeJump(uint64_t ir,MICROOP *op) {
    static const uint8_t transfers[] = { UCH_JUMP,UCH_JUMP_N,UCH_CALL,UCH_CALL_N,UCH_RETURN,UCH_RETURN_N };
    static const uint8_t conditions[] = { UCH_SLOW,UCH_IF_LESS,UCH_IF_LESSEQUAL,UCH_IF_EQUAL,UCH_IF_FAULT,UCH_IF_INTERRUPT,UCH_IF_BREAK };
    if (F(9,8) == 3 || BIT(42) || F(11,10) != 0) return UCH_SLOW;                   // (Writing control memory is SLOW.)
    const int to = transfers[F(9,7)];
    op->d = F(25,12);op->x = F(4,0);
    op->d2 = handlers[to];
    if (BIT(5) == 0) return BIT(6) ? UCH_UNLESS_BIT : UCH_IF_BIT;
    if (F(2,0) == 7) return BIT(6) ? UCH_SLOW : to;
    const int h = conditions[F(2,0)];
    return (h != UCH_SLOW && BIT(6)) ? h + UCH_UNLESS_BIT - UCH_IF_BIT : h;
}

static int _DecodeDispatch(uint64_t ir,MICROOP *op) {
    if (BIT(24) || F(11,10) == 1 || F(11,10) == 2) return UCH_SLOW;
    if (F(9,8) != 0 && F(11,10) == 3) return UCH_SLOW;
    op->a = F(41,32);op->d = F(22,12);op->x = F(4,0);
    op->d2 = ((1u << F(7,5)) - 1) | (BIT(25) << 7) | (BIT(42) << 8) | (F(9,8) << 10);  // See UCD_... in ucpu_execute.h
    if (F(9,8) != 0) { op->d2 &= ~1u;return UCH_DISPATCH_MAP; }
    return (F(11,10) == 3) ? UCH_DISPATCH_LC : UCH_DISPATCH;
}

/**
 * @brief      Does it matter to this one if the instruction stream has gone on already ? The stream does that at the end of the
 *             instruction after a return to the main loop. Nearly always it makes no difference, so it is done with the return.
 */
static bool _SeesStream(uint64_t ir) {
    const uint32_t kind = F(44,43);
    if (F(11,10) == 3 || BIT(42)) return true;
    if (BIT(31) && F(30,26) >= 010 && F(30,26) <= 013) return true;
    if (kind == 1) return BIT(9) || (BIT(5) && F(2,0) >= 4 && F(2,0) <= 6);         // Another return, and faults
    if (kind == 2) return true;                                                     // (What it does is in the dispatch memory)
    return !BIT(25) && (F(23,19) == 1 || F(23,19) == 2 || F(23,19) >= 020);
}

/**
 * @brief      Decode one.
 */
void UCPUDecode(MICROOP *op,uint64_t ir) {
    memset(op,0,sizeof(*op));
    op->a = AT_A(F(41,32));
    int h = UCH_SLOW;
    const uint32_t kind = F(44,43);
    if (kind == 0 || kind == 3) { if (F(11,10) == 0 || (F(11,10) == 3 && kind == 3)) h = _DecodeResult(ir,op); }
    else h = (kind == 1) ? _DecodeJump(ir,op) : _DecodeDispatch(ir,op);

    if (_SeesStream(ir)) op->x |= UCX_STREAM;
    int from = UCH_SLOW;                                                            // Does its M source need work ?
    if (!BIT(31)) op->m = AT_M(F(30,26));
    else {
        op->m = AT_F(F(30,26));
        switch(F(30,26)) {
            case 0: case 2: case 3: case 7: case 010: case 012: break;
            case 1:   from = UCH_FROM_SPC;break;
            case 5:   from = UCH_FROM_INDEX;break;
            case 011: from = UCH_FROM_MAP;break;
            case 013: from = UCH_FROM_LC;break;
            case 014: from = UCH_FROM_SPC_POP;break;
            case 024: from = UCH_FROM_POP;break;
            case 025: from = UCH_FROM_TOP;break;
            default:  h = UCH_SLOW;break;
        }
    }
    const bool popj = BIT(42) && kind != 2;                                         // (A DISPATCH does its own.)
    const int first = popj ? _ChooseReturn(ir) : UCH_POPJ;
    if (first == UCH_SLOW) h = UCH_SLOW;
    if (F(11,10) != 0 && from != UCH_SLOW) h = UCH_SLOW;                            // (LDB_LC may go to SLOW, which would pop again.)
    if (h == UCH_SLOW) { op->go = handlers[UCH_SLOW];return; }
    op->last = handlers[h];
    op->then = (from != UCH_SLOW) ? handlers[from] : op->last;
    op->go = popj ? handlers[first] : op->then;
}

// *******************************************************************************************
//
//                                      Loading an MCR file
//
// *******************************************************************************************

static inline uint32_t _Word(const uint8_t *data,uint32_t i,bool isSwapped) {
    const uint32_t w = data[i*4] | (data[i*4+1] << 8) | (data[i*4+2] << 16) | ((uint32_t)data[i*4+3] << 24);
    return isSwapped ? ((w >> 16) | (w << 16)) : w;
}

/**
 * @brief      Load an MCR file's control, dispatch and A memory. What goes in main memory is left for the PROM.
 *
 * @param[in]  toProm  Its control memory is the PROM
 */
bool UCPULoadMCR(const uint8_t *data,uint32_t size,bool toProm) {
    const uint32_t words = size / 4;
    const bool isSwapped = words > 0 && _Word(data,0,false) == 0x10000;             // (sys/ubin's have their halves swapped.)
    const bool wasOn = ucpu.isPromOn;
    if (toProm) UCPUShowProm(false);
    bool ok = false;
    for (uint32_t i = 0;i + 3 <= words;) {
        const uint32_t kind = _Word(data,i,isSwapped),start = _Word(data,i+1,isSwapped),count = _Word(data,i+2,isSwapped);
        const uint32_t left = words - i - 3;
        i += 3;
        if (kind == 1) {
            if (count > left / 2) break;
            for (uint32_t k = 0;k < count;k++,i += 2) {
                const uint64_t w = ((uint64_t)(_Word(data,i,isSwapped) & 0xFFFF) << 32) | _Word(data,i+1,isSwapped);
                if (toProm) ucpu.prom[(start + k) % UC_PROM_SIZE] = w; else UCPUWriteCode(start + k,w);
            }
        } else if (kind == 2) {
            if (count > left) break;
            for (uint32_t k = 0;k < count;k++) ucpu.dmem[(start + k) % UC_DMEM_SIZE] = _Word(data,i++,isSwapped);
        } else if (kind == 3) {
            i++;
        } else if (kind == 4) {                                                     // The last
            if (count > left) break;
            for (uint32_t k = 0;k < count;k++) {
                const uint32_t a = (start + k) % UC_AMEM_SIZE;
                ucpu.a[a] = _Word(data,i++,isSwapped);
                if (a < UC_MMEM_SIZE) ucpu.m[a] = ucpu.a[a];
            }
            ok = true;break;
        } else break;
    }
    UCPUShowProm(wasOn);
    return ok;
}
