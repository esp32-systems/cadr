// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   CADR application. Stage 4 : the processor. Loads the microcode, runs the
//                  PROM as far as the disk, and the speed probe ; then serves control.py.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The microcode comes from ucadr.mcr on the storage if it is there (scripts/cadrdisk.py
//      extract MCR1 ucadr.mcr ; control.py put ucadr.mcr), else from the disk image's current
//      microcode band. The PROM from promh.mcr (sys/ubin/promh.mcr), if it is there.
//
// *******************************************************************************************

#include "cadr.h"

#define TV_WIDTH    (768)                                                           // The CADR screen (hardware.md)
#define TV_HEIGHT   (963)
#define TV_X        ((DSP_WIDTH - TV_WIDTH) / 2)                                    // 1:1, centred across, panned
#define TV_SHOWN    (TV_HEIGHT < DSP_HEIGHT ? TV_HEIGHT : DSP_HEIGHT)               // (stage 7).

static char *diskName = "disk-sys-100-0.img";                                       // -disk <file>
static uint32_t memoryWords = 1024*1024;                                            // -memory <words>
static int traceCount = 0;                                                          // -trace <n>

/**
 * @brief      Read the application's options (help.txt). None on the board.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *a = COMArgument(i),*next = (i + 1 < COMArgumentCount()) ? COMArgument(i + 1) : NULL;
        if (strcmp(a,"-disk") == 0 && next != NULL) { diskName = next;i++; }
        if (strcmp(a,"-memory") == 0 && next != NULL) { memoryWords = strtoul(next,NULL,0);i++; }
        if (strcmp(a,"-trace") == 0 && next != NULL) { traceCount = atoi(next);i++; }
    }
}

// *******************************************************************************************
//
//                                      Loading microcode
//
// *******************************************************************************************

/**
 * @brief      Read part of a file into new memory.
 *
 * @return     The data (free it), or NULL.
 */
static uint8_t *_ReadFile(char *name,uint32_t offset,uint32_t size,uint32_t *got) {
    int32_t h = FSOpen(name);
    if (h < 0) return NULL;
    uint8_t *data = NULL;
    uint32_t total = 0;
    if (FSSeek(h,offset) >= 0) {
        uint32_t chunk = (size != 0) ? size : 65536;                               // size 0 : the whole file, in chunks
        while (true) {                                                              // (never seek past the end : FatFS,
            uint8_t *more = realloc(data,total + chunk);                            // open for writing, would extend it)
            if (more == NULL) { free(data);data = NULL;break; }
            data = more;
            int32_t n = FSRead(h,data + total,chunk);
            if (n > 0) total += n;
            if (size != 0 || n < (int32_t)chunk) break;
        }
    }
    FSClose(h);
    if (data == NULL || total == 0) { free(data);return NULL; }
    *got = total;
    return data;
}

