// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ucpu_execute.h
//      Purpose :   The CADR's processor : running microinstructions.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Included by the machine, once, after these macros :
//
//          UC_RUN                  the name of the function it makes, void UC_RUN(int count)
//          UC_START                and of bool UC_START(void), which sets the processor up to use it
//          UC_READ(address)        read a word of the physical bus (22 bits)
//          UC_WRITE(address,data)  write one
//          UC_INTERRUPT()          is there an interrupt ?
//
//      The CADR fetches an instruction while it does the one before, so the one after a jump is done as well,
//      unless the jump has its N bit. Here "ir" is the one that has been fetched and "pc" the one that will be.
//      Both only point at decoded instructions, so fetching is adding 16. A jump changes pc. One with N changes
//      both, and counts the cycle that the real one loses.
//
//      Each handler ends with NEXT, which goes straight to the next one's. An instruction's handlers are, in
//      order, POPJ (the return, done first if that makes no difference), FROM_ (an M source that isn't only a
//      register), its own, and TO_ (a functional destination). Most have only their own.
//
//      SLOW is for everything else. _DoSlowly() works from the 48 bits, as tests/reference.c does. It may be
//      ten times slower, so it matters only that it is right.
//

#include <stddef.h>
#include "ucpu_module.h"
#include "ucpu_handlers.h"
#include "common_module.h"

#define UCD_LENGTH      (0x7F)                                                      // In a DISPATCH's d2 : the mask
#define UCD_OWN         (0x80)                                                      // PUSH-OWN-ADDRESS
#define UCD_POPJ        (0x100)
#define UCD_MAP_SHIFT   (10)                                                        // Map bit 18, 19 : 1, 2

#define UC_AT(offset)   (*(uint32_t *)((char *)c + (offset)))                       // An operand
#define UC_ROTATE(v,n)  (((v) << ((n) & 31)) | ((v) >> (-(n) & 31)))                // Left

// *******************************************************************************************
//
//                                  Memory, and the return stack
//
// *******************************************************************************************

static inline __attribute__((always_inline)) uint32_t _MapEntry(const UCPU *c,uint32_t va) {
    return c->l2map[(c->l1map[(va >> 13) & 0x7FF] << 5) | ((va >> 8) & 0x1F)];
}

/**
 * @brief      A memory cycle at the VMA. It is done at once, if the map allows it.
 */
static inline __attribute__((always_inline)) void _StartRead(UCPU *c) {
    const uint32_t va = c->f[UCF_VMA],entry = _MapEntry(c,va);
    if ((entry & UC_MAP_ACCESS) == 0) { c->faultBits = UC_NO_ACCESS;return; }
    c->faultBits = 0;
    c->f[UCF_MD] = UC_READ(((entry & 0x3FFF) << 8) | (va & 0xFF));
}

static inline __attribute__((always_inline)) void _StartWrite(UCPU *c) {
    const uint32_t va = c->f[UCF_VMA],entry = _MapEntry(c,va);
    if ((entry & UC_MAP_ACCESS) == 0) { c->faultBits = UC_NO_ACCESS;return; }
    if ((entry & UC_MAP_WRITE) == 0) { c->faultBits = UC_NO_WRITE;return; }
    c->faultBits = 0;
    UC_WRITE(((entry & 0x3FFF) << 8) | (va & 0xFF),c->f[UCF_MD]);
}

static inline void _WriteMap(UCPU *c) {                                             // MD is the address, VMA the data
    const uint32_t a = c->f[UCF_MD],v = c->f[UCF_VMA];
    uint8_t *l1 = &c->l1map[(a >> 13) & 0x7FF];
    if (v & (1u << 26)) *l1 = v >> 27;
    if (v & (1u << 25)) c->l2map[(*l1 << 5) | ((a >> 8) & 0x1F)] = v & 0xFFFFFF;
}

static inline __attribute__((always_inline)) void _Push(UCPU *c,uint32_t value) {
    const uint32_t p = (c->spcPointer + 1) & (UC_SPC_SIZE-1);
    c->spcPointer = p;c->spc[p] = value;
}

