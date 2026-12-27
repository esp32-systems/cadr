// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ucputest.c
//      Purpose :   Tests of the processor core on the PC : hand-made microprograms with the
//                  results the documents predict, the microcode's own multiply and divide
//                  routines against C arithmetic, and the PROM as far as its first device
//                  access. Build and run : make -C source/components/ucpu/test
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include "common_module.h"
#include "cadr_module.h"
#include "chaos_module.h"

void COMPrint(char *format,...) {                                                   // The library's, for the test
    if (strncmp(format,"HALT",4) == 0) return;                                        // (Each test ends with one.)
    va_list a;va_start(a,format);vprintf(format,a);va_end(a);printf("\n");
}

//
//      What the machine needs, but the processor doesn't.
//
void SNDBeep(int frequency,int ms) { }
bool DSKInitialise(void) { return true; }
bool DSKMove(uint32_t block,uint32_t *page,bool isWrite) { return false; }
void KEYReset(void) { }
void CHAInitialise(const CHAHOST *host) { }
void CHAReset(void) { }
uint32_t CHARead(uint32_t offset) { return 0; }
void CHAWrite(uint32_t offset,uint32_t data) { }
int CHAInterrupt(void) { return 0; }
int64_t DATGet(void) { return 0; }

static int failures = 0,checks = 0;

static void Check(const char *what,uint32_t got,uint32_t expected) {
    checks++;
    if (got != expected) { failures++;printf("FAIL %s : got %011o expected %011o\n",what,got,expected); }
}

// *******************************************************************************************
//
//                              Making microinstructions (processor.md)
//
// *******************************************************************************************

#define A_DEST(a)       ((1u << 11) | (a))                                          // The 12-bit destination field
#define M_DEST(f,m)     (((f) << 5) | (m))
#define FSRC(n)         (0x20 | (n))                                                // A functional M source

static uint64_t Alu(uint32_t dest,uint32_t op,uint32_t carry,uint32_t m,uint32_t a,uint32_t obus,uint32_t q) {
    return ((uint64_t)a << 32) | ((uint64_t)m << 26) | ((uint64_t)dest << 14) | (obus << 12) | (op << 3) | (carry << 2) | q;
}
static uint64_t Byte(uint32_t dest,uint32_t mr,uint32_t sr,uint32_t length,uint32_t rotate,uint32_t m,uint32_t a) {
    return (3ull << 43) | ((uint64_t)a << 32) | ((uint64_t)m << 26) | ((uint64_t)dest << 14) |
           (mr << 13) | (sr << 12) | ((length - 1) << 5) | rotate;
}
static uint64_t Jump(uint32_t target,uint32_t r,uint32_t p,uint32_t n,uint32_t invert,uint32_t condition,uint32_t m,uint32_t a) {
    return (1ull << 43) | ((uint64_t)a << 32) | ((uint64_t)m << 26) | ((uint64_t)target << 12) |
           (r << 9) | (p << 8) | (n << 7) | (invert << 6) | (1 << 5) | condition;
}
static uint64_t Dispatch(uint32_t daddr,uint32_t length,uint32_t rotate,uint32_t m) {
    return (2ull << 43) | ((uint64_t)m << 26) | ((uint64_t)daddr << 12) | (length << 5) | rotate;
}
#define SETM_TO(m,src)  Alu(M_DEST(0,m),3,0,src,0,1,0)
#define HALT            (1ull << 10)                                                // HALT-CONS
#define ADD             031
#define SUB             026
#define ALWAYS          7

static uint32_t origin;

static void Program(uint32_t start,const uint64_t *code,int count) {
    memset(ucpu.m,0,sizeof(ucpu.m));memset(ucpu.a,0,sizeof(ucpu.a));
    UCPUShowProm(false);
    for (int i = 0;i < count;i++) UCPUWriteCode(start + i,code[i]);
    origin = start;
}

static void Run(uint32_t start) {
    UCPUReset();
    UCPUShowProm(false);
    UCPUStart(start);
    UCPURun(10000);
    if (!ucpu.isHalted) { failures++;printf("FAIL : did not halt\n"); }
}

