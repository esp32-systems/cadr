// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      comparetest.c
//      Purpose :   Tests the processor against the plain one in reference.c, which is simple
//                  enough to check against the documents by eye : both run the same random
//                  programs, and everything in them is compared after every few instructions.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      comparetest <millions> <seed> [<microcode> <PROM>]
//
//      A third of the instructions are UCADR's own, a third those with a few bits changed, and a third
//      anything at all. With no microcode they are all anything. The memory maps, dispatch memory
//      and data are random too, but so that most memory cycles work. With a PROM it is run as well.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reference.h"
#include "common_module.h"
#include "ucpu_module.h"

#define MEMORY      (65536)                                                         // Words. Each has its own
#ifndef ONE_BY_ONE
#define ONE_BY_ONE  (0)                                                             // 1 to find where it goes wrong
#endif
#define PROM_SWITCH (MEMORY + 1)                                                    // Writing here switches the PROM

static uint32_t memory[2][MEMORY];
static bool isInterrupt = false;
static uint32_t devices[2];                                                         // A sum of what each did to devices

void COMPrint(char *format,...) { }

static uint32_t _ReadFor(int who,uint32_t address) {
    if (address < MEMORY) return memory[who][address];
    devices[who] = devices[who] * 31 + address;
    return address * 0x9E3779B1u;
}

static bool _WriteFor(int who,uint32_t address,uint32_t data) {                     // Is it the PROM's switch ?
    if (address < MEMORY) { memory[who][address] = data;return false; }
    devices[who] = devices[who] * 31 + address + data;
    return (address & 0xFF) == (PROM_SWITCH & 0xFF);
}

uint32_t RBUSRead(uint32_t address) { return _ReadFor(1,address); }
void RBUSWrite(uint32_t address,uint32_t data) { if (_WriteFor(1,address,data)) ref.promEnabled = (data & 1) != 0; }
bool RBUSInterruptPending(void) { return isInterrupt; }

static inline void _Write(uint32_t address,uint32_t data) { if (_WriteFor(0,address,data)) ucpu.isPromWanted = (data & 1) != 0; }

#define UC_RUN          _RunProcessor
#define UC_START        _StartProcessor
#define UC_READ(a)      _ReadFor(0,a)
#define UC_WRITE(a,d)   _Write(a,d)
#define UC_INTERRUPT()  isInterrupt
#include "ucpu_execute.h"

static uint64_t state = 1;
static uint32_t Random(void) {                                                      // xorshift*
    state ^= state >> 12;state ^= state << 25;state ^= state >> 27;
    return (uint32_t)((state * 0x2545F4914F6CDD1Dull) >> 32);
}
static uint64_t Random48(void) { return (((uint64_t)Random() << 32) | Random()) & 0xFFFFFFFFFFFFull; }

static uint64_t real[UC_IMEM_SIZE];
static int realCount = 0;

static uint8_t *ReadFile(const char *name,uint32_t *size) {
    FILE *f = fopen(name,"rb");
    if (f == NULL) { printf("Can't read %s\n",name);exit(1); }
    uint8_t *data = malloc(1 << 20);
    *size = fread(data,1,1 << 20,f);fclose(f);
    return data;
}

// *******************************************************************************************
//
//                                      Random programs
//
// *******************************************************************************************

static uint64_t RandomInstruction(void) {
    uint64_t w = Random48();
    if (realCount != 0 && Random() % 3 != 0) {
        w = real[Random() % realCount];
        if (Random() & 1) for (int i = Random() % 3;i >= 0;i--) w ^= 1ull << (Random() % 45);
    }
    if (((w >> 10) & 3) == 1 && Random() % 16 != 0) w &= ~(3ull << 10);             // Few halts
    return w;
}

static uint32_t RandomValue(void) {
    const uint32_t r = Random();
    switch(r & 7) {
        case 0: return 0;
        case 1: return 0xFFFFFFFF;
        case 2: return 0x80000000u;
        case 3: return (r >> 8) & 0xFF;
    }
    return Random();
}

