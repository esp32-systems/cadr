// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   The debugger : the screen, as a grid of characters.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (a 5 x 7 font in 6 x 8 cells), which platform.c shows. The rows and
//      columns below are from 0, after a blank row at the top and a blank column on the left (and there is a blank row at
//      the bottom, and a blank column on the right). All the numbers are octal :
//
//          Rows 0-17, columns 0-48     Disassembly from the code address : the address, then the instruction from column 6
//          Rows 0-8, columns 50-81     The registers, what is so, and the breakpoint
//          Rows 10-17                  The tops of the SPC stack and the PDL, the newest first
//          Rows 19-26                  The M memory, and the machine's own
//          Row 27                      Which memory is under it
//          Rows 28-35                  The memory from the data address : the address, 4 words, and as characters
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "ucpu_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (18)                                                        // Disassembly lines
#define CODE_WIDTH      (43)                                                        // Its text, at most
#define STACK_LINES     (8)
#define MMEMORY_TOP     (19)                                                        // M memory
#define MEMORY_TOP      (28)                                                        // Memory rows
#define MEMORY_LINES    (8)
#define LEFT_MARGIN     (1)                                                         // A blank column each side,
#define TOP_MARGIN      (1)                                                         // and a blank row above and below.
#define REGISTERS       (50)                                                        // Where the registers start,
#define SECOND          (66)                                                        // and the second column of them

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];                                           // What is shown,
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];                                       // and where it is made first
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };

/**
 * @brief      Put text in the grid. (Not inlined : GCC's array bounds check, -O2, then
 *             wrongly thinks it runs past the end of the strings.)
 */
