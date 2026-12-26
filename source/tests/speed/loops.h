// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      loops.h
//      Purpose :   Microprograms to time the processor with.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Three loops of the instructions that UCADR has most of. They need no microcode, so they can be run
//      anywhere.
//

#pragma once

#include <stdint.h>

#define I_ALU(dest,op,m,a,q)    (((uint64_t)(a) << 32) | ((uint64_t)(m) << 26) | ((uint64_t)(dest) << 14) | (1 << 12) | ((op) << 3) | (q))
#define I_JUMP(target,n)        ((1ull << 43) | ((uint64_t)(target) << 12) | ((n) << 7) | (1 << 5) | 7)
#define I_CALL(target)          (I_JUMP(target,1) | (1 << 8))
#define I_UNLESS_EQUAL(t,m,a)   ((1ull << 43) | ((uint64_t)(a) << 32) | ((uint64_t)(m) << 26) | ((uint64_t)(t) << 12) | (1 << 7) | (1 << 6) | (1 << 5) | 3)
#define I_LDB(dest,len,rot,m,a) ((3ull << 43) | ((uint64_t)(a) << 32) | ((uint64_t)(m) << 26) | ((uint64_t)(dest) << 14) | (1 << 12) | (((len) - 1) << 5) | (rot))
#define I_DISPATCH(d,len,m)     ((2ull << 43) | ((uint64_t)(m) << 26) | ((uint64_t)(d) << 12) | ((len) << 5))
#define I_POPJ                  (1ull << 42)
#define TO(f,m)                 (((f) << 5) | (m))                                  // Destinations
#define FROM(n)                 (0x20 | (n))                                        // Functional sources

#define L_REGISTERS     (02000)                                                     // Where each is
#define L_MIXED         (02020)
#define L_MULTIPLY      (02040)
#define L_ROUTINE       (02060)

typedef struct { const char *name;uint32_t start;uint64_t code[10]; } LOOP;

static const LOOP loops[] = {
    { "Registers only",L_REGISTERS,{
        I_ALU(TO(0,3),031,3,2,0),                                                   // m3 = m3 + a2
        I_LDB(TO(0,4),8,24,3,0),                                                    // m4 = the top byte of m3
        I_ALU(TO(0,5),6,4,3,0),                                                     // m5 = m4 xor a3
        I_ALU(TO(0,6),3,5,0,0),                                                     // m6 = m5
        I_UNLESS_EQUAL(L_REGISTERS,6,1),                                            // Back, unless m6 = a1 (never)
        I_JUMP(L_REGISTERS,1) } },
    { "Memory, stacks, calls",L_MIXED,{
        I_ALU(TO(0,3),031,3,01775,0),                                               // m3 = m3 + a1775
        I_LDB(TO(021,0),18,0,3,2),                                                  // vma = 18 bits of it, and read
        I_ALU(TO(0,4),031,FROM(012),4,0),                                           // m4 = md + a4
        I_CALL(L_ROUTINE),
        I_ALU(TO(011,0),3,4,0,0),                                                   // Push m4
        I_ALU(TO(0,5),3,FROM(024),0,0),                                             // Pop m5
        I_DISPATCH(0,2,3) } },                                                      // On 2 bits of m3 : they all go back
    { "Multiplying",L_MULTIPLY,{
        I_ALU(TO(0,7),040,7,2,2) + (1 << 12),I_ALU(TO(0,7),040,7,2,2) + (1 << 12),
        I_ALU(TO(0,7),040,7,2,2) + (1 << 12),I_ALU(TO(0,7),040,7,2,2) + (1 << 12),
        I_JUMP(L_MULTIPLY,0),
        I_ALU(TO(0,7),040,7,2,2) + (1 << 12) } },
};
#define LOOP_COUNT      (3)

static const uint64_t routine[] = {
    I_ALU(TO(0,9),1,4,3,0) | I_POPJ,                                                // Return after the next
    I_ALU(TO(0,10),7,9,2,0) };

/**
 * @brief      Put them in control memory. MAP(n,l1,l2) sets both maps' entry n, and so on.
 */
#define PUT_LOOPS(CODE,DISPATCH,MAP1,MAP2,AM) { \
    for (int i = 0;i < LOOP_COUNT;i++) for (int j = 0;j < 10;j++) { CODE(loops[i].start + j,loops[i].code[j]); } \
    CODE(L_ROUTINE,routine[0]);CODE(L_ROUTINE + 1,routine[1]); \
    for (int i = 0;i < 4;i++) { DISPATCH(i,L_MIXED | (1 << 14)); } \
    for (int i = 0;i < 32;i++) { MAP1(i,i); }                                       /* Virtual is physical : 256K words */ \
    for (int i = 0;i < 1024;i++) { MAP2(i,(3u << 22) | i); } \
    for (int i = 0;i < 32;i++) { AM(i,0); } \
    AM(1,0xFFFFFFFFu);AM(2,0x12345677);AM(01775,4099); }
