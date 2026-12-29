// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_debugger.h
//      Purpose :   The microprocessor's debugger, on the board and in the runtime.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Compiled when CPU_DEBUGGER is defined. The machine then calls DBGExecute() to run the CPU, which calls the
//      machine's own function for that, unless there is a breakpoint : then it goes an instruction at a time, and stops
//      before one at a break address. Nothing is written into memory. Scroll Lock stops it and shows the debugger's
//      screen ; the runtime's -debug option starts it stopped.
//
//      The screen is drawn in the middle of the display's frame buffer, over what is there,
//      which is put back when it goes. While it shows, the machine should not draw
//      (DBGIsShowing()).
//

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "ucpu_module.h"

typedef void (*DBGINFOFUNCTION)(int item,const char **name,char *value);            // Some of the machine's own, 0-7

typedef struct {
    uint32_t (*peek)(uint32_t address);                                             // Main memory, with no effect
    bool (*peekLisp)(uint32_t address,uint32_t *data);                              // The same, by the map. false : it isn't in it
    void (*reset)(void);
    DBGINFOFUNCTION info;
} DBGMACHINE;

void DBGSetMachine(const DBGMACHINE *machine);
void DBGSetIdle(void (*function)(void));                                            // Called all the time while stopped
void DBGStartStopped(void);                                                         // Start in the debugger (-debug)
int DBGExecute(int count);                                                          // Run so many, or not if it is stopped. How many are left
bool DBGIsShowing(void);                                                            // The debugger's screen is on the display.
void DBGKeyPressed(uint8_t code);                                                   // For every key, as it goes down, that isn't the menu's
bool DBGIsStopped(void);