static void SetM(uint32_t m,uint32_t v) { ucpu.m[m] = v;ucpu.a[m] = v; }

// *******************************************************************************************
//
//                                  Hand-made microprograms
//
// *******************************************************************************************

static void TestAlu(void) {
    static const struct { uint32_t op,carry,m,a,result; } t[] = {
        { 031,0,5,7,12 },{ 031,1,5,7,13 },{ 026,1,5,7,0xFFFFFFFE },{ 026,0,5,7,0xFFFFFFFD },
        { 034,1,5,7,6 },{ 037,0,5,7,10 },{ 023,0,5,7,4 },{ 001,0,0xF0F0,0xFF00,0xF000 },
        { 006,0,0xF0F0,0xFF00,0x0FF0 },{ 007,0,0xF0F0,0xFF00,0xFFF0 },{ 017,0,0,0,0xFFFFFFFF },
        { 014,0,0xF0F0,0,~0xF0F0u },{ 000,1,9,9,0 },{ 020,1,9,9,0 }
    };
    for (unsigned i = 0;i < sizeof(t)/sizeof(t[0]);i++) {
        uint64_t code[] = { Alu(M_DEST(0,3),t[i].op,t[i].carry,1,2,1,0),HALT,0 };
        Program(01000,code,3);SetM(1,t[i].m);SetM(2,t[i].a);Run(01000);
        char what[32];sprintf(what,"ALU %o carry %d",t[i].op,t[i].carry);
        Check(what,ucpu.m[3],t[i].result);
        Check("M write also writes A",ucpu.a[3],t[i].result);
    }
    uint64_t shifts[] = { Alu(M_DEST(0,3),3,0,1,0,2,0),Alu(M_DEST(0,4),3,0,1,0,3,0),Alu(A_DEST(0123),3,0,1,0,1,3),HALT,0 };
    Program(01000,shifts,5);SetM(1,0x80000003);Run(01000);
    Check("Output shift right keeps the sign",ucpu.m[3],0xC0000001);
    Check("Output shift left (Q<31> = 0)",ucpu.m[4],0x00000006);
    Check("A destination",ucpu.a[0123],0x80000003);
    Check("Load Q",ucpu.f[UCF_Q],0x80000003);
    uint64_t overflow[] = { Alu(M_DEST(0,3),031,0,1,2,2,0),HALT,0 };                // (0x7FFFFFFF + 1) >> 1 : true sign
    Program(01000,overflow,3);SetM(1,0x7FFFFFFF);SetM(2,1);Run(01000);
    Check("Shift right after overflow has the true sign",ucpu.m[3],0x40000000);
}

static void TestByte(void) {
    uint64_t code[] = {
        Byte(M_DEST(0,3),0,1,8,32-4,1,0),                                           // LDB (BYTE-FIELD 8 4)
        Byte(M_DEST(0,4),1,1,8,8,5,2),                                              // DPB (BYTE-FIELD 8 8) of M5 into A2
        Byte(M_DEST(0,6),1,0,4,4,1,2),                                              // Selective deposit bits 4-7
        Byte(M_DEST(0,7),1,1,8,28,5,2),                                             // Overflows the word : the A source
        HALT,0 };
    Program(01000,code,6);SetM(1,0x12345678);SetM(2,0xFFFFFFFF);SetM(5,0xAB);Run(01000);
    Check("LDB",ucpu.m[3],0x67);
    Check("DPB",ucpu.m[4],0xFFFFABFF);
    Check("Selective deposit",ucpu.m[6],0xFFFFFF7F);
    Check("Byte past the top : zero mask, the A source",ucpu.m[7],0xFFFFFFFF);
}