static uint32_t _Word(uint8_t *p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

/**
 * @brief      Load the microcode : ucadr.mcr, or the disk image's current microcode band
 *             (disk-format.md : the label in block 0).
 */
static bool _LoadMicrocode(void) {
    uint32_t size;
    uint8_t *data = _ReadFile("ucadr.mcr",0,0,&size);
    if (data != NULL) {
        bool ok = UCPULoadMCR(data,size,false);
        LOG("Microcode from ucadr.mcr : %u bytes, %s",(unsigned)size,ok ? "loaded" : "bad");
        free(data);
        return ok;
    }
    uint8_t *label = _ReadFile(diskName,0,1024,&size);
    if (label == NULL || memcmp(label,"LABL",4) != 0) { LOG("No microcode : no ucadr.mcr, no disk label");free(label);return false; }
    uint32_t current = _Word(label + 6*4),count = _Word(label + 0200*4),perEntry = _Word(label + 0201*4);
    bool ok = false;
    for (uint32_t i = 0;i < count && 0202 + (i + 1) * perEntry <= 256;i++) {
        uint8_t *e = label + (0202 + i * perEntry) * 4;
        if (_Word(e) != current) continue;
        uint32_t start = _Word(e + 4),length = _Word(e + 8);
        data = _ReadFile(diskName,start * 1024,length * 1024,&size);
        if (data != NULL) ok = UCPULoadMCR(data,size,false);
        LOG("Microcode from %s, band %.4s (block %u) : %s",diskName,e,(unsigned)start,ok ? "loaded" : "bad");
        free(data);
    }
    free(label);
    return ok;
}

// *******************************************************************************************
//
//                                      The PROM, and speed
//
// *******************************************************************************************

/**
 * @brief      Run the PROM (promh.mcr) until it reaches the disk registers (stage 4's check ;
 *             the disk comes in stage 6).
 */
static void _RunProm(void) {
    uint32_t size;
    uint8_t *data = _ReadFile("promh.mcr",0,0,&size);
    if (data == NULL) { LOG("No promh.mcr : the PROM is not run");return; }
    bool ok = UCPULoadMCR(data,size,true);
    free(data);
    if (!ok) { LOG("promh.mcr is not microcode");return; }
    UCPUReset();
    cadr.traceCount = traceCount;
    uint32_t n = 0;
    while (n < 20000000 && !cadr.halted && (BUSLastIO() < 017377774 || BUSLastIO() > 017377777)) { UCPUStep();n++; }
    LOG("PROM : %u microinstructions, PC %o, first disk access %o%s",(unsigned)n,(unsigned)cadr.irAddress,
                                                (unsigned)BUSLastIO(),cadr.halted ? ", halted" : "");
}

#define I_ALU(dest,op,m,a,q)    (((uint64_t)(a) << 32) | ((uint64_t)(m) << 26) | ((uint64_t)(dest) << 14) | (1 << 12) | ((op) << 3) | (q))
#define I_CALL(target)          ((1ull << 43) | ((uint64_t)(target) << 12) | (1 << 8) | (1 << 7) | (1 << 5) | 7)
#define I_JUMP(target)          ((1ull << 43) | ((uint64_t)(target) << 12) | (1 << 7) | (1 << 5) | 7)
#define I_LDB(dest,len,m,a)     ((3ull << 43) | ((uint64_t)(a) << 32) | ((uint64_t)(m) << 26) | ((uint64_t)(dest) << 14) | (1 << 12) | (((len) - 1) << 5))
#define I_DISPATCH(d,len,m)     ((2ull << 43) | ((uint64_t)(m) << 26) | ((uint64_t)(d) << 12) | ((len) << 5))
#define M_DEST(f,m)             (((f) << 5) | (m))
#define FSRC(n)                 (0x20 | (n))

/**
 * @brief      Run from an address for about two seconds.
 *
 * @return     Microinstructions a second.
 */
static double _Time(uint32_t start) {
    UCPUReset();cadr.promEnabled = false;
    cadr.pc = start;cadr.irNop = true;
    uint64_t t0 = COMClockMicroseconds(),c0 = cadr.cycles,t;
    do {
        UCPURun(1000000);
        t = COMClockMicroseconds() - t0;
    } while (t < 2000000 && !cadr.halted);
    return (double)(cadr.cycles - c0) / (double)t * 1e6;
}

/**
 * @brief      The speed probe (plan.md, stage 4) : the microcode's own multiply and divide
 *             (uc-arith.lisp, MPY 12663 and DIV 12726) called in a loop ; then a loop of
 *             common instructions with a main memory read (PSRAM on the board) and a
 *             dispatch.
 */
static void _SpeedProbe(void) {
    volatile uint32_t sink;                                                         // Calibration : a known loop (about
    uint32_t x = 1;                                                                 // 3 cycles an iteration : mul, add,
    uint64_t c0 = COMClockMicroseconds();                                           // branch)
    for (uint32_t i = 0;i < 100000000;i++) x = x * 1103515245u + 12345u;
    sink = x;(void)sink;
    LOG("Calibration : 100M multiply-adds in %u us",(unsigned)(COMClockMicroseconds() - c0));
    uint32_t base = 037740;                                                         // Past UCADR's code
    cadr.amem[01776] = 1234567;cadr.amem[01777] = 4321;                             // Arguments (A memory nobody uses here)
    uint64_t arith[] = {
        I_ALU(M_DEST(0,022),5,0,01776,0),                                           // ((M-1) SETA A-1776)
        I_ALU(M_DEST(0,0),5,0,01777,3),                                             // ((Q-R) SETA A-1777)
        I_CALL(012663),                                                             // (CALL MPY)
        I_ALU(M_DEST(0,022),5,0,01776,0),                                           // ((M-1) SETA A-1776)
        I_ALU(M_DEST(0,023),5,0,01777,0),                                           // ((M-2) SETA A-1777)
        I_CALL(012726),                                                             // (CALL DIV)
        I_JUMP(base) };
    for (int i = 0;i < 7;i++) cadr.imem[base + i] = arith[i];
    double s1 = _Time(base);

    for (int i = 0;i < 32;i++) cadr.l1map[i] = i;                                   // Virtual = physical, first 256K words
    for (int i = 0;i < 1024;i++) cadr.l2map[i] = (1u << 23) | (1u << 22) | i;
    cadr.amem[01775] = 4099;cadr.mmem[3] = 0;cadr.amem[3] = 0;cadr.amem[2] = 0;cadr.mmem[2] = 0;
    uint32_t loop = base + 010;
    uint64_t mixed[] = {
        I_ALU(M_DEST(0,3),031,3,01775,0),                                           // ((M-3) ADD M-3 A-1775)
        I_LDB(M_DEST(021,0),18,3,2),                                                // ((VMA-START-READ) LDB 18 bits of M-3)
        I_ALU(M_DEST(0,4),031,FSRC(012),4,0),                                       // ((M-4) ADD READ-MEMORY-DATA A-4)
        I_ALU(M_DEST(011,0),3,4,0,0),                                               // ((C-PDL-BUFFER-POINTER-PUSH) M-4)
        I_ALU(M_DEST(0,5),3,FSRC(024),0,0),                                         // ((M-5) C-PDL-BUFFER-POINTER-POP)
        I_DISPATCH(0,2,3) };                                                        // (DISPATCH (BYTE-FIELD 2 0) M-3)
    for (int i = 0;i < 6;i++) cadr.imem[loop + i] = mixed[i];
    for (int i = 0;i < 4;i++) cadr.dmem[i] = loop | (1 << 14);                      // JUMP loop (N)
    double s2 = _Time(loop);
    LOG("Speed : MPY/DIV loop %.2f, mixed loop %.2f million microinstructions a second (target 2)",s1 / 1e6,s2 / 1e6);
}

/**
 * @brief      Draw the CADR screen area (white) on a grey background.
 */
static void _DrawScreen(void) {
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0x404040);
    DSPFillRect(TV_X,0,TV_WIDTH,TV_SHOWN,0xFFFFFF);
    DSPFlush(0,DSP_HEIGHT);
}

/**
 * @brief      Stage 4.
 *
 * @return     0 (never returns on the board).
 */
int MAINPROGRAM(void) {
    _Options();
    DSPInitialise();
    STGInitialise();
    HIDInitialise();
    _DrawScreen();
    LOG("CADR : %s, free %u bytes",COMPlatformName(),(unsigned)COMGetFreeSystemMemory());
    if (!UCPUInitialise() || !BUSInitialise(memoryWords)) { LOG("Not enough memory");}
    else {
        LOG("Memory %u words",(unsigned)BUSMemorySize());
        _RunProm();
        if (_LoadMicrocode()) _SpeedProbe();
    }
    while (COMAppRunning()) {                                                       // Serve control.py
        COMUpdate();
        CTLUpdate();
        KBDGetKey();
        COMWait(5);
    }
    return 0;
}
