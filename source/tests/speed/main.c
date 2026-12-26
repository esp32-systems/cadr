// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   How fast is the processor ? It needs nothing on the storage.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It logs how many million microinstructions a second each loop does, for ever : a real CADR does 5.
//

#include "cadr.h"
#include "cadr_module.h"
#include "loops.h"

#define EACH_US         (1000000)
#define AT_ONCE         (100000)
#define SET_A(n,v)      { ucpu.a[n] = (v);if ((n) < UC_MMEM_SIZE) ucpu.m[(n) % UC_MMEM_SIZE] = (v); }
#define SET_DISPATCH(n,v)   ucpu.dmem[n] = (v)
#define SET_MAP1(n,v)   ucpu.l1map[n] = (v)
#define SET_MAP2(n,v)   ucpu.l2map[n] = (v)

int MAINPROGRAM(void) {
    DSPInitialise();
    if (!MCHInitialise(256 * 1024)) { LOG("Not enough memory");return 1; }
    UCPUShowProm(false);
    PUT_LOOPS(UCPUWriteCode,SET_DISPATCH,SET_MAP1,SET_MAP2,SET_A);
    for (int i = 0;COMAppRunning();i = (i + 1) % LOOP_COUNT) {
        UCPUStart(loops[i].start);
        const uint64_t from = COMClockMicroseconds(),before = ucpu.cycles;
        uint64_t taken;
        do { UCPURun(AT_ONCE);taken = COMClockMicroseconds() - from; } while (taken < EACH_US);
        LOG("%s : %u.%02u million a second",loops[i].name,(unsigned)((ucpu.cycles - before) / taken),
                                                (unsigned)((ucpu.cycles - before) * 100 / taken % 100));
        COMUpdate();
    }
    return 0;
}