static void TestJump(void) {
    uint64_t code[] = {
        Jump(01004,0,0,0,0,ALWAYS,0,0),                                             // 1000 JUMP-XCT-NEXT 1004
        SETM_TO(3,1),                                                               // 1001 executed
        SETM_TO(4,1),                                                               // 1002 not
        HALT,                                                                       // 1003
        Jump(01010,0,0,1,0,ALWAYS,0,0),                                             // 1004 JUMP 1010 (N)
        SETM_TO(5,1),                                                               // 1005 not executed
        HALT,0,                                                                     // 1006
        Jump(01014,0,0,1,0,1,6,7),                                                  // 1010 JUMP-LESS M6 A7 : -1 < 1 signed
        HALT,0,0,                                                                   // 1011
        Jump(01020,0,0,1,0,1,7,6),                                                  // 1014 JUMP-LESS M7 A6 : not taken
        SETM_TO(10,1),                                                              // 1015 so this is executed
        Jump(01020,0,0,1,1,3,6,6),                                                  // 1016 JUMP-NOT-EQUAL M6 A6 : not
        Jump(01024,0,0,1,0,3,6,6),                                                  // 1017 JUMP-EQUAL : taken
        HALT,0,0,0,                                                                 // 1020
        HALT,0 };                                                                   // 1024
    Program(01000,code,sizeof(code)/sizeof(code[0]));SetM(1,077);SetM(6,0xFFFFFFFF);SetM(7,1);Run(01000);
    Check("XCT-NEXT executes the next",ucpu.m[3],077);
    Check("but not the one after",ucpu.m[4],0);
    Check("N : the next is not executed",ucpu.m[5],0);
    Check("Signed compare, and not taken",ucpu.m[10],077);
    Check("Ended at 1024",ucpu.haltAddress,01024);
    uint64_t bit[] = {                                                              // Bit tests : rotate, test bit 0
        (1ull << 43) | (1ull << 26) | (01004ull << 12) | (1 << 7) | 28,             // 1000 JUMP-IF-BIT-SET M1 bit 4
        HALT,0,0,
        (1ull << 43) | (1ull << 26) | (01010ull << 12) | (1 << 7) | (1 << 6) | 27,  // 1004 JUMP-IF-BIT-CLEAR bit 5
        HALT,0,0,
        HALT,0 };
    Program(01000,bit,10);SetM(1,0x10);Run(01000);
    Check("Bit tests",ucpu.haltAddress,01010);
}

static void TestCall(void) {
    uint64_t code[] = {
        Jump(01010,0,1,1,0,ALWAYS,0,0),                                             // 1000 CALL 1010 (N : returns to 1001)
        SETM_TO(3,1),                                                               // 1001
        Jump(01014,0,1,0,0,ALWAYS,0,0),                                             // 1002 CALL-XCT-NEXT 1014 (returns to 1004)
        SETM_TO(4,1),                                                               // 1003 executed
        HALT,0,0,0,                                                                 // 1004
        Alu(M_DEST(0,5),3,0,1,0,1,0) | (1ull << 42),                                // 1010 POPJ-AFTER-NEXT
        SETM_TO(6,1),                                                               // 1011 executed
        SETM_TO(7,1),                                                               // 1012 not
        0,
        Jump(0,1,0,1,0,ALWAYS,0,0),                                                 // 1014 POPJ
        0,0,0 };
    Program(01000,code,sizeof(code)/sizeof(code[0]));SetM(1,042);Run(01000);
    Check("Call and POPJ-AFTER-NEXT",ucpu.m[5],042);
    Check("The POPJ's next executed",ucpu.m[6],042);
    Check("but not the one after",ucpu.m[7],0);
    Check("Back after the call",ucpu.m[3],042);
    Check("CALL-XCT-NEXT",ucpu.m[4],042);
    Check("SPC balanced",ucpu.spcPointer,0);
}