static inline __attribute__((always_inline)) uint32_t _Pop(UCPU *c) {
    const uint32_t p = c->spcPointer;
    c->spcPointer = (p - 1) & (UC_SPC_SIZE-1);
    return c->spc[p];
}

static inline uint32_t _NeedsFetch(const UCPU *c) {                                 // Is the next unit in a new word ?
    return c->wrongWord || (c->lc & ((c->interruptControl & UC_IC_BYTE) ? 3 : 2)) == 0;
}

static inline uint32_t _SpcSource(const UCPU *c) { return (c->spcPointer << 24) | c->spc[c->spcPointer]; }

static inline uint32_t _MapSource(const UCPU *c) {
    const uint32_t md = c->f[UCF_MD];
    return c->faultBits | ((uint32_t)c->l1map[(md >> 13) & 0x7FF] << 24) | _MapEntry(c,md);
}

static inline uint32_t _LCSource(const UCPU *c) {
    const uint32_t mask = (c->interruptControl & UC_IC_BYTE) ? UC_LC_MASK : UC_LC_MASK - 1;
    return (c->lc & mask) | c->interruptControl | (_NeedsFetch(c) ? (1u << 31) : 0);
}

/**
 * @brief      Go on to the next halfword (or byte) of the macroinstructions.
 *
 * @return     Was a new word fetched ?
 */
static inline __attribute__((always_inline)) bool _Advance(UCPU *c) {
    const uint32_t old = c->lc;
    const bool isByte = (c->interruptControl & UC_IC_BYTE) != 0;
    c->lc = isByte ? ((old + 1) & UC_LC_MASK) : ((old + 2) & (UC_LC_MASK - 1));
    if (!c->wrongWord && (old & (isByte ? 3 : 2)) != 0) return false;
    c->wrongWord = 0;
    c->f[UCF_VMA] = old >> 2;
    _StartRead(c);
    return true;
}

/**
 * @brief      Where a RETURN goes. If it is to the main loop, and the next macroinstruction is already here,
 *             that is two further on. The stream goes on at the end of the next instruction, but if that one
 *             can't tell, it is done now.
 *
 * @param[in]  next  The next instruction, or NULL if it isn't to be done
 */
static inline __attribute__((always_inline)) uint32_t _ReturnTo(UCPU *c,const MICROOP *next) {
    uint32_t v = _Pop(c);
    if (v & UC_SPC_MACRO) {
        if (next != NULL && (next->x & UCX_STREAM)) { c->isLate = 1;if (!_NeedsFetch(c)) v |= 2; }
        else if (!_Advance(c)) v |= 2;
    }
    return v & (UC_IMEM_SIZE-1);
}

// *******************************************************************************************
//
//                              The slow way : anything, from its 48 bits
//
// *******************************************************************************************

#define F(top,bottom)   ((uint32_t)((ir >> (bottom)) & ((1ull << ((top) - (bottom) + 1)) - 1)))
#define BIT(n)          ((uint32_t)((ir >> (n)) & 1))

static uint32_t _SlowSource(UCPU *c,uint64_t ir,uint32_t address) {
    static int reported = 0;
    if (!BIT(31)) return c->m[F(30,26)];
    const uint32_t top = _SpcSource(c);
    uint32_t *pointer = &c->f[UCF_PDLPOINTER],v;
    switch(F(30,26)) {
        case 0: case 2: case 3: case 7: case 010: case 012: return c->f[F(30,26)];
        case 1:   return top;
        case 4:   v = c->pdl[c->f[UCF_PDLINDEX]];*pointer = (*pointer - 1) & (UC_PDL_SIZE-1);return v;
        case 5:   return c->pdl[c->f[UCF_PDLINDEX]];
        case 011: return _MapSource(c);
        case 013: return _LCSource(c);
        case 014: _Pop(c);return top;
        case 024: v = c->pdl[*pointer];*pointer = (*pointer - 1) & (UC_PDL_SIZE-1);return v;
        case 025: return c->pdl[*pointer];
    }
    if (reported++ < 4) LOG("Functional source %o isn't one, at %o",(unsigned)F(30,26),(unsigned)address);
    return 0;                                                                       // (UCADR has two, by mistake. 6 is limits.md.)
}