static __attribute__((noinline)) void _Text(int col,int row,const char *text,int colour,int background) {
    row += TOP_MARGIN;
    for (col += LEFT_MARGIN;*text != '\0' && col < GRID_WIDTH - LEFT_MARGIN;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

/**
 * @brief      Put an octal number in the grid.
 */
static void _Octal(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[16];
    snprintf(buffer,sizeof(buffer),"%0*o",digits,(unsigned)value);
    _Text(col,row,buffer,colour,background);
}

/**
 * @brief      A register : its name, then its value.
 */
static void _Register(int col,int row,const char *name,uint32_t value,int digits) {
    _Text(col,row,name,DBG_ADDRESS,DBG_BACKGROUND);
    _Octal(col + 4,row,value,digits,DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      A word of the memory that is shown.
 *
 * @return     false if it isn't anywhere.
 */
static bool _Peek(uint32_t a,uint32_t *data) {
    *data = 0;
    switch (dbg.view) {
        case VIEW_LISP:     return dbgMachine.peekLisp(a,data);
        case VIEW_MAIN:     *data = dbgMachine.peek(a);break;
        case VIEW_A:        *data = ucpu.a[a];break;
        case VIEW_PDL:      *data = ucpu.pdl[a];break;
        case VIEW_SPC:      *data = ucpu.spc[a];break;
        case VIEW_DISPATCH: *data = ucpu.dmem[a];break;
        case VIEW_MAP1:     *data = ucpu.l1map[a];break;
        case VIEW_MAP2:     *data = ucpu.l2map[a];break;
    }
    return true;
}

static void _Code(void) {
    char buffer[200];
    uint32_t a = dbg.codeAddress;
    const uint32_t pc = UCPUAddress(ucpu.ir);
    for (int row = 0;row < CODE_LINES;row++) {
        const bool isPC = (a == pc);
        _Octal(0,row,a,5,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,((int32_t)a == dbg.breakpoint) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        UCPUDisassemble(UCPUGetWord(isPC ? ucpu.ir : ucpu.code + a),buffer);        // (What it is now, if the OA register changed it)
        buffer[CODE_WIDTH] = '\0';
        _Text(6,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a = (a + 1) % UC_IMEM_SIZE;
    }
}

static void _Registers(void) {
    const uint32_t *f = ucpu.f;
    _Register(REGISTERS,0,"PC",UCPUAddress(ucpu.ir),5);_Register(SECOND,0,"LC",ucpu.lc,11);
    _Register(REGISTERS,1,"Q",f[UCF_Q],11);_Register(SECOND,1,"PP",f[UCF_PDLPOINTER],4);
    _Register(REGISTERS,2,"VMA",f[UCF_VMA],11);_Register(SECOND,2,"PI",f[UCF_PDLINDEX],4);
    _Register(REGISTERS,3,"MD",f[UCF_MD],11);_Register(SECOND,3,"DC",f[UCF_CONSTANT],4);
    const struct { bool isSo;const char *name; } flags[] = {
        { ucpu.isHalted,"HALTED" },{ ucpu.isPromOn,"PROM" },{ ucpu.faultBits != 0,"FAULT" },
        { (ucpu.interruptControl & UC_IC_ENABLE) != 0,"INT ON" },{ (ucpu.interruptControl & UC_IC_BREAK) != 0,"BREAK" }
    };
    for (int i = 0,column = REGISTERS;i < 5;i++) {                                  // Only those that are so
        if (!flags[i].isSo) continue;
        _Text(column,5,flags[i].name,DBG_HIGHLIGHT,DBG_BACKGROUND);
        column += strlen(flags[i].name) + 1;
    }
    _Text(REGISTERS,7,"BP",DBG_ADDRESS,DBG_BACKGROUND);
    if (dbg.breakpoint >= 0) _Octal(REGISTERS + 4,7,dbg.breakpoint,5,DBG_DATA,DBG_BACKGROUND);
    else _Text(REGISTERS + 4,7,"-----",DBG_DATA,DBG_BACKGROUND);
    for (int i = 0;i < STACK_LINES;i++) {
        char name[4];
        const uint32_t s = (ucpu.spcPointer - i) % UC_SPC_SIZE,p = (f[UCF_PDLPOINTER] - i) % UC_PDL_SIZE;
        snprintf(name,sizeof(name),i == 0 ? "SPC" : "-%d",i);
        _Register(REGISTERS,10 + i,name,ucpu.spc[s],7);
        snprintf(name,sizeof(name),i == 0 ? "PDL" : "-%d",i);
        _Register(SECOND,10 + i,name,ucpu.pdl[p],11);
    }
    for (int i = 0;i < UC_MMEM_SIZE;i++) {
        char name[8];
        snprintf(name,sizeof(name),"M%02o",i);
        _Register(i % 4 * 16,MMEMORY_TOP + i / 4,name,ucpu.m[i],11);
    }
}

static void _Memory(void) {
    static const char *names[VIEWS] = { "AS LISP SEES IT","MAIN MEMORY","A MEMORY","PDL BUFFER","SPC STACK","DISPATCH MEMORY","LEVEL 1 MAP","LEVEL 2 MAP" };
    _Text(0,MEMORY_TOP - 1,names[dbg.view],DBG_HIGHLIGHT,DBG_BACKGROUND);
    uint32_t a = dbg.dataAddress;
    for (int row = MEMORY_TOP;row < MEMORY_TOP + MEMORY_LINES;row++) {
        _Octal(0,row,a,8,DBG_ADDRESS,DBG_BACKGROUND);
        for (int i = 0;i < 4;i++) {
            uint32_t data;
            if (_Peek(a,&data)) _Octal(10 + i * 12,row,data,11,DBG_DATA,DBG_BACKGROUND);
            else _Text(10 + i * 12,row,"-----------",DBG_DATA,DBG_BACKGROUND);
            for (int n = 0;n < 4;n++,data >>= 8) {
                const uint8_t b = data;
                const char ch[2] = { (char)((b >= 0x20 && b < 0x7F) ? b : '.'),'\0' };
                _Text(60 + i * 4 + n,row,ch,DBG_DATA,DBG_BACKGROUND);
            }
            a = (a + 1) & (dbgViewSize[dbg.view] - 1);
        }
    }
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) for (int col = 0;col < GRID_WIDTH;col++) {
        work[row][col].character = ' ';
        work[row][col].colours = DBG_BACKGROUND;
    }
    _Code();
    _Registers();
    _Memory();
    for (int i = 0;i < 8 && dbgMachine.info != NULL;i++) {                          // The machine's own
        const char *name = "";
        char buffer[40] = "";
        dbgMachine.info(i,&name,buffer);
        _Text(66,MMEMORY_TOP + i,name,DBG_ADDRESS,DBG_BACKGROUND);
        _Text(70,MMEMORY_TOP + i,buffer,DBG_DATA,DBG_BACKGROUND);
    }
    memcpy(dbgGrid,work,sizeof(dbgGrid));
}