static void TestDispatch(void) {
    uint64_t code[] = {
        Dispatch(0100,2,32-4,1),                                                    // 1000 dispatch on bits 5-4 of M1
        HALT,0,0,                                                                   // 1001 (the "fall through")
        HALT,0,0,0,                                                                 // 1004
        HALT,0,0,0,                                                                 // 1010
        Jump(0,1,0,1,0,ALWAYS,0,0),0,0,0 };                                         // 1014 POPJ
    for (uint32_t v = 0;v < 4;v++) {
        Program(01000,code,sizeof(code)/sizeof(code[0]));
        ucpu.dmem[0100] = 01004 | (1 << 14);                                        // JUMP 1004 (N)
        ucpu.dmem[0101] = 01010;                                                    // JUMP-XCT-NEXT 1010
        ucpu.dmem[0102] = 01014 | (1 << 15) | (1 << 14);                            // CALL 1014 (N) : returns to 1001
        ucpu.dmem[0103] = (1 << 16) | (1 << 15);                                    // Fall through
        SetM(1,v << 4);Run(01000);
        uint32_t expect[4] = { 01004,01001,01001,01001 };     // (1 : the XCT-NEXT halts in 1001)
        char what[32];sprintf(what,"Dispatch %d",v);
        Check(what,ucpu.haltAddress,expect[v]);
    }
}

static void TestFunctional(void) {
    uint64_t code[] = {
        Alu(M_DEST(014,0),3,0,1,0,1,0),                                             // PDL-BUFFER-POINTER <- M1 (100)
        Alu(M_DEST(011,0),3,0,2,0,1,0),                                             // push M2
        Alu(M_DEST(011,0),3,0,3,0,1,0),                                             // push M3
        Alu(M_DEST(0,4),3,0,FSRC(024),0,1,0),                                       // M4 <- pop
        Alu(M_DEST(0,5),3,0,FSRC(025),0,1,0),                                       // M5 <- top
        Alu(M_DEST(0,6),3,0,FSRC(2),0,1,0),                                         // M6 <- the pointer
        Alu(M_DEST(015,0),3,0,2,0,1,0),                                             // SPC push M2
        Alu(M_DEST(0,7),3,0,FSRC(014),0,1,0),                                       // M7 <- SPC and pop
        Alu(M_DEST(016,0),3,0,010,0,1,0),                                           // OA low <- M10 (into the next)
        Alu(M_DEST(0,0),3,0,1,0,1,0),                                               // becomes ((M11) SETM M1)
        Alu(M_DEST(020,0),3,0,1,0,1,0),                                             // VMA <- M1
        Alu(M_DEST(0,12),3,0,FSRC(010),0,1,0),                                      // M12 <- VMA
        HALT,0 };
    Program(01000,code,sizeof(code)/sizeof(code[0]));
    SetM(1,0100);SetM(2,0x2222);SetM(3,0x3333);SetM(010,11 << 14);Run(01000);
    Check("PDL pop",ucpu.m[4],0x3333);
    Check("PDL top after pop",ucpu.m[5],0x2222);
    Check("PDL pointer",ucpu.m[6],0101);
    Check("SPC push and pop",ucpu.m[7],(1u << 24) | 0x2222);
    Check("OA register",ucpu.m[11],0100);
    Check("VMA",ucpu.m[12],0100);
}

// *******************************************************************************************
//
//      Where the memo contradicts itself, or is wrong : the schematics (cadr.v, made from them),
//      the assembler's names (cadsym.lisp) and what UCADR needs settle it. See processor.md.
//
// *******************************************************************************************

static uint32_t _DispatchOnce(uint64_t dispatch,uint32_t entry) {                   // One dispatch, and what it pushed
    uint64_t code[] = { dispatch,HALT,0,0, HALT,0 };
    Program(01000,code,6);
    for (int i = 0;i < 4;i++) ucpu.dmem[0100+i] = entry;
    Run(01000);
    return ucpu.spc[ucpu.spcPointer];
}

static void TestPushOwn(void) {
    const uint32_t call = 01004 | (1 << 15),n = 1 << 14;
    const uint64_t own = 1ull << 25;
    Check("CALL pushes PC+2",_DispatchOnce(Dispatch(0100,0,0,0),call),01002);
    Check("CALL with N pushes PC+1",_DispatchOnce(Dispatch(0100,0,0,0),call | n),01001);
    Check("PUSH-OWN-ADDRESS with N pushes PC",_DispatchOnce(Dispatch(0100,0,0,0) | own,call | n),01000);
    Check("PUSH-OWN-ADDRESS without N does nothing",_DispatchOnce(Dispatch(0100,0,0,0) | own,call),01002);
}