static void _ToFunction(UCPU *c,uint32_t n,uint32_t v,MICROOP **ir,uint32_t next) { // A functional destination
    uint32_t *f = c->f;
    switch(n) {
        case 1:   c->lc = v & UC_LC_MASK;c->wrongWord = 1;break;
        case 2:   c->interruptControl = v & UC_IC_BITS;break;
        case 010: c->pdl[f[UCF_PDLPOINTER]] = v;break;
        case 011: f[UCF_PDLPOINTER] = (f[UCF_PDLPOINTER] + 1) & (UC_PDL_SIZE-1);c->pdl[f[UCF_PDLPOINTER]] = v;break;
        case 012: c->pdl[f[UCF_PDLINDEX]] = v;break;
        case 013: f[UCF_PDLINDEX] = v & (UC_PDL_SIZE-1);break;
        case 014: f[UCF_PDLPOINTER] = v & (UC_PDL_SIZE-1);break;
        case 015: _Push(c,v & 0x7FFFF);break;
        case 016: *ir = UCPUChangeNext(*ir,next,v & 0x3FFFFFF);break;
        case 017: *ir = UCPUChangeNext(*ir,next,(uint64_t)(v & 0x3FFFFF) << 26);break;
        case 020: f[UCF_VMA] = v;break;
        case 021: f[UCF_VMA] = v;_StartRead(c);break;
        case 022: f[UCF_VMA] = v;_StartWrite(c);break;
        case 023: f[UCF_VMA] = v;_WriteMap(c);break;
        case 030: f[UCF_MD] = v;break;
        case 031: f[UCF_MD] = v;_StartRead(c);break;
        case 032: f[UCF_MD] = v;_StartWrite(c);break;
        case 033: f[UCF_MD] = v;_WriteMap(c);break;
    }
}

/**
 * @brief      The ALU : the 74181's functions, in the CADR's order. m and a are signed, so bit 32 is the true
 *             sign, which the CADR's ALU has a 33rd bit for.
 */
static int64_t _ALU(uint32_t op,int64_t m,int64_t a,int64_t carry) {
    switch(op) {
        case 000: return 0;                     case 001: return m & a;
        case 002: return m & ~a;                case 003: return m;
        case 004: return ~m & a;                case 005: return a;
        case 006: return m ^ a;                 case 007: return m | a;
        case 010: return ~m & ~a;               case 011: return ~(m ^ a);
        case 012: return ~a;                    case 013: return m | ~a;
        case 014: return ~m;                    case 015: return ~m | a;
        case 016: return ~m | ~a;               case 017: return -1;
        case 020: return carry - 1;             case 021: return (m & a) - 1 + carry;
        case 022: return (m & ~a) - 1 + carry;  case 023: return m - 1 + carry;
        case 024: return (m | ~a) + carry;      case 025: return (m | ~a) + (m & a) + carry;
        case 026: return m - a - 1 + carry;     case 027: return (m | ~a) + m + carry;
        case 030: return (m | a) + carry;       case 031: return m + a + carry;
        case 032: return (m | a) + (m & ~a) + carry;
        case 033: return (m | a) + m + carry;   case 034: return m + carry;
        case 035: return m + (m & a) + carry;   case 036: return m + (m | ~a) + carry;
        case 037: return m + m + carry;
    }
    return m;
}

static uint32_t _SlowALU(UCPU *c,uint64_t ir,int32_t m,int32_t a) {
    const uint32_t q = c->f[UCF_Q];
    int64_t r;
    bool isAdd = (q & 1) == 0;                                                      // (Too much was taken away.)
    switch(F(8,3)) {
        case 040: r = (q & 1) ? (int64_t)m + a : m;break;                           // Multiply step
        case 051: isAdd = false;                                                    // Divide, the first step
                  // fall through
        case 041: r = (isAdd != (a < 0)) ? (int64_t)m + a : (int64_t)m - a;break;   // The others
        case 045: r = !isAdd ? m : (a < 0) ? (int64_t)m - a : (int64_t)m + a;break; // Correcting the remainder
        default:  r = _ALU(F(8,3),m,a,BIT(2));break;                                // (The rest of the conditional ones are M)
    }
    const uint32_t alu = (uint32_t)r;
    switch(F(1,0)) {
        case 1: c->f[UCF_Q] = (q << 1) | (~alu >> 31);break;
        case 2: c->f[UCF_Q] = (q >> 1) | (alu << 31);break;
        case 3: c->f[UCF_Q] = alu;break;
    }
    switch(F(13,12)) {
        case 1: return alu;
        case 2: return (uint32_t)(r >> 1);
        case 3: return (alu << 1) | (q >> 31);
    }
    const uint32_t mask = 0xFFFFFFFFu >> (31 - F(9,5));                             // The byte extractor, with nothing asked of it
    return ((uint32_t)m & mask) | ((uint32_t)a & ~mask);
}

