// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger_local.h
//      Purpose :   The debugger's internals.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

typedef struct _DebuggerState {
    bool running;                                                                   // Running, not stopped
    bool showing;                                                                   // The debugger screen is shown
    uint32_t codeAddress;                                                           // Top of the disassembly
    uint32_t dataAddress;                                                           // Start of the memory shown
    int view;                                                                       // and which it is : VIEW_...
    int32_t breakpoint;                                                             // The breakpoint (F9), -1 none
    int32_t stepBreakpoint;                                                         // Where step over stops, -1 none
} DEBUGGERSTATE;

extern DEBUGGERSTATE dbg;

enum { VIEW_LISP,VIEW_MAIN,VIEW_A,VIEW_PDL,VIEW_SPC,VIEW_DISPATCH,VIEW_MAP1,VIEW_MAP2,VIEWS };  // F3, and F4 and F6 for the others

extern const uint32_t dbgViewSize[VIEWS];                                           // Words, a power of 2

//
//      The screen : a grid of characters, drawn by screen.c, shown by platform.c.
//
#define GRID_WIDTH      (84)                                                        // 82, and a blank column each side.
#define GRID_HEIGHT     (38)                                                        // 36, and a blank row above and below.
#define CELL_WIDTH      (6)                                                         // Character cell, in font pixels (5 x 7 font)
#define CELL_HEIGHT     (8)

#define DBG_BACKGROUND  (0)                                                         // Colours (indices into dbgColours[])
#define DBG_ADDRESS     (1)
#define DBG_DATA        (2)
#define DBG_HIGHLIGHT   (3)
#define DBG_BREAKPOINT  (4)

typedef struct _DebuggerCell {
    uint8_t character;                                                              // $20-$7F
    uint8_t colours;                                                                // Foreground << 4 | background
} DBGCELL;

extern DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];
extern const uint16_t dbgColours[5];                                                // 0xRGB, 4 bits each.
extern DBGMACHINE dbgMachine;                                                       // DBGSetMachine()'s

void DBGDrawScreen(void);                                                           // Fill the grid.

//
//      The platform (platform.c).
//
void DBGPlatformStart(void);                                                        // First call of DBGExecute()
void DBGPlatformShow(void);                                                         // Show the grid, or take it off.