static void TestRetry(void) {                                                       // As the transporter : fix it, and dispatch again
    uint64_t code[] = {
        Dispatch(0100,1,0,1) | (1ull << 25),                                        // 1000 on bit 0 of M1
        SETM_TO(5,2),                                                               // 1001 where it would go if it weren't done again
        SETM_TO(3,2),                                                               // 1002 where it goes the second time
        HALT,
        Alu(M_DEST(0,1),0,0,0,0,1,0) | (1ull << 42),                                // 1004 M1 <- 0, and return
        SETM_TO(4,2),0,0 };
    Program(01000,code,8);SetM(1,1);SetM(2,077);
    ucpu.dmem[0100] = 01002 | (1 << 14);ucpu.dmem[0101] = 01004 | (1 << 15) | (1 << 14);
    Run(01000);
    Check("The trap routine ran",ucpu.m[4],077);
    Check("The dispatch was done again",ucpu.m[3],077);
    Check("and nothing after it",ucpu.m[5],0);
    Check("SPC balanced after it",ucpu.spcPointer,0);
}

static void TestFallThrough(void) {
    uint64_t code[] = { Dispatch(0100,0,0,0),SETM_TO(3,1),SETM_TO(4,1),HALT,0,0 };
    for (uint32_t n = 0;n < 2;n++) {
        Program(01000,code,6);SetM(1,077);
        ucpu.dmem[0100] = (1 << 16) | (1 << 15) | (n << 14);
        Run(01000);
        Check(n ? "Fall through with N skips one" : "Fall through",ucpu.m[3],n ? 0 : 077);
        Check("and goes on",ucpu.m[4],077);
    }
}

static void TestMapDispatch(void) {
    static const struct { uint32_t select,bit; } t[] = { { 1,18 },{ 2,19 },{ 3,18 },{ 3,19 } };
    for (int i = 0;i < 4;i++) for (int set = 0;set < 2;set++) {
        uint64_t code[] = { Alu(M_DEST(030,0),3,0,1,0,1,0),Dispatch(0100,0,0,0) | (t[i].select << 8),HALT,0, HALT,0 };
        Program(01000,code,6);SetM(1,0x2300);
        ucpu.l1map[1] = 5;ucpu.l2map[(5 << 5) | 3] = set ? (1u << t[i].bit) : ~(3u << 18) & 0xFFFFFF;
        ucpu.dmem[0100] = 01002 | (1 << 14);ucpu.dmem[0101] = 01004 | (1 << 14);
        Run(01000);
        char what[40];sprintf(what,"Dispatch on map bit %u, %d",t[i].bit,set);
        Check(what,ucpu.haltAddress,set ? 01004 : 01002);
    }
}

static void TestStream(void) {                                                      // The LC chooses the halfword or byte
    const uint64_t misc3 = 3ull << 10;
    static const uint32_t word = 0x44332211;
    static const uint8_t order[] = { 0,3,2,1 };                                     // (Bytes, as the gates have it. UCADR has no use for them.)
    for (uint32_t byteMode = 0;byteMode < 2;byteMode++) for (uint32_t unit = 0;unit < (byteMode ? 4 : 2);unit++) {
        const uint32_t bits = byteMode ? 8 : 16;
        uint64_t code[] = { Alu(M_DEST(2,0),3,0,2,0,1,0),Alu(M_DEST(1,0),3,0,1,0,1,0),
                            Byte(M_DEST(0,3),0,1,bits,0,4,030) | misc3,Alu(M_DEST(0,5),3,0,FSRC(013),0,1,0),HALT,0 };
        const uint32_t next = 0x100 + (unit + 1) * bits / 8;                        // (It has the address of the next one.)
        Program(01000,code,6);SetM(1,next);SetM(2,byteMode << 29);SetM(4,word);Run(01000);
        char what[40];sprintf(what,"%s %u of the word",byteMode ? "Byte" : "Halfword",unit);
        Check(what,ucpu.m[3],(word >> ((byteMode ? order[unit] : unit) * bits)) & ((1u << bits) - 1));
    }
    uint64_t odd[] = { Alu(M_DEST(2,0),0,0,0,0,1,0),Alu(M_DEST(1,0),3,0,1,0,1,0),Alu(M_DEST(0,5),3,0,FSRC(013),0,1,0),HALT,0 };
    Program(01000,odd,5);SetM(1,0x103);Run(01000);
    Check("LC bit 0 reads as 0 in halfword mode",ucpu.m[5] & 0x3FFFFFF,0x102);
}