static uint32_t _SlowByte(uint64_t ir,uint32_t m,uint32_t a) {
    const uint32_t rotate = F(4,0),right = BIT(13) ? rotate : 0;
    const uint32_t mask = (0xFFFFFFFFu << right) & (0xFFFFFFFFu >> (31 - ((right + F(9,5)) & 31)));
    if (BIT(12)) m = UC_ROTATE(m,rotate);
    return (m & mask) | (a & ~mask);
}

static bool _SlowCondition(const UCPU *c,uint64_t ir,uint32_t m,uint32_t a) {
    bool is = (UC_ROTATE(m,F(4,0)) & 1) != 0;
    if (BIT(5)) {
        const uint32_t control = c->interruptControl;
        const bool fault = c->faultBits != 0,interrupt = (control & UC_IC_ENABLE) != 0 && UC_INTERRUPT();
        switch(F(2,0)) {
            case 1: is = (int32_t)m < (int32_t)a;break;
            case 2: is = (int32_t)m <= (int32_t)a;break;
            case 3: is = m == a;break;
            case 4: is = fault;break;
            case 5: is = fault || interrupt;break;
            case 6: is = fault || interrupt || (control & UC_IC_BREAK) != 0;break;
            case 7: is = true;break;
        }
    }
    return is != (BIT(6) != 0);
}

/**
 * @brief      Do one. ir and pc in the state are the next two, and are changed if it is a jump.
 *
 * @return     How many of the next are skipped : 0 or 1.
 */
static __attribute__((noinline)) int KEEPINRAM(_DoSlowly)(UCPU *c,const MICROOP *op) {
    uint64_t ir = UCPUGetWord(op);
    const uint32_t address = UCPUAddress(op),next = (uint32_t)(c->pc - c->code) - 1;
    c->slow++;
    if (F(11,10) == 3) {                                                            // The LC says which part of the word
        const uint32_t lc = c->lc;
        if (c->interruptControl & UC_IC_BYTE) ir ^= ((~((lc >> 1) ^ lc) & 1) << 4) | ((~lc & 1) << 3);
        else ir ^= (~(lc >> 1) & 1) << 4;
    }
    if (F(11,10) == 1) { c->isHalted = true;c->haltAddress = address;LOG("HALT-CONS at %o",(unsigned)address); }
    const uint32_t a = c->a[F(41,32)],m = _SlowSource(c,ir,address),kind = F(44,43);
    bool isReturn = BIT(42) != 0;
    int skip = 0;
    if (kind == 0 || kind == 3) {
        const uint32_t v = (kind == 0) ? _SlowALU(c,ir,m,a) : _SlowByte(ir,m,a);
        if (BIT(25)) c->a[F(23,14)] = v;
        else {
            c->a[F(18,14)] = c->m[F(18,14)] = v;
            _ToFunction(c,F(23,19),v,&c->ir,next & (UC_IMEM_SIZE-1));
        }
    } else {
        uint32_t entry,own = next;                                                  // R, P, N and the address, as in dispatch memory
        if (kind == 1) {
            if (!_SlowCondition(c,ir,m,a)) entry = 3 << 15;
            else if (F(9,8) == 3) {                                                 // Write control memory. The next is what it was
                if (UCPUAddress(c->ir) == F(25,12)) c->ir = UCPUChangeNext(c->ir,F(25,12),0);
                UCPUWriteCode(F(25,12),((uint64_t)(a & 0xFFFF) << 32) | m);
                entry = 3 << 15;
            }
            else { entry = (F(9,7) << 14) | F(25,12);if (BIT(9)) isReturn = false; } // (It is the same return.)
        } else {
            uint32_t index = UC_ROTATE(m,F(4,0)) & ((1u << F(7,5)) - 1);
            if (F(9,8) != 0) index = (index & ~1u) | (((_MapEntry(c,c->f[UCF_MD]) >> 18) & F(9,8)) != 0);
            index |= F(22,12);
            c->f[UCF_CONSTANT] = F(41,32);
            if (F(11,10) == 2) { c->dmem[index] = a & 0x3FFFF;entry = 3 << 15; }
            else {
                if (BIT(24)) _Advance(c);
                entry = c->dmem[index];
                if (BIT(25)) own = address;
                if (((entry >> 15) & 3) != 3) isReturn = false;
            }
        }
        const uint32_t transfer = (entry >> 15) & 3;                                // 0 jump, 1 call, 2 return, 3 none
        skip = (entry >> 14) & 1;
        if (transfer == 1) _Push(c,(skip ? own : next + 1) & (UC_IMEM_SIZE-1));
        if (transfer != 3) c->pc = c->code + ((transfer == 2) ? _ReturnTo(c,skip ? NULL : c->ir) : (entry & (UC_IMEM_SIZE-1)));
    }
    if (isReturn) c->pc = c->code + _ReturnTo(c,skip ? NULL : c->ir);
    return skip;
}

