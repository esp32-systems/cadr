// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tridenttest.c
//      Purpose :   Tests of the disk controller, with a small disk in memory.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "trident_module.h"

#define CYLINDERS   (3)
#define HEADS       (2)
#define BLOCKS      (4)
#define PAGES       (32)

static uint32_t memory[PAGES][TRI_PAGE],disk[CYLINDERS * HEADS * BLOCKS][TRI_PAGE];
static int failures = 0,checks = 0;

static bool _Move(uint32_t block,uint32_t *page,bool isWrite) {
    if (isWrite) memcpy(disk[block],page,sizeof(disk[0])); else memcpy(page,disk[block],sizeof(disk[0]));
    return true;
}
static uint32_t *_Page(uint32_t address) { return (address >> 8) < PAGES ? memory[address >> 8] : NULL; }

static void _Check(const char *what,uint32_t got,uint32_t expected) {
    checks++;
    if (got != expected) { failures++;printf("FAIL %s : got %o expected %o\n",what,got,expected); }
}

static uint32_t _Do(uint32_t command,uint32_t list,uint32_t address) {
    TRIWrite(0,command);TRIWrite(1,list);TRIWrite(2,address);TRIWrite(3,0);
    return TRIRead(0) & 0xFFFFFF;
}

int main(void) {
    static const TRIHOST host = { _Move,_Page };
    static const TRISIZE size = { CYLINDERS,HEADS,BLOCKS };
    TRIInitialise(&host);TRIReset();
    _Check("no disk",TRIRead(0) & 0xFFFFFF,01 | 040 | 01000);
    TRISetSize(&size);
    for (int i = 0;i < CYLINDERS * HEADS * BLOCKS;i++) for (int w = 0;w < TRI_PAGE;w++) disk[i][w] = i * 1000 + w;
    _Check("idle",TRIRead(0) & 0xFFFFFF,1);
    memory[0][0777 % 256] = 0;
    memory[1][0377] = (5 << 8);                                                     // One page, with the list at 777
    _Check("read",_Do(0,0777,(1 << 16) | (1 << 8) | 2),1);
    _Check("the block",memory[5][7],(1 * 2 + 1) * 4 * 1000 + 2007);
    _Check("last address",TRIRead(1),(5 << 8) | 0377);
    for (int i = 0;i < 6;i++) memory[2][i] = ((10 + i) << 8) | (i < 5);             // Six, over the end of a cylinder
    _Check("read six",_Do(04000,01000,(1 << 8) | 1),1 | 010);
    for (int i = 0;i < 6;i++) _Check("each",memory[10 + i][0],(5 + i) * 1000);
    _Check("disk address",TRIRead(2),(1 << 16) | (0 << 8) | 2);
    _Check("interrupt",TRIInterrupt(),1);
    TRIWrite(0,0);
    _Check("no interrupt",TRIInterrupt(),0);
    _Check("same",_Do(010,01000,(1 << 8) | 1),1);
    memory[12][3]++;
    _Check("different",_Do(010,01000,(1 << 8) | 1),1 | (1 << 22));
    _Check("write",_Do(011,01000,(1 << 8) | 1),1);
    _Check("written",disk[7][3],7004);
    _Check("past the end",_Do(0,01000,(2 << 16) | (1 << 8) | 0),1 | (1 << 13) | (1 << 17));
    memory[2][0] = 077 << 8;
    _Check("no memory",_Do(0,01000,0),1 | (1 << 13) | (1 << 20));
    _Check("no list",_Do(0,077000,0),1 | (1 << 13) | (1 << 20) | (1 << 21));
    _Check("recalibrate",_Do(01005,0,0),1);
    printf("Disk controller : %d checks, %d wrong\n",checks,failures);
    return failures != 0;
}
