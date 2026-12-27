// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The CADR emulator. So far it is the processor, and its boot PROM : that
//                  tests itself, then waits for a disk.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -disk <file>        The disk, on the storage : .img. - is none
//          -memory <words>     Main memory : 2097152 if not given, and always a multiple of 16384
//          -turbo              The processor as fast as it will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -trace <n>          Log the first n microinstructions
//          -screenshot <file>  Save the display (a PPM file) when it closes
//          -dump <file>        Save main memory when it closes, low byte first
//          -type <text>        Type this when Lisp has started. \\n is Return
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -panel              Show the processor's registers, and not the CADR's screen
//

#include "cadr.h"
#include "cadr_module.h"
#include "control_module.h"
#include "network_module.h"
#include "roms_module.h"
#include "input.h"
#include "menu.h"
#include "panel.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>
#include <stdlib.h>

#define MACHINE         "cadr"
#define TYPE_AFTER      (600)                                                       // Frames. Lisp has started by then
#define FLAT_OUT_US     (14000)                                                     // Then see to everything else

static ROMFILE roms[] = {                                                           // See documents/roms.md
    { "promh.mcr",20480,false },
    { "ucadr.mcr",116736,true },
    { NULL }
};

static uint32_t memoryWords = MCH_USUAL_MEMORY;
static int speed = -1;
static uint32_t framesWanted = 0;
static int traceCount = 0;
static bool isPanel = false;
static const char *pictureFile = NULL,*dumpFile = NULL,*diskFile = NULL,*typeText = NULL;

static bool _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-panel") == 0) isPanel = true;
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (value == NULL) continue;
        if (strcmp(option,"-memory") == 0) memoryWords = strtoul(value,NULL,0);
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-trace") == 0) traceCount = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-disk") == 0) diskFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-date") == 0 && !DATSet(value)) { LOG("-date is now, none, or like 1986-12-27T14:00");return false; }
    }
    if (memoryWords != 0 && memoryWords % MCH_MEMORY_UNIT == 0 && memoryWords <= MCH_MOST_MEMORY) return true;
    LOG("-memory has to be a multiple of %d, and at most %d",MCH_MEMORY_UNIT,MCH_MOST_MEMORY);
    return false;
}

static void _Trace(void) {
    char text[160];
    for (int i = 0;i < traceCount && !ucpu.isHalted;i++) {
        COMPrint("%05o %s",(unsigned)UCPUAddress(ucpu.ir),UCPUDisassemble(UCPUGetWord(ucpu.ir),text));
        MCHRun(1);
    }
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    if (isPanel) PANDraw(); else { VIDRedraw();VIDFrame();VIDFlush(); }
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    const bool ok = fwrite(MCHGetMemory(),sizeof(uint32_t),MCHGetMemorySize(),f) == MCHGetMemorySize();
    return fclose(f) == 0 && ok;
}

/**
 * @brief      -type : \\n is Return.
 */
static void _Type(void) {
    char *text = strdup(typeText),*to = text;
    for (const char *p = typeText;*p != '\0';p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    *to = '\0';
    KEYType(text);
    free(text);
    typeText = NULL;
}

static void _Idle(void) { CTLUpdate();COMUpdate(); }                                // While there are no ROMs

static bool _LoadMicrocode(void) {
    CTLSetWaiting(true);
    const bool there = ROMLoad(MACHINE,roms,_Idle);
    CTLSetWaiting(false);
    if (!there) return false;
    if (!UCPULoadMCR(roms[0].data,roms[0].size,true)) { LOG("%s isn't microcode",roms[0].name);return false; }
    if (roms[1].data != NULL && !UCPULoadMCR(roms[1].data,roms[1].size,false)) LOG("%s isn't microcode",roms[1].name);
    ROMFree(roms);ROMFree(roms + 1);
    return true;
}

#ifdef CPU_DEBUGGER
static void _Info(int item,const char **name,char *value) {                         // The debugger's, for what isn't the processor
    int x = 0,y = 0;
    KEYGetPointer(&x,&y);
    switch (item) {
        case 0: *name = "CY";sprintf(value,"%u",(unsigned)MCHGetCyclesInFrame());break;
        case 1: *name = "FR";sprintf(value,"%u",(unsigned)MCHGetStatistics()->frames);break;
        case 2: *name = "X";sprintf(value,"%d",x);break;
        case 3: *name = "Y";sprintf(value,"%d",y);break;
        case 4: *name = "NO";sprintf(value,"%08o",(unsigned)MCHGetLastDevice());break;  // The last address with nothing there
    }
}
static void _DebuggerReset(void) { INPRestart(); }
static void _DebuggerIdle(void) { CTLUpdate();DSKUpdate(); }
#endif

int MAINPROGRAM(void) {
    if (!_Options()) return 1;
    if (!MCHInitialise(memoryWords)) { LOG("Not enough memory");return 1; }         // First, for 256K of internal RAM in one piece
    STGInitialise();
    DSPSetRefresh(50);DSPSetMode(1024,1024);
    DSPInitialise();
    if (!VIDInitialise()) { LOG("Not enough memory");return 1; }
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!_LoadMicrocode()) return 1;
    INPInitialise();
    #ifdef CPU_DEBUGGER
    static const DBGMACHINE debugged = { .peek = MCHPeek,.peekLisp = MCHPeekVirtual,.reset = _DebuggerReset,.info = _Info };
    DBGSetMachine(&debugged);
    DBGSetIdle(_DebuggerIdle);
    #endif
    SETLoad();
    for (int i = 0;i < COMArgumentCount();i++) if (strcmp(COMArgument(i),"-turbo") == 0) MCHSetTurbo(true);
    if (diskFile != NULL && !DSKInsert(strcmp(diskFile,"-") == 0 ? "" : diskFile)) LOG("%s can't be used as a disk",diskFile);
    INPRestart();
    if (speed >= 0) MCHSetSpeed(speed);
    LOG("CADR started, with %uK words",(unsigned)(MCHGetMemorySize() / 1024));
    _Trace();
    const MCHSTATISTICS *s = MCHGetStatistics();
    bool enough = false;
    while (!enough && COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        CTLUpdate();
        const char *start = CTLStartWanted();
        if (start != NULL && !INPStart(start)) LOG("%s can't be started",start);
        if (MENUpdate()) { DSKUpdate();COMUpdate();continue; }
        INPUpdate();
        while (!enough && MCHUpdate()) {
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (MCHGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (typeText != NULL && s->frames >= TYPE_AFTER) _Type();
        if (isPanel) PANUpdate();
        if (MCHIsPaused()) DSKUpdate();
        COMUpdate();
    }
    DSKFlush();
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