#undef F
#undef BIT

// *******************************************************************************************
//
//                                      The quick way
//
// *******************************************************************************************

#ifdef UC_BY_NUMBER                                                                 // (The sanitisers make the code too long)
#define GO(number)      goto *where[number]
#else
#define GO(offset)      goto *((char *)&&BASE + (offset))
#endif
#define NEXT            { op = ir;ir = pc++;if (--left < 0) goto STOP;GO(op->go); }
#define SKIP_TO(p)      { ir = (p);pc = ir + 1;left--;NEXT; }                       // With N : the one after isn't done
#define M               UC_AT(op->m)
#define A               UC_AT(op->a)
//
//      The two of a handler that has a result : one puts it in memory, the other gives it to a TO_.
//
#define RESULT(name,work) \
    name: { const uint32_t m = M,a = A;uint32_t v;(void)m;(void)a;work;UC_AT(op->d) = v;UC_AT(op->d2) = v;NEXT; } \
    name##_F: { const uint32_t m = M,a = A;(void)m;(void)a;work;UC_AT(op->d) = v;UC_AT(op->d + mFromA) = v;GO((int16_t)op->d2); }
#define CONDITION(name,test) \
    IF_##name: { const uint32_t m = M,a = A;(void)m;(void)a;if (test) GO((int16_t)op->d2);NEXT; } \
    UNLESS_##name: { const uint32_t m = M,a = A;(void)m;(void)a;if (!(test)) GO((int16_t)op->d2);NEXT; }
#define SAVE()          { c->ir = ir;c->pc = pc; }                                  // For what is done in functions
#define LOAD()          { ir = c->ir;pc = c->pc; }
#define AFTER_WRITE()   { if (__builtin_expect(c->isPromWanted != c->isPromOn,0)) goto PROM_CHANGED; }
#define HAS_INTERRUPT() ((c->interruptControl & UC_IC_ENABLE) != 0 && UC_INTERRUPT())

/**
 * @brief      Run some microinstructions, or fewer if it halts.
 *
 * @param[in]  count    How many
 * @param      offsets  If not NULL, it runs none, and says where the handlers are, by UCH_...
 */
