// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_video.c
//      Purpose :   The CADR's picture, on the display.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The picture is 768 x 963, a bit for each dot, and the lowest bit is the one on the left. It is in the middle of a
//      display of 1024 x 1024, dot for dot. Smaller displays show as much of it as fits, from the top.
//
//      The display board says which pieces of its memory were written. Those lines are compared with what was last
//      drawn, and only the parts that aren't the same are drawn. On the board the other core does it, and the processor goes
//      on. (From Oberon's oberon_video.c.)
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "display_module.h"
#include "cadr_module.h"
#include "tv_module.h"

#define PART                (128)                                                   // Dots that are drawn together, as DSPRowOutput() likes it
#define PART_WORDS          (PART / 32)
#define PARTS               (TV_WIDTH / PART)
#define LEFT                ((DSP_WIDTH - TV_WIDTH) / 2)                            // It is at a PART, on a display of 1024 or 1280
#define TOP                 ((DSP_HEIGHT > TV_HEIGHT) ? (DSP_HEIGHT - TV_HEIGHT) / 2 : 0)
#define CHUNKS              (TV_WORDS / TV_CHUNK)

static uint32_t *drawn = NULL;                                                      // What was
static uint32_t nibbles[16][3];                                                     // Four dots, as 12 bytes
static int colours = COLOURS_REAL;
static volatile bool isWanted = false,redraw = true,hasWorker = false;

static const struct { uint32_t black,white; } inks[COLOURS] = { { 0x000000,0xFFFFFF },{ 0x20242C,0xF4F0E4 },{ 0x180C00,0xFFB000 },{ 0x001800,0x40FF60 } };

static void _MakeColours(void) {
    const bool isInverse = TVIsBlackOnWhite();
    const uint32_t zero = isInverse ? inks[colours].white : inks[colours].black,one = isInverse ? inks[colours].black : inks[colours].white;
    for (int n = 0;n < 16;n++) for (int i = 0;i < 12;i++) ((uint8_t *)nibbles[n])[i] = ((n >> (i / 3)) & 1 ? one : zero) >> (i % 3 * 8);
}

/**
 * @brief      What is different in a line, and keep it as it is now.
 *
 * @return     A bit for each PART.
 */
static uint32_t _Compare(int y) {
    const uint32_t *now = tvMemory + y * TV_LINE;
    uint32_t *was = drawn + y * TV_LINE,parts = 0;
    for (int i = 0;i < TV_LINE;i++) {
        const uint32_t d = now[i];
        if (d != was[i]) { was[i] = d;parts |= 1u << (i / PART_WORDS); }
    }
    return parts;
}

static void _DrawLine(int y,uint32_t parts) {
    const uint32_t *from = drawn + y * TV_LINE;
    const int first = __builtin_ctz(parts) * PART_WORDS,end = (32 - __builtin_clz(parts)) * PART_WORDS;
    const int x = (LEFT + first * 32) * DSP_BYTES_PER_PIXEL;
    uint8_t *row = DSPRowBuffer();
    uint32_t *p = (uint32_t *)(row + x);
    for (int i = first;i < end;i++) {
        uint32_t d = from[i];
        for (int n = 0;n < 8;n++,d >>= 4) { const uint32_t *four = nibbles[d & 15];*p++ = four[0];*p++ = four[1];*p++ = four[2]; }
    }
    DSPRowOutput(row,x,(end - first) * 32 * DSP_BYTES_PER_PIXEL,TOP + y,1);
}

static void _DrawAll(void) {
    static bool lastInverse = false;
    static uint8_t changed[CHUNKS];
    bool all = redraw;
    redraw = false;
    if (TVIsBlackOnWhite() != lastInverse) { lastInverse = !lastInverse;all = true; }
    if (all) {
        _MakeColours();
        for (int y = 0;y < DSP_HEIGHT;y++) { uint8_t *row = DSPRowBuffer();memset(row,0,DSP_STRIDE);DSPRowOutput(row,0,DSP_STRIDE,y,1); }
    }
    for (int i = 0;i < CHUNKS;i++)                                                  // Before the memory is looked at, so nothing is missed
        changed[i] = __atomic_load_n(&tvChanged[i],__ATOMIC_ACQUIRE) ? __atomic_exchange_n(&tvChanged[i],0,__ATOMIC_ACQ_REL) : 0;
    for (int y = 0;y < TV_HEIGHT && TOP + y < DSP_HEIGHT;y++) {
        const int from = y * TV_LINE / TV_CHUNK,to = (y * TV_LINE + TV_LINE - 1) / TV_CHUNK;
        uint32_t parts = (all || changed[from] || changed[to]) ? _Compare(y) : 0;
        if (all) parts = (1u << PARTS) - 1;
        if (parts != 0) _DrawLine(y,parts);
    }
}

static void _Work(void) {                                                           // The other core's, for this and the disk
    if (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) { _DrawAll();__atomic_store_n(&isWanted,false,__ATOMIC_RELEASE); }
    DSKWork();
}

bool VIDInitialise(void) {
    drawn = calloc(TV_HEIGHT * TV_LINE,sizeof(uint32_t));
    if (drawn == NULL) return false;
    hasWorker = COMStartWorker(_Work);
    #ifndef RUNTIME
    DSPSetWait(VIDFlush);
    #endif
    return true;
}
bool VIDHasWorker(void) { return hasWorker; }
void VIDWake(void) { COMWakeWorker(); }
bool VIDReady(void) { return !isWanted; }
void VIDFlush(void) { while (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) COMWait(1); }

void VIDFrame(void) {
    __atomic_store_n(&isWanted,true,__ATOMIC_RELEASE);
    if (hasWorker) COMWakeWorker(); else _Work();
}

void VIDRedraw(void) { redraw = true; }
int VIDGetColours(void) { return colours; }
void VIDSetColours(int which) { colours = which;redraw = true; }
void VIDToMachine(int *x,int *y) { *x -= LEFT;*y -= TOP; }

bool VIDPixel(int x,int y) {
    if (x < 0 || y < 0 || x >= TV_WIDTH || y >= TV_HEIGHT) return false;
    return ((tvMemory[y * TV_LINE + x / 32] >> (x & 31)) & 1) != 0;
}
