// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      panel.c
//      Purpose :   What the processor is doing, on the display. It is here until the CADR's own
//                  display is.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "cadr.h"
#include "cadr_module.h"
#include "panel.h"
#include <stdarg.h>

#define COLUMNS         (100)
#define ROWS            (24)
#define SIZE            (2)                                                         // A pixel of the font is so many
#define CELL_WIDTH      (6 * SIZE)
#define CELL_HEIGHT     (12 * SIZE)
#define LEFT            ((DSP_WIDTH - COLUMNS * CELL_WIDTH) / 2)
#define TOP             ((DSP_HEIGHT - ROWS * CELL_HEIGHT) / 2)
#define COLOUR          (0xC0FFC0)
#define UPDATE_MS       (250)

static char shown[ROWS][COLUMNS];                                                   // Only what is different is drawn

static void _Line(int row,const char *format,...) __attribute__((format(printf,2,3)));

static void _Line(int row,const char *format,...) {
    char text[COLUMNS + 1];
    va_list a;
    va_start(a,format);
    const int length = vsnprintf(text,sizeof(text),format,a);
    va_end(a);
    bool isChanged = false;
    for (int x = 0;x < COLUMNS;x++) {
        const char c = (x < length) ? text[x] : ' ';
        if (shown[row][x] == c) continue;
        shown[row][x] = c;isChanged = true;
        const int left = LEFT + x * CELL_WIDTH,top = TOP + row * CELL_HEIGHT;
        DSPFillRect(left,top,CELL_WIDTH,CELL_HEIGHT,0);
        if (c <= ' ' || c > '~') continue;
        const uint8_t *shape = commonFont + (c - ' ') * 5;
        for (int i = 0;i < 5 * 8;i++) if (shape[i / 8] & (1 << (i % 8))) DSPFillRect(left + i / 8 * SIZE,top + i % 8 * SIZE,SIZE,SIZE,COLOUR);
    }
    if (isChanged) DSPFlush(TOP + row * CELL_HEIGHT,CELL_HEIGHT);
}

static const char *_State(void) {
    if (ucpu.isHalted) return "Halted";
    if (MCHIsPaused()) return "Paused";
    return (MCHGetLastDevice() >= MCH_DISK) ? "Waiting for the disk, which there isn't yet" : "Running";
}

void PANDraw(void) {
    char text[160];
    const MCHSTATISTICS *s = MCHGetStatistics();
    const uint32_t *f = ucpu.f;
    _Line(0,"MIT CADR : the processor");
    _Line(2,"%s",_State());
    _Line(3,"%llu microinstructions, %llu.%llu million a second if it never waited",(unsigned long long)s->cycles,
                (unsigned long long)(s->busy ? s->cycles / s->busy : 0),(unsigned long long)(s->busy ? s->cycles * 10 / s->busy % 10 : 0));
    _Line(5,"%05o  %s",(unsigned)UCPUAddress(ucpu.ir),UCPUDisassemble(UCPUGetWord(ucpu.ir),text));
    _Line(7,"q   %011o   vma %011o   md  %011o",(unsigned)f[UCF_Q],(unsigned)f[UCF_VMA],(unsigned)f[UCF_MD]);
    _Line(8,"lc  %011o   spc %011o   pdl %011o",(unsigned)ucpu.lc,(unsigned)ucpu.spcPointer,(unsigned)f[UCF_PDLPOINTER]);
    for (int i = 0;i < 8;i++) {
        const uint32_t *m = ucpu.m + i * 4;
        _Line(10 + i,"m%02o %011o   %011o   %011o   %011o",i * 4,(unsigned)m[0],(unsigned)m[1],(unsigned)m[2],(unsigned)m[3]);
    }
    _Line(19,"Memory %uK words. The last device used was at %08o",(unsigned)(MCHGetMemorySize() / 1024),(unsigned)MCHGetLastDevice());
}

void PANUpdate(void) {
    static uint32_t next = 0;
    if ((int32_t)(COMClock() - next) < 0) return;
    next = COMClock() + UPDATE_MS;
    PANDraw();
}