static void TestMainLoop(void) {                                                    // As QMLP : a return to it fetches, or skips two
    uint64_t code[] = {
        Alu(M_DEST(2,0),0,0,0,0,1,0),Alu(M_DEST(1,0),3,0,1,0,1,0),                  // 1000 halfword mode ; LC <- M1
        Alu(M_DEST(015,0),3,0,2,0,1,0),Jump(0,1,0,1,0,ALWAYS,0,0),                  // 1002 push the main loop ; return to it
        Alu(M_DEST(0,6),3,0,FSRC(012),0,1,0),SETM_TO(7,1),                          // 1004 only after a fetch
        Byte(M_DEST(0,10),0,1,16,0,6,030) | (3ull << 10),                             // 1006 the halfword
        Alu(M_DEST(0,11),3,0,11,0,1,0),
        Jump(01014,0,0,1,0,3,12,13),                                                // 1010 the second time, stop
        SETM_TO(12,13),SETM_TO(8,10),
        Jump(01002,0,0,1,0,ALWAYS,0,0),                                             // 1013
        HALT,0 };
    Program(01000,code,14);SetM(1,0x40);SetM(2,01004 | (1 << 14));SetM(13,1);
    ucpu.l1map[0] = 0;ucpu.l2map[0] = 3u << 22;MCHGetMemory()[0x10] = 0xBBBBAAAA;
    Run(01000);
    Check("The first halfword",ucpu.m[8],0xAAAA);
    Check("The second, without a fetch",ucpu.m[10],0xBBBB);
    Check("The LC after two",ucpu.lc,0x44);
}

static void TestDelaySlot(void) {                                                   // The one after a return to it sees things as they were
    uint64_t code[] = {
        Alu(M_DEST(2,0),0,0,0,0,1,0),Alu(M_DEST(1,0),3,0,1,0,1,0),                  // 1000 halfword mode ; LC <- M1
        Alu(M_DEST(020,0),3,0,3,0,1,0),Alu(M_DEST(015,0),3,0,2,0,1,0),              // 1002 VMA <- M3 ; push the main loop
        Jump(0,1,0,0,0,ALWAYS,0,0),                                                 // 1004 return to it
        Alu(M_DEST(0,6),3,0,FSRC(010),0,1,0),                                       // 1005 M6 <- VMA, before the stream goes on
        HALT,0,
        Alu(M_DEST(0,7),3,0,FSRC(010),0,1,0),                                       // 1010 M7 <- VMA, after it has
        HALT,0 };
    Program(01000,code,sizeof(code)/sizeof(code[0]));
    SetM(1,0x200);SetM(2,(1 << 14) | 01010);SetM(3,0123);Run(01000);
    Check("After a return, the next sees the old VMA",ucpu.m[6],0123);
    Check("and the one after it, the stream's",ucpu.m[7],0x80);
    UCPUReset();UCPUShowProm(false);UCPUStart(01000);ucpu.m[7] = 0;                 // The debugger does them one at a time
    for (int i = 0;i < 6;i++) UCPURun(1);                                           // (The first is lost, as at the start)
    Check("One at a time : it is the next",UCPUAddress(ucpu.ir),01005);
    for (int i = 0;i < 3;i++) UCPURun(1);
    Check("and the old VMA",ucpu.m[6],0123);
    Check("and the new",ucpu.m[7],0x80);
}