static void Restart(void) {
    const uint32_t start = Random() % UC_IMEM_SIZE;
    const bool prom = Random() % 4 == 0;
    UCPUReset();REFReset();
    UCPUShowProm(prom);ref.promEnabled = prom;
    UCPUStart(start);ref.pc = start;ref.irNop = true;
}

static void NewProgram(void) {
    UCPUShowProm(false);
    for (int i = 0;i < UC_PROM_SIZE;i++) ucpu.prom[i] = ref.prom[i] = RandomInstruction();
    for (int i = 0;i < UC_IMEM_SIZE;i++) { const uint64_t w = RandomInstruction();UCPUWriteCode(i,w);ref.imem[i] = w; }
    for (int i = 0;i < UC_AMEM_SIZE;i++) ucpu.a[i] = ref.amem[i] = RandomValue();
    for (int i = 0;i < UC_MMEM_SIZE;i++) ucpu.m[i] = ref.mmem[i] = ucpu.a[i];
    for (int i = 0;i < UC_PDL_SIZE;i++) ucpu.pdl[i] = ref.pdl[i] = RandomValue();
    for (int i = 0;i < UC_SPC_SIZE;i++) ucpu.spc[i] = ref.spc[i] = Random() & 0x7FFFF;
    for (int i = 0;i < UC_DMEM_SIZE;i++) ucpu.dmem[i] = ref.dmem[i] = Random() & 0x3FFFF;
    for (int i = 0;i < UC_L1MAP_SIZE;i++) ucpu.l1map[i] = ref.l1map[i] = Random() & 31;
    for (int i = 0;i < UC_L2MAP_SIZE;i++) {
        const uint32_t r = Random();
        ucpu.l2map[i] = ref.l2map[i] = (r & 0xFC0000) | ((r & 7) ? 3u << 22 : 0) | ((Random() % 32) ? r & 0xFF : r & 0x3FFF);
    }
    for (int i = 0;i < MEMORY;i++) memory[0][i] = memory[1][i] = Random();
    Restart();
}

// *******************************************************************************************
//
//                                          Comparing
//
// *******************************************************************************************

static const char *Difference(void) {
    #define SAME(what,x,y) { if ((x) != (y)) return what; }
    SAME("Q",ucpu.f[UCF_Q],ref.q);SAME("VMA",ucpu.f[UCF_VMA],ref.vma);SAME("MD",ucpu.f[UCF_MD],ref.md);
    SAME("LC",ucpu.lc,ref.lc);SAME("need fetch",ucpu.wrongWord != 0,ref.needFetch);
    SAME("PDL pointer",ucpu.f[UCF_PDLPOINTER],ref.pdlPointer);SAME("PDL index",ucpu.f[UCF_PDLINDEX],ref.pdlIndex);
    SAME("SPC pointer",ucpu.spcPointer,ref.spcPointer);SAME("dispatch constant",ucpu.f[UCF_CONSTANT],ref.dispatchConstant);
    SAME("interrupt control",ucpu.interruptControl,ref.interruptControl);SAME("faults",ucpu.faultBits,ref.faultBits);
    SAME("halted",ucpu.isHalted,ref.halted);SAME("PROM",ucpu.isPromOn,ref.promEnabled);SAME("devices",devices[0],devices[1]);
    if (!ucpu.isHalted) {
        if (ref.irNop) { SAME("nothing next",ucpu.ir,&ucpu.nothing); }
        else {
            SAME("next address",UCPUAddress(ucpu.ir),ref.irAddress);
            SAME("next instruction",UCPUGetWord(ucpu.ir),ref.ir | ref.oa);
        }
        SAME("PC",UCPUAddress(ucpu.pc),ref.pc & (UC_IMEM_SIZE-1));
    }
    #define SAME_ALL(what,x,y) if (memcmp(x,y,sizeof(x)) != 0) return what
    SAME_ALL("M memory",ucpu.m,ref.mmem);SAME_ALL("SPC",ucpu.spc,ref.spc);
    return NULL;
}

