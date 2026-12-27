// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trident.c
//      Purpose :   The CADR's disk controller, for Trident disks.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A transfer is a list of words in memory (CCWs), one for each page : where it goes, and whether there is
//      another. The blocks are one after another on the disk. All of it is done at once, when START is written,
//      so software never sees the controller busy. It only looks at that to know when it can go on.
//
//      The interrupt is for being idle, not for having finished : it is there for as long as the command
//      register has bit 11. The microcode writes a 0 to that when it has seen it.
//
//      There is one drive. Its heads are always in the right place, and it makes no errors, but for a block that is
//      past the end, memory that isn't there, and having no disk in. sys/doc/disk.text, in System 100, has the rest.
//

#include <string.h>
#include "trident_module.h"

#define COMMAND         (0)                                                         // The registers, when written
#define LIST            (1)
#define ADDRESS         (2)
#define START           (3)

#define IS_IDLE         (1u << 0)                                                   // STATUS
#define HAS_INTERRUPT   (1u << 3)
#define NO_UNIT         (1u << 5)
#define OFF_LINE        (1u << 9)
#define IS_ABORTED      (1u << 13)
#define PAST_END        (1u << 17)
#define NO_MEMORY       (1u << 20)
#define IN_LIST         (1u << 21)                                                  // It was when getting a CCW
#define IS_DIFFERENT    (1u << 22)

#define INTERRUPT_IDLE  (1u << 11)                                                  // In a command
#define FROM_MEMORY     (010)
#define MOST_PAGES      (65536)                                                     // The list's address only counts in 16 bits

static const TRIHOST *host = NULL;
static TRISIZE size = { 0,0,0 };
static uint32_t command = 0,list = 0,address = 0,lastMemory = 0,errors = 0,sector = 0,count = 0;
static bool isUsed = false;

void TRIInitialise(const TRIHOST *h) { host = h; }
void TRISetSize(const TRISIZE *s) { size = *s; }
void TRIReset(void) { command = list = address = lastMemory = errors = 0; }
bool TRIInterrupt(void) { return (command & INTERRUPT_IDLE) != 0; }
uint32_t TRICount(void) { return count; }

bool TRIUsed(void) {
    const bool was = isUsed;
    isUsed = false;
    return was;
}

static uint32_t _Status(void) {
    if (size.blocks != 0) sector = (sector + 1) % size.blocks;                      // It turns, for anything that waits for that
    return IS_IDLE | errors | (TRIInterrupt() ? HAS_INTERRUPT : 0) | (size.cylinders == 0 ? OFF_LINE | NO_UNIT : 0) | (sector << 24);
}

uint32_t TRIRead(int reg) {
    switch (reg) {
        case 0:  return _Status();
        case 1:  return lastMemory;
        case 2:  return address;
    }
    return 0;                                                                       // Error correction
}

/**
 * @brief      Where the disk address is, as a block from the start.
 *
 * @return     false if it is past the end
 */
static bool _Block(uint32_t *block) {
    const uint32_t c = (address >> 16) & 0xFFF,h = (address >> 8) & 0xFF,b = address & 0xFF;
    *block = (c * size.heads + h) * size.blocks + b;
    return c < size.cylinders && h < size.heads && b < size.blocks;
}

static void _Advance(void) {
    uint32_t c = (address >> 16) & 0xFFF,h = (address >> 8) & 0xFF,b = (address & 0xFF) + 1;
    if (b >= size.blocks) { b = 0;h++; }
    if (h >= size.heads) { h = 0;c++; }
    address = (address & 0x70000000) | (c << 16) | (h << 8) | b;
}

/**
 * @brief      Read (0), write (011) or compare (010) all the pages in the list.
 */
static void _Transfer(int what) {
    uint32_t at = list,compare[TRI_PAGE],block;
    if (size.cylinders == 0) { errors |= IS_ABORTED;return; }
    for (int i = 0;i < MOST_PAGES;i++) {
        const uint32_t *words = host->page(at);
        lastMemory = at & 0x3FFFFF;
        if (words == NULL) { errors |= NO_MEMORY | IN_LIST | IS_ABORTED;return; }
        const uint32_t ccw = words[at % TRI_PAGE];
        uint32_t *page = host->page(ccw & 0xFFFF00);
        lastMemory = (ccw & 0x3FFF00) | (TRI_PAGE - 1);
        if (page == NULL) { errors |= NO_MEMORY | IS_ABORTED;return; }
        if (!_Block(&block)) { errors |= PAST_END | IS_ABORTED;return; }
        if (!host->move(block,what == FROM_MEMORY ? compare : page,what == (FROM_MEMORY | 1))) { errors |= PAST_END | IS_ABORTED;return; }
        if (what == FROM_MEMORY && memcmp(compare,page,sizeof(compare)) != 0) errors |= IS_DIFFERENT;
        count++;
        if ((ccw & 1) == 0) return;
        _Advance();
        at = (at & ~0xFFFFu) | ((at + 1) & 0xFFFF);
    }
}

void TRIWrite(int reg,uint32_t data) {
    switch (reg) {
        case COMMAND: command = data;errors = 0;break;
        case LIST:    list = data & 0xFFFFFF;break;
        case ADDRESS: address = data & 0x7FFFFFFF;break;
        case START:
            isUsed = true;
            switch (command & 017) {
                case 0: case 010: case 011: _Transfer(command & 017);break;
            }                                                                       // The others move the heads, or clear faults
            break;
    }
}