static void TestFaults(void) {
    uint64_t code[] = { Alu(M_DEST(020,0),3,0,1,0,1,0),Alu(M_DEST(032,0),3,0,2,0,1,0),   // VMA <- M1 ; MD <- M2, start write
                        Jump(01004,0,0,1,0,4,0,0),HALT,Alu(M_DEST(0,3),3,0,FSRC(011),0,1,0),HALT,0 };
    for (uint32_t access = 0;access < 4;access++) {
        Program(01000,code,7);SetM(1,0x55);SetM(2,0x1234);
        ucpu.l1map[0] = 0;ucpu.l2map[0] = access << 22;MCHGetMemory()[0x55] = 0;
        Run(01000);
        char what[40];sprintf(what,"Write with permissions %u",access);
        Check(what,MCHGetMemory()[0x55],access == 3 ? 0x1234 : 0);
        Check("Its fault bits",ucpu.m[3] >> 30,access == 3 ? 0 : access == 2 ? 2 : 1);
    }
}

// *******************************************************************************************
//
//                          The microcode's multiply and divide (uc-arith.lisp)
//
// *******************************************************************************************

#define MPY     012663
#define DIV     012726
#define M_1     022
#define M_2     023
#define RETURN  037777

static uint8_t *ReadFile(const char *name,uint32_t *size) {
    FILE *f = fopen(name,"rb");
    if (f == NULL) return NULL;
    fseek(f,0,SEEK_END);*size = ftell(f);fseek(f,0,SEEK_SET);
    uint8_t *data = malloc(*size);
    if (fread(data,1,*size,f) != *size) { free(data);data = NULL; }
    fclose(f);
    return data;
}

static void Call(uint32_t address) {                                                // Call a microcode routine, to RETURN
    UCPUReset();UCPUShowProm(false);
    ucpu.spcPointer = 1;ucpu.spc[1] = RETURN;
    UCPUStart(address);
    UCPURun(1000);
    if (ucpu.isHalted && ucpu.haltAddress == RETURN) return;
    failures++;printf("FAIL : routine %o did not return\n",address);
}

static uint32_t seed = 12345;
static uint32_t Random(void) {
    seed = seed * 1103515245 + 12345;
    uint32_t r = seed >> 8;
    seed = seed * 1103515245 + 12345;
    return r ^ (seed << 16);
}

static void TestArithmetic(const char *mcr) {
    uint32_t size;
    uint8_t *data = ReadFile(mcr,&size);
    if (data == NULL || !UCPULoadMCR(data,size,false)) { failures++;printf("FAIL : cannot load %s\n",mcr);return; }
    free(data);
    int bad = 0;
    UCPUShowProm(false);UCPUWriteCode(RETURN,HALT);
    for (int i = 0;i < 4000;i++) {
        int32_t x = (int32_t)Random(),y = (int32_t)Random();
        if (i & 1) { x >>= (i >> 1) % 31;y >>= (i >> 3) % 31; }                    // Small numbers as well
        ucpu.m[M_1] = ucpu.a[M_1] = (uint32_t)x;ucpu.f[UCF_Q] = (uint32_t)y;
        Call(MPY);
        int64_t p = (int64_t)x * (int64_t)y;
        if (ucpu.f[UCF_Q] != (uint32_t)p || ucpu.m[M_2] != (uint32_t)(p >> 32)) {
            if (bad++ < 5) printf("FAIL MPY %d * %d : got %08x:%08x expected %016llx\n",x,y,ucpu.m[M_2],ucpu.f[UCF_Q],(long long)p);
        }
        if (y == 0 || (x == INT32_MIN && y == -1)) continue;
        ucpu.m[M_1] = ucpu.a[M_1] = (uint32_t)x;ucpu.m[M_2] = ucpu.a[M_2] = (uint32_t)y;
        Call(DIV);
        if (ucpu.f[UCF_Q] != (uint32_t)(x / y) || ucpu.m[M_1] != (uint32_t)(x % y)) {
            if (bad++ < 10) printf("FAIL DIV %d / %d : got %d rem %d expected %d rem %d\n",x,y,(int32_t)ucpu.f[UCF_Q],(int32_t)ucpu.m[M_1],x/y,x%y);
        }
    }
    checks++;if (bad) failures++;
    printf("Microcode MPY and DIV : 4000 pairs, %d wrong\n",bad);
}