static __attribute__((noinline,noclone)) void KEEPINRAM(_Run)(int count,int16_t *offsets) {
    #ifdef UC_BY_NUMBER
    #define UC_WHERE_ONE(n) &&n,
    #define UC_WHERE_TWO(n) &&n,&&n##_F,
    static const void *const where[] = { UC_HANDLERS(UC_WHERE_ONE,UC_WHERE_TWO) };
    if (offsets != NULL) { for (int i = 0;i < UCH_COUNT;i++) offsets[i] = i;return; }
    (void)&&BASE;
    #else
    #define UC_WHERE_ONE(n) (char *)&&n - (char *)&&BASE,
    #define UC_WHERE_TWO(n) (char *)&&n - (char *)&&BASE,(char *)&&n##_F - (char *)&&BASE,
    static const int where[] = { UC_HANDLERS(UC_WHERE_ONE,UC_WHERE_TWO) };
    if (offsets != NULL) {
        for (int i = 0;i < UCH_COUNT;i++) { offsets[i] = where[i];ASSERT(offsets[i] == where[i]); }
        return;
    }
    #endif
    UCPU *c = &ucpu;
    __asm__("" : "+r"(c));                                                          // (Or it is an address each time.)
    MICROOP *const code = c->code;
    const intptr_t mFromA = (intptr_t)offsetof(UCPU,m) - (intptr_t)offsetof(UCPU,a);   // (M memory is before A)
    MICROOP *ir = c->ir;
    MICROOP *pc = c->pc;
    const MICROOP *op;
    uint32_t v = 0;
    int left = count;
    if (c->isLate) goto LATE;
    NEXT;

BASE:                                                                               // (The compiler may put some before it.)
LATE:                                                                               // The one after a return, that sees the stream
    op = ir;ir = pc++;
    if (--left < 0) goto STOP;                                                      // It is still late, next time
SLOW:
    SAVE();
    {
        const bool wasLate = c->isLate != 0;
        c->isLate = 0;
        const int skip = _DoSlowly(c,op);
        if (wasLate) _Advance(c);
        LOAD();
        AFTER_WRITE();
        if (c->isHalted) { count -= left;left = 0; }                                // Stop, but count what was done
        if (c->isLate) goto LATE;
        if (skip) SKIP_TO(pc);
    }
    NEXT;
NOTHING:
    NEXT;
AROUND:                                                                             // Past the end of control memory is 0
    op -= UC_IMEM_SIZE;
    if (ir > code + UC_IMEM_SIZE) ir -= UC_IMEM_SIZE;
    if (pc > code + UC_IMEM_SIZE) pc -= UC_IMEM_SIZE;
    GO(op->go);
POPJ:
    if (__builtin_expect(ir->x & UCX_STREAM,0) && (c->spc[c->spcPointer] & UC_SPC_MACRO)) goto SLOW;
    pc = code + _ReturnTo(c,NULL);
    GO(op->then);
POPJ_IF_PLAIN:
    if (c->spc[c->spcPointer] & UC_SPC_MACRO) goto SLOW;
    pc = code + (_Pop(c) & (UC_IMEM_SIZE-1));
    GO(op->then);

    //
    //      M sources that aren't only a register. What they get goes where a register would be : source n's
    //      in f[n], which nothing else uses.
    //
FROM_POP:
    {
        const uint32_t p = c->f[UCF_PDLPOINTER];
        c->f[024] = c->pdl[p];
        c->f[UCF_PDLPOINTER] = (p - 1) & (UC_PDL_SIZE-1);
        GO(op->last);
    }
FROM_TOP:
    c->f[025] = c->pdl[c->f[UCF_PDLPOINTER]];
    GO(op->last);
FROM_INDEX:
    c->f[5] = c->pdl[c->f[UCF_PDLINDEX]];
    GO(op->last);
FROM_SPC:
    c->f[1] = _SpcSource(c);
    GO(op->last);
FROM_SPC_POP:
    c->f[014] = _SpcSource(c);
    _Pop(c);
    GO(op->last);
FROM_MAP:
    c->f[011] = _MapSource(c);
    GO(op->last);
FROM_LC:
    c->f[013] = _LCSource(c);
    GO(op->last);

    //
    //      ALU
    //
    RESULT(SETM,v = m)
    RESULT(SETA,v = a)
    RESULT(SETZ,v = 0)
    RESULT(ADD,v = m + a)
    RESULT(SUB,v = m - a)
    RESULT(ADD_1,v = m + a + 1)
    RESULT(SUB_1,v = m - a - 1)
    RESULT(AND,v = m & a)
    RESULT(ANDCA,v = m & ~a)
    RESULT(IOR,v = m | a)
    RESULT(XOR,v = m ^ a)
    RESULT(INC,v = m + 1)
    RESULT(LOADQM,v = c->f[UCF_Q] = m)
    RESULT(LOADQA,v = c->f[UCF_Q] = a)
    //
    //      A step of multiplying : add if Q is odd, then shift both right. The sign that comes in is the true
    //      one : if the signs differ it can't overflow, and is the sum's. If not, it is theirs.
    //
    RESULT(MULTIPLY,{
        const uint32_t q = c->f[UCF_Q];
        uint32_t sum = m;uint32_t sign = m;
        if (q & 1) { sum = m + a;sign = ((int32_t)(m ^ a) < 0) ? sum : m; }
        c->f[UCF_Q] = (q >> 1) | (sum << 31);
        v = (sum >> 1) | (sign & 0x80000000u);
    })
    //
    //      A step of dividing : add if too much was taken away last time (Q is even), or else subtract, or the
    //      other way round if dividing by a negative number. Then shift both left.
    //
    RESULT(DIVIDE,{
        const uint32_t q = c->f[UCF_Q];
        const uint32_t r = ((q ^ (a >> 31)) & 1) ? m - a : m + a;
        c->f[UCF_Q] = (q << 1) | (~r >> 31);
        v = (r << 1) | (q >> 31);
    })

    //
    //      BYTE : a mask chooses between M, perhaps rotated, and A.
    //
    #define ONES        (0xFFFFFFFFu >> ((op->x >> 5) & 31))
    #define MERGE(b,mask) ((((b) ^ a) & (mask)) ^ a)
    RESULT(LDB,v = MERGE(UC_ROTATE(m,op->x),ONES))
    RESULT(DPB,v = MERGE(UC_ROTATE(m,op->x),ONES << (op->x & 31)))
    RESULT(DEPOSIT,v = MERGE(m,ONES << (op->x & 31)))
    RESULT(LDB_LC,{                                                                 // From the macroinstruction
        if (c->interruptControl & UC_IC_BYTE) goto SLOW;
        v = MERGE(UC_ROTATE(m,op->x ^ ((~c->lc & 2) << 3)),ONES);
    })

    //
    //      Functional destinations. M and A memory have been written.
    //
TO_LC:          c->lc = v & UC_LC_MASK;c->wrongWord = 1;NEXT;
TO_CONTROL:     c->interruptControl = v & UC_IC_BITS;NEXT;
TO_TOP:         c->pdl[c->f[UCF_PDLPOINTER]] = v;NEXT;
TO_PUSH:
    {
        const uint32_t p = (c->f[UCF_PDLPOINTER] + 1) & (UC_PDL_SIZE-1);
        c->f[UCF_PDLPOINTER] = p;c->pdl[p] = v;NEXT;
    }
TO_INDEX:       c->pdl[c->f[UCF_PDLINDEX]] = v;NEXT;
TO_PDLINDEX:    c->f[UCF_PDLINDEX] = v & (UC_PDL_SIZE-1);NEXT;
TO_PDLPOINTER:  c->f[UCF_PDLPOINTER] = v & (UC_PDL_SIZE-1);NEXT;
TO_SPC:         _Push(c,v & 0x7FFFF);NEXT;
TO_VMA:         c->f[UCF_VMA] = v;NEXT;
TO_VMA_READ:    c->f[UCF_VMA] = v;_StartRead(c);NEXT;
TO_VMA_WRITE:   c->f[UCF_VMA] = v;_StartWrite(c);AFTER_WRITE();NEXT;
TO_VMA_MAP:     c->f[UCF_VMA] = v;_WriteMap(c);NEXT;
TO_MD:          c->f[UCF_MD] = v;NEXT;
TO_MD_READ:     c->f[UCF_MD] = v;_StartRead(c);NEXT;
TO_MD_WRITE:    c->f[UCF_MD] = v;_StartWrite(c);AFTER_WRITE();NEXT;
TO_MD_MAP:      c->f[UCF_MD] = v;_WriteMap(c);NEXT;
TO_OALOW:       ir = UCPUChangeNext(ir,(uint32_t)(pc - code - 1) & (UC_IMEM_SIZE-1),v & 0x3FFFFFF);NEXT;
TO_OAHIGH:      ir = UCPUChangeNext(ir,(uint32_t)(pc - code - 1) & (UC_IMEM_SIZE-1),(uint64_t)(v & 0x3FFFFF) << 26);NEXT;

    //
    //      JUMP. A condition goes on to one of the first six. A call's return address is the instruction after
    //      the one that is still done, or with N the one that isn't. (pc is the one after ir.)
    //
JUMP:           pc = code + op->d;NEXT;
JUMP_N:         SKIP_TO(code + op->d);
CALL:           _Push(c,(uint32_t)(pc - code) & (UC_IMEM_SIZE-1));pc = code + op->d;NEXT;
CALL_N:         _Push(c,(uint32_t)(pc - code - 1) & (UC_IMEM_SIZE-1));SKIP_TO(code + op->d);
RETURN:
    pc = code + _ReturnTo(c,ir);
    if (__builtin_expect(c->isLate,0)) goto LATE;
    NEXT;
RETURN_N:       SKIP_TO(code + _ReturnTo(c,NULL));

    CONDITION(BIT,(UC_ROTATE(m,op->x) & 1) != 0)
    CONDITION(LESS,(int32_t)m < (int32_t)a)
    CONDITION(LESSEQUAL,(int32_t)m <= (int32_t)a)
    CONDITION(EQUAL,m == a)
    CONDITION(FAULT,c->faultBits != 0)
    CONDITION(INTERRUPT,c->faultBits != 0 || HAS_INTERRUPT())
    CONDITION(BREAK,c->faultBits != 0 || (c->interruptControl & UC_IC_BREAK) != 0 || HAS_INTERRUPT())

    //
    //      DISPATCH. "v" is the place in dispatch memory.
    //
DISPATCH_LC:
    if (c->interruptControl & UC_IC_BYTE) goto SLOW;
    v = op->x ^ ((~c->lc & 2) << 3);
    v = op->d | (UC_ROTATE(M,v) & (op->d2 & UCD_LENGTH));
    goto DISPATCHED;
DISPATCH_MAP:
    v = op->d | (UC_ROTATE(M,op->x) & (op->d2 & UCD_LENGTH));
    if ((_MapEntry(c,c->f[UCF_MD]) >> 18) & (op->d2 >> UCD_MAP_SHIFT)) v |= 1;
    goto DISPATCHED;
DISPATCH:
    v = op->d | (UC_ROTATE(M,op->x) & (op->d2 & UCD_LENGTH));
DISPATCHED:
    {
        const uint32_t entry = c->dmem[v];
        MICROOP *const target = code + (entry & (UC_IMEM_SIZE-1));
        c->f[UCF_CONSTANT] = op->a;
        switch((entry >> 14) & 7) {
            case 0: pc = target;NEXT;
            case 1: SKIP_TO(target);
            case 2: _Push(c,(uint32_t)(pc - code) & (UC_IMEM_SIZE-1));pc = target;NEXT;
            case 3:
                _Push(c,(op->d2 & UCD_OWN) ? UCPUAddress(op) : (uint32_t)(pc - code - 1) & (UC_IMEM_SIZE-1));
                SKIP_TO(target);
            case 4: goto RETURN;
            case 5: goto RETURN_N;
            case 6: if (op->d2 & UCD_POPJ) goto RETURN;                             // It falls through
                    NEXT;
            default: if (op->d2 & UCD_POPJ) goto RETURN_N;
                    SKIP_TO(pc);
        }
    }

PROM_CHANGED:                                                                       // The next was fetched before it did
    if (ir >= code && ir < code + UC_PROM_OVER) ir = UCPUChangeNext(ir,(uint32_t)(ir - code),0);
    UCPUShowProm(c->isPromWanted);
    if (c->isHalted) { count -= left;left = 0; }
    if (c->isLate) goto LATE;
    NEXT;

STOP:                                                                               // op is the next, and hasn't been done
    c->ir = (MICROOP *)op;c->pc = pc - 1;
    c->cycles += count - (left + 1);
}

/**
 * @brief      Run about so many. It is one more if the last of them skips.
 */
static void UC_RUN(int count) { _Run(count,NULL); }

static bool UC_START(void) {
    static int16_t offsets[UCH_COUNT];
    _Run(0,offsets);
    return UCPUInitialise(UC_RUN,offsets);
}