static const char *BigDifference(void) {                                            // These are too large to do every time
    SAME_ALL("A memory",ucpu.a,ref.amem);SAME_ALL("PDL",ucpu.pdl,ref.pdl);SAME_ALL("dispatch memory",ucpu.dmem,ref.dmem);
    SAME_ALL("level 1 map",ucpu.l1map,ref.l1map);SAME_ALL("level 2 map",ucpu.l2map,ref.l2map);
    if (memcmp(ucpu.words,ref.imem,UC_IMEM_SIZE * sizeof(uint64_t)) != 0) return "control memory";
    SAME_ALL("main memory",memory[0],memory[1]);
    return NULL;
}

static uint64_t Both(int count,uint32_t trail[8]) {                                 // Run both. How many ?
    const uint64_t from = ucpu.cycles;
    UCPURun(count);
    const uint64_t done = ucpu.cycles - from;
    for (uint64_t i = 0;i < done;i++) {
        memmove(trail,trail + 1,7 * sizeof(uint32_t));
        trail[7] = ref.irNop ? 0xFFFF : ref.irAddress;
        REFStep();
    }
    REFAdvance();                                                                   // (The quick one has done it, if the next can't tell.)
    return done;
}

static int Fail(const char *what,uint64_t done,const uint32_t trail[8]) {
    char text[160];
    printf("FAIL : %s is different, after %llu. The last few, and the next :\n",what,(unsigned long long)done);
    for (int i = 0;i < 8;i++) if (trail[i] == 0xFFFF) printf("        (skipped)\n");
        else printf("  %05o %s\n",trail[i],UCPUDisassemble(trail[i] < 1024 && ref.promEnabled ? ref.prom[trail[i] & 511] : ref.imem[trail[i]],text));
    printf("  next : %05o (%05o in the reference)\n",UCPUAddress(ucpu.ir),ref.irAddress);
    return 1;
}

int main(int argc,char *argv[]) {
    const uint64_t wanted = (argc > 1 ? strtoull(argv[1],NULL,0) : 10) * 1000000;
    uint32_t trail[8] = { 0 },size;
    const char *what = NULL;
    state = 88172645463325252ull * (2 * (argc > 2 ? strtoull(argv[2],NULL,0) : 0) + 1);
    if (!_StartProcessor() || !REFInitialise()) return 1;
    if (argc > 3) {
        uint8_t *data = ReadFile(argv[3],&size);
        UCPUShowProm(false);
        if (!UCPULoadMCR(data,size,false)) { printf("%s isn't microcode\n",argv[3]);return 1; }
        free(data);
        for (int i = 0;i < UC_IMEM_SIZE;i++) if (ucpu.words[i] != 0) real[realCount++] = ucpu.words[i];
    }
    uint64_t done = 0;
    uint32_t programs = 0,halts = 0;
    while (done < wanted) {
        NewProgram();programs++;
        for (int part = 0;part < 40;part++) {
            for (int i = 0;i < 250;i++) {
                isInterrupt = (Random() & 1) != 0;
                done += Both(ONE_BY_ONE ? 1 : 1 + ((Random() & 1) ? 0 : Random() % 30),trail);
                if ((what = Difference()) != NULL) return Fail(what,done,trail);
                if (ucpu.isHalted) { halts++;Restart(); }
            }
            if ((what = BigDifference()) != NULL) return Fail(what,done,trail);
            Restart();
        }
    }
    printf("%llu million of %u random programs the same, %u halts, %.1f%% done slowly\n",(unsigned long long)done / 1000000,programs,halts,
                                                                                100.0 * ucpu.slow / ucpu.cycles);
    return 0;
}