// *******************************************************************************************
//
//                              The PROM, as far as the disk
//
// *******************************************************************************************

#define PROM_LENGTH     (505079)                                                    // Instructions, as the first core took

static uint32_t Physical(void) {                                                    // Where the VMA is
    const uint32_t va = ucpu.f[UCF_VMA] & 0xFFFFFF;
    const uint32_t entry = ucpu.l2map[(ucpu.l1map[va >> 13] << 5) | ((va >> 8) & 0x1F)];
    return ((entry & 0x3FFF) << 8) | (va & 0xFF);
}

static void TestProm(const char *mcr) {
    uint32_t size;
    uint8_t *data = ReadFile(mcr,&size);
    if (data == NULL || !UCPULoadMCR(data,size,true)) { failures++;printf("FAIL : cannot load %s\n",mcr);return; }
    free(data);
    for (int i = 0;i < UC_IMEM_SIZE;i++) UCPUWriteCode(i,0);
    MCHReset(true);
    const uint64_t from = ucpu.cycles;
    uint32_t address = 0;
    while (ucpu.cycles - from < 20000000 && !ucpu.isHalted && (address < MCH_DISK || address >= MCH_UNIBUS)) { UCPURun(1);address = Physical(); }
    printf("PROM : %u instructions, at %o, halted %d, first disk access at %08o\n",(unsigned)(ucpu.cycles - from),UCPUAddress(ucpu.ir),ucpu.isHalted,address);
    checks++;
    if (address < MCH_DISK || address >= MCH_UNIBUS || ucpu.cycles - from != PROM_LENGTH) { failures++;printf("FAIL : the PROM did not reach the disk when it should\n"); }
}

// *******************************************************************************************
//
//                                          Speed
//
// *******************************************************************************************

static void Speed(void) {
    uint64_t loop[] = {                                                             // A busy loop of typical instructions
        Alu(M_DEST(0,3),031,0,3,1,1,0),
        Byte(M_DEST(0,4),0,1,8,24,3,0),
        Alu(M_DEST(011,0),3,0,4,0,1,0),
        Alu(M_DEST(0,5),3,0,FSRC(024),0,1,0),
        Jump(01000,0,0,0,1,3,5,2),                                                  // JUMP-NOT-EQUAL-XCT-NEXT M5 A2 1000
        Alu(M_DEST(0,6),026,1,6,1,1,0),
        HALT,0 };
    Program(01000,loop,sizeof(loop)/sizeof(loop[0]));SetM(1,1);SetM(2,0xFFFFFFFF);
    UCPUReset();UCPUShowProm(false);UCPUStart(01000);
    clock_t c = clock();
    UCPURun(300000000);
    double s = (double)(clock() - c) / CLOCKS_PER_SEC;
    printf("Speed : %.1f million microinstructions a second\n",300.0 / s);
}

int main(int argc,char *argv[]) {
    if (!MCHInitialise(1024*1024)) { printf("No memory\n");return 1; }
    TestAlu();TestByte();TestJump();TestCall();TestDispatch();TestFunctional();
    TestPushOwn();TestRetry();TestFallThrough();TestMapDispatch();TestStream();TestMainLoop();TestDelaySlot();TestFaults();
    if (argc > 1) TestArithmetic(argv[1]);
    if (argc > 2) TestProm(argv[2]);
    Speed();
    printf("%d checks, %d failed\n",checks,failures);
    return failures ? 1 : 0;
}
